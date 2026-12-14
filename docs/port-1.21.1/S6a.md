# S6a (abort + P4): implementation-ready specification

*Specification, 2026-11-18. It was written at 9b5cb5f on `1.21.1_CCT`, and the tree was clean. Its decisions (§7) were taken on 2026-12-14: the recommended default in every row.*

*How it was made: five readers mapped the C glue, the patched LuaJIT runtime, the Java side, the CC:T and Cobalt timeout contract, and the plan documents. I re-read every doubtful claim before I relied on it. Where a design choice depended on runtime behaviour that nobody had settled, I ran a probe: a scratch copy of `machine.c` with the design of §4 applied, run against the patched LuaJIT, and the real `CobaltLuaMachine` on the scenarios of §6.3.*

*Revised after a review of the draft: 43 findings, 41 confirmed and applied; two LuaJIT fixes prototyped (D47, D48).*

*Revised again after a second review: 25 findings, 22 confirmed and applied; one LuaJIT fix prototyped (D49).*

*Revised a third time after a third review: 22 findings, 20 confirmed and applied; the hook yields only in the bios coroutine.*

*Revised a fourth time after a fourth review: 18 findings, 15 confirmed and applied; string.format polls before each conversion (D50).*

*Restructured after the fifth review, with no change of content: each fact has one home, and the evidence is in artifacts/s6a/EVIDENCE.md.*

*Revised a fifth time after a fifth review and a sweep of unpolled C paths: 18 findings, 17 confirmed and applied; patch 07 polls in every long C loop that the sweep found, and no poll is skipped (D50).*

*Revised a sixth time after a sixth review: 35 findings merged into 28, 27 confirmed and applied. The review ends here: round 6 met the convergence rule (no high finding; its two medium findings are a test and a bounded stretch that needs crafted input and that Cobalt shares; its fixes change no code).*

*Conventions:*
- *Repo paths are relative and cite the code at 9b5cb5f. Machine paths are written `<repo>` and `<scratch>`.*
- *`cct-src/` is `<scratch>/cct-src/`, the CC:T reference tree. `CLM` is `cct-src/dan200/computercraft/core/lua/CobaltLuaMachine.java`. In `CLM` only, the reference tree has 5 extra import lines, so subtract 5 to get the line in the 1.121.0 sources jar (as in S2.md). `CT` is `cct-src/.../core/computer/computerthread/ComputerThread.java`, `MTS` is `.../computerthread/ManagedTimeoutState.java`, `TS` is `.../core/computer/TimeoutState.java`, and `CE` is `.../core/computer/ComputerExecutor.java`. Their reference-tree lines equal the jar lines (checked by the reader `cct-contract` with `diff`).*
- *`Cob/` is `<scratch>/cct/cobalt-src/org/squiddev/cobalt/` (Cobalt 0.9.9).*
- *LuaJIT lines refer to the patched build tree `natives/build/windows-x86_64/luajit/src/` (build output, patches 01–08 applied).*
- ***NOW** is the code at 9b5cb5f. **PLAN** is the text of M1.md, S2.md, DESIGN.md and PLAN.md.*
- *Facts marked **(checked)** were re-read for this draft. **UNVERIFIED** means that nobody ran or read it.*
- *Evidence. The measured values, the logs and the probe and prototype files that support this spec are in `docs/port-1.21.1/artifacts/s6a/EVIDENCE.md`. That file also explains the probe and prototype prefixes (`W/`, `PC/`, `PL/`, `PH/`, `YG/`, `FP/`, `SP/`, `C/`, `S1/` to `S4/`, `H/`, `FC/`, `r1-` to `r6-`). A fact row of §3 names its entry there (`E-F70` for F70), and a section names its own entry (`E-S4.11` for §4.11). Nothing in this spec depends on a value that is only there, except through a fact row. Tier 0, 1 and 2 re-check every probe result that S6a's behaviour depends on.*
- *Test definitions. Every test bios is given in §6, inline, or, where a probe generated it or it is too long to read inline, as a file under `docs/port-1.21.1/artifacts/s6a/` that commit 0 adds (§8.2).*
- *Nothing here is copied from CC:T or Cobalt.*

---

## 1. Goal and "done when"

### 1.1 Goal

A runaway Lua program on LuaJIT stops as it stops on Cobalt, and no worker thread is lost, except in the first two known gaps below (F79, F80):
- **Soft abort.** When CC:T's `TimeoutState` is soft-aborted, the running Lua code raises a catchable error `<chunk>:<line>: Too long without yielding`, once per work unit (D37, D38, F45).
- **Hard abort.** When it is hard-aborted, or when `close()` is called while Lua runs, Lua stops at once. No `pcall` stops it: Lua code never runs after a catch (§4.2; I19, I20; D49; F55, F65, F66, F69). `handleEvent` returns `MachineResult.TIMEOUT`, except at the Lua stack limit in the ERROR cases of §4.2's table "Status and message of each new path". The known gaps below end later. No host call starts after the abort (I18).
- **Everywhere.** The abort also arrives at the Lua stack limit (D47, F53), while `load` parses (D48, F58), while `tostring`, `pairs` or `ipairs` calls itself through its own metamethod (D50, F67), while `string.format` calls a C `__tostring` or converts numbers (D50, F70), and in every other long C loop that the sweep of the curated state found (D50, §4.12; F73, F74). The fast-function loop and a soft abort inside a polled call are planned deviations (§2.2; F67, F70, F77).
- **Known gaps.** Some work runs no bytecode and reaches no poll for a long time, so it delays the end of a hard abort. D50 names their fixes and places them in S6b.
  - The rehash of a table whose number keys share one hash chain is one unpolled call, also inside `load`. CC:T abandons the worker after 3 s (F79).
  - A JIT trace that makes many data-sized calls (string calls, string-to-number conversions, or `#t` over a table whose number keys share one hash chain) tests the request only at its start and at its loop. CC:T abandons the worker after 3 s (F80).
  - A hard abort waits for the C call in flight: one unpolled call (`string.gsub`'s `add_s`, plain `string.find`), or the callee of a polled loop (`string.format`, `string.gsub`, the `load` reader, a concatenation with `__concat` calls, and up to eleven `table.sort` comparisons). The slowest single C call bounds it (F71, F73).
  - A throw through nested C frames that hold no `pcall` frame ends above 100 ms, far below CC:T's 1.5 s interrupt, until S6b's C-stack guard (F66).
- **Lifecycle (P4).** CC:T's Monitor thread can call `close()` while `handleEvent` runs. Nothing deadlocks, the worker frees the state, and the context closes in time (D43; F47, F63).

This bios runs the same on both machines under CC:T's real Monitor:

```lua
while true do
  pcall(function() while true do end end)
end
```

| Time after the event's `startTimer` | What happens |
|---|---|
| 7 s | The Monitor's `refresh()` sets SOFT. `pcall` returns `false, "bios.lua:2: Too long without yielding"`, and the loop goes on. |
| 8.5 s | The Monitor sets HARD, and calls `close()` unless the worker's `shutdown()` has already closed the machine (F63). `handleEvent` returns `TIMEOUT`. The screen shows `Error running computer` / `Too long without yielding`. The machine is closed and freed. |

A plain `while true do end` ends at the soft abort with `error`, first line `bios.lua:1: Too long without yielding`, second line `stack traceback:`.

### 1.2 Done when (the S6a gate, worded per S2.md D31)

All on one commit (§8.3):
1. The S6a Tier 0 items 13 and 14, Tier 1 and Tier 2 cases (§6) pass, scan-clean, in CI and locally (Tier 0 item 15 per item 6). The local runs are Windows 11, AlmaLinux 8 and Ubuntu 26.04: on Ubuntu, Tier 0 under ASan and UBSan, and Tier 1 and Tier 2 with the library built in Alma 8 (§8.1 item 3).
2. Every differential S6a scenario in §6.3 agrees with Cobalt with **no** allow-list entry.
3. Each planned deviation in §2.2 has a LuaJIT-only scenario with an exact expectation, except the rows that §2.2 marks "No scenario". A Tier 0 case checks the rows that §2.2 marks "Check: Tier 0 …" in place of a scenario.
4. P4, as D43 words it: Option B cases B5 and B6 (§6.3) pass in the `mod` job (Linux) and the `headless-windows-x86_64` job (Windows), and locally on Windows 11, AlmaLinux 8 and Ubuntu 26.04 (§8.3 item 4).
5. The lock stress test (§6.5) passes for 60 s, scan-clean, in both CI jobs, and for 10 minutes once on Windows 11 and once on AlmaLinux 8 (D44).
6. The TSan harness (§6.1, item 15) reports no data race on a field of `cm_machine` on Ubuntu 26.04.
7. You have signed off the review of the safety-critical diff (§8.4).
8. Lint, release build and harnesses pass on Windows and AlmaLinux 8 with the rebuilt LuaJIT (§8.3 item 2).
9. One `CCLJ_DEBUG=1` run of Tier 1 and Tier 2 passes on Windows and AlmaLinux 8 (D46).
10. One CI run on the commit is green, `nativeProbe`, `headlessSmoke` and `headlessSuite` included (no G0 regression).

---

## 2. Scope

### 2.1 In S6a

- **Count hook.** One count hook (count 10⁴, D42), installed in `load_body` (§4.2; I13).
- **Request.** `cm_request(m, bits)` from any thread (§4.1, §4.2; D36; I14).
- **Soft abort.** Raised once per work unit (one `cm_resume`, D37), with the position of the innermost Lua frame (D38).
- **Hard abort.** The hook's hard-abort path, the abort error, and the `CM_ST_ABORTED` results (§4.2; I16, I19, I20; D49; F37, F55).
- **The host-call guard.** The guard in `api_call` (§4.2; I18; F52, F56; D49).
- **Patch 02.** `lua_loadx` restores the hook state after an error (§4.5; D39, F40).
- **Patch 01.** The count hook at the Lua stack limit (§4.9; D47, F52, F53).
- **Patch 01, the abort error.** The status `LUAJIT_ERRABORT` (7) and `luaJIT_abort(L)` (§4.11; D49, F65, F66).
- **Patch 07.** The parser polls and `load`'s rethrow (§4.10; D48, F57, F58); `load`'s re-raise of the abort error (§4.11; D49); D50's polls in C loops, `table.concat` left to the interpreter, and no skip after a normal hook return (§4.12; D50, F67, F68, F70–F76).
- **JNI.** `nInterrupt(h, bits)`, linked when the library loads (§4.3, §4.4). `CCLJ_ABI` and `NativeMachine.ABI` go from 3 to 4 (§4.1).
- **Java.** `NativeMachine.interrupt(bits)` and `close()`'s CLOSE request (I6, I15); the `ST_ABORTED` mapping; the `TimeoutState` listener in `LuaJITMachine` (I17); the hard-abort check after a YIELD or a return (D40); `printExecutionState` (D41). All in §4.4.
- **Lint.** The once-only check of `lua_sethook` (§4.6; I13).
- **Tests.** Tier 0, Tier 1, Tier 2, Option B (P4), the lock stress test, and a TSan harness.

### 2.2 Not in S6a

| Item | Slice | Behaviour meanwhile |
|---|---|---|
| C-stack limit (patch 08 guard), F1 coroutine wrapper, nesting limit | S6b | The guard stays off. A hard abort ends every Lua-created coroutine with the abort error (F38). A `coroutine.wrap` function called from Lua code re-raises a string error, the soft abort included, with its caller's position added: `bios.lua:5: bios.lua:3: Too long without yielding` (F60). **Planned deviation:** Cobalt gives `bios.lua:3: …` (scenario 70). |
| PAUSE (D21) | M2 | Dormant. The listener ignores `isPaused()`. **Planned deviation until M2:** under contention Cobalt returns PAUSE (`CLM:72`, `:138`). No scenario. |
| A soft abort while `load` parses the source of a function reader, when the abort lands in a parser poll and not in the reader's own Lua code | — | The parser's poll (D48) raises it, and `load` returns `nil` and the text with the position of the `load` call: `nil\|bios.lua:9: …` for a reader that returns its source in one piece (scenario 68b), `nil\|bios.lua:7: …` for 60 KB pieces (F58). **Planned deviation:** Cobalt's function reader does not poll (`Cob/lib/BaseLib.java:372-411`), so Cobalt raises the abort at the reader's next call, with the reader's line: `nil\|bios.lua:4: …` (scenario 68b). |
| Metrics `luajit_soft_aborts`, `luajit_hard_aborts`, `luajit_abandoned`; `auto_quarantine_after` (DESIGN.md:267, :289) | M2 | None. |
| Tables, method objects (S3); `MethodResult` callbacks (S5); the ROM (S4) | S3, S5, S4 | As in S2. `timeout_spec` runs on LuaJIT only from S7. |
| In game, off-switch | S8 | Nothing runs in game before S8. |
| arm64 memory ordering of the request (F42) | M4 | Not tested: M1 ships Windows and Linux x86_64. |
| A soft abort inside `xpcall` | — | The message handler does not run (patch 02). **Planned deviation:** Cobalt runs it: `false, "H:bios.lua:3: …"` (F46, scenario 56). |
| A soft abort inside a looping `xpcall` message handler | — | `xpcall` returns `false, "bios.lua:3: Too long without yielding"`. **Planned deviation:** Cobalt returns `false, "error in error handling"` (F46, scenario 57). |
| `printExecutionState` | — | One line of state (D41). Cobalt prints nothing (`CLM:159-161`). Debug output only; not compared. |
| The LuaJIT crashes reachable from Lua: the trace-start OOM crash (F49) and the stack shrink under a live frame (F54) | D45 | Segfaults, reachable from Lua, at 9b5cb5f already. S6a's tests stay clear of both. D47 adds no new way to reach F54. |
| A soft abort during a default-comparator `table.sort` | — | Patch 07's poll raises it inside `sort`, where an enclosing `pcall` catches it: `false\|bios.lua:3: …` (F59). **Planned deviation:** Cobalt's heapsort never polls, so Cobalt raises the abort after `sort` returns, outside that `pcall`: `bios.lua:4: …` (scenario 69). |
| A soft abort inside a polling C function reached by a tail call (`return string.find(…)`, `return load(src)`) | — | The tail call removed the frame that made it, so the text has the position of the caller's caller: `false\|bios.lua:2: …` (F61). **Planned deviation:** Cobalt gives the line of the `return`: `false\|bios.lua:4: …` (scenario 72). |
| A fast function that tail-calls itself through its own metamethod (F67) | — | D50's poll ends it only at a request. Under CC:T the soft abort comes after 7 s: `false\|bios.lua:3: Too long without yielding`. **Planned deviation:** Cobalt raises `false\|bios.lua:3: stack overflow` at once, with no request, for `tostring` and `pairs` (`bios.lua:7` for the `__call` shape); Cobalt reads no `__ipairs`, so `pcall(ipairs, o)` returns `true` and its iterator. Check: Tier 0 13r SOFT. |
| A soft abort while `string.format` makes C calls (a C `__tostring`, or slow number conversions) (F70) | — | D50's format poll raises it inside `format`: the message names the line of the `format` call, and a `pcall` around that call catches it (`bios.lua:9: …` for 13r's `fmt_maxn`). **Planned deviation:** Cobalt finishes the `format` call and raises the abort at the next interpreted instruction, outside that `pcall`: `bios.lua:10: …`. Check: Tier 0 13r `fmt_maxn` SOFT. |
| A soft abort while `math.max`, `math.min`, `string.char`, `table.concat`, `table.insert(t, pos, v)` or `unpack` runs (F77) | — | D50's poll raises it inside the call: the message names the line of the call, and a `pcall` around that call catches it (`after pcall: false\|bios.lua:5: …` for 13s `soft_max`). **Planned deviation:** Cobalt finishes the call and raises the abort at the next instruction, outside that `pcall`: `bios.lua:6: …`. Check: Tier 0 13s `soft_max`, `soft_char`, `soft_concat`, `soft_insert` and `soft_unpack` SOFT. |
| A soft abort while one concatenation makes `__concat` calls, when the next instruction is on another line (F77) | — | D50's poll raises it with the line of the concatenation, in the same function, so the same `pcall` catches it as on Cobalt (`bios.lua:6: …` for 13s `soft_cat_top`). **Planned deviation:** Cobalt raises it at the next instruction, with that instruction's line: `bios.lua:7: …`. Check: Tier 0 13s `soft_cat_top` SOFT. |
| A soft abort that a `pcall` catches inside `table.insert(t, pos, v)` (F77) | — | The slots that the loop moved stay moved: one value appears twice, and the new value is missing, as after any error in that loop. **Planned deviation:** Cobalt finishes the insert before it raises the abort. Check: Tier 0 13s `soft_insert` SOFT shows that the abort is raised inside the loop; the slots follow from the loop (§4.12). |

### 2.3 Corrections to the S6a row (M1.md:1051) and related plan text

1. **"Re-arms at count 1" is not enough with the JIT on** (F37).
   - After the first hook run, `g->intr` is 0. A hook yield continues through `->cont_hook` with a static re-dispatch (`vm_x64.dasc:2286-2298`), and `->cont_stitch` jumps to a stitched trace (`vm_x64.dasc:2387`). Neither runs the count hook.
   - Six shapes then hang: a compiled parent that resumes a `coroutine.wrap` function or a coroutine, an interpreted inner function under a compiled parent, `gsub` and `sort` with a `wrap` function, and a `gsub` table replacement whose `__index` is a `wrap` function.
   - The hook calls `luaJIT_interrupt(L)` on every hard-abort run instead (§4.2 `cm_hook`; F35, F37).
2. **"The only allowed `lua_sethook`" and the lint.** The lint rejects `lua_sethook` by name in every bridge file (`natives/tests/lint-natives.sh:192-210`) and by `nm` in `machine.o` and `jni_machine.o` (`:256-265`). M1.md:461 says "S6a whitelists one function", but neither check can do that (E-S2.3). §4.6 replaces both checks.
3. **`cm_request` as "`__atomic_fetch_or` on `intr_req`" cannot express `reset()`** (F44, F48).
   - `TimeoutState.reset()` calls the listener with no flag set, after every work unit (`CT:792-793`). An OR cannot clear a bit.
   - With OR-only bits, a SOFT left over from one unit kills the next one at once (E-S2.3). A HARD set while idle and then reset by CC:T aborts the next unit, where Cobalt runs it normally (F48, scenario 64's shape).
   - D36: the listener's bits replace SOFT and HARD; only CLOSE stays.
4. **"SOFT is raised once per work unit, as Cobalt does"** names no mechanism. Cobalt clears `thrownSoftAbort` in its listener (`CLM:117`). D37 clears a C latch at each `cm_resume`. The row cites `CLM:66-70` and `:115-119`, which are reference-tree lines (jar 61-65, 110-114), as S2.md's convention says.
5. **The soft-abort text.** The row's `luaL_where(L,0) .. "Too long without yielding"` gives no position inside a C function (patch 07) or a bytecode builtin. Cobalt gives the position of the innermost Lua frame in every shape tried (F45; the planned deviations are in §2.2). PLAN.md:151 (P2: "with no position prefix") and DESIGN.md:112 ("which `timeout_spec` requires") are wrong: `timeout_spec` passes with either text, because mcfly's `expect.error` strips its own position (`common/src/test/resources/test-rom/mcfly.lua:409-418`, checked by the readers `cct-contract` and `plan-docs`). D38 takes Cobalt's text. Then the row's test "`string.find` pathological input gives exactly `Too long without yielding`" becomes `false|bios.lua:3: Too long without yielding` in scenario 55a.
6. **"HARD pending at entry gives ABORTED without resuming"** is right but incomplete.
   - The Java filter test comes first, as on Cobalt: a filtered event returns `OK` with no native call (`LuaJITMachine.java:167-168`; `CLM:125-127`; F48).
   - "Pending" means a HARD that no `reset()` has cleared (D36).
   - Cobalt also returns `TIMEOUT` when the hard flag is set after the run returns normally (`CLM:137`). D40 adds that check in Java.
7. **Every `lua_resume` result with `aborting` set must be ABORTED.** The row is silent. A hard abort ends with `LUA_YIELD` (a hook yield), `LUAJIT_ERRABORT` (an abort error that nothing caught, D49), `LUA_ERRRUN` (without D49, or an error that a C function raises after its `pcall` frame caught the abort error, by reading), `LUA_ERRMEM`, or even 0 (the coroutine returned after a caught throw) (E-S2.3). NOW, `resume_body` maps a YIELD to a kept machine (`machine.c:1103-1107`), and the F4 check (`:1057`) would let it run again.
8. **"It never blocks: `reset()` runs under `computerLock` (F10)."** The listener also runs under CC:T's `threadLock` (`ComputerThread.stop`, `CT:243-253`), on the Monitor with no CC:T lock (`CT:519`, `:531`), and at once inside `addListener` (`TS:113-117`) (F44). §4.8 gives the lock order for all of them.
9. **`close()`: "HARD if running".** It sends a CLOSE bit, which `reset()` cannot clear (D36), and it sends it on every call while a resume runs. CC:T calls `close()` on every Monitor tick while a worker is stuck after the hard abort (`CT:531-532`). So a lost HARD or CLOSE is sent again on the next Monitor tick, 100 ms later. A lost SOFT is sent again only when another `TimeoutState` flag changes, because `refresh()` calls the listeners only on a change (F44). The program then sees the hard abort at 8.5 s, where Cobalt raises the soft abort at 7 s.
10. **`printExecutionState` "from an atomic the hook writes"** contradicts "the one native call made under the lock" (M1.md:1051, DESIGN.md:99). The hook does not run in compiled code, so the position would be stale there (F50). D41.
11. **Option A tests.** "`startTimer`, then at once `setRemainingTime(-1); refresh()` gives SOFT" holds (`MTS:50-57`, `:87-89`). But `MachineSpecs.Env.event` never calls `reset()` (`MachineSpecs.java:250-261`), so a second soft abort can never fire, on either machine (E-S2.3). S6a adds `reset()` after each `handleEvent`, as `CT:792-793` does (§6.3).
12. **The row's test list does not say which abort each shape gets.** A plain `while true do end` ends at the soft abort; only a program that catches the soft abort reaches the hard one. §6.3 names the abort of every scenario.
13. **"`close()` from another thread gives `TIMEOUT` within 100 ms, and the worker frees the state."** It holds while Lua runs (E-S2.3). On a stack that cannot yield, it holds with D49 (F66, F69). A throw through nested comparators without `pcall` ends over the bound, until S6b's C-stack guard (F66). That is far below CC:T's 1.5 s. Without D49 it costs one raise per `pcall` frame (item 29, F65). It cannot hold while a host call blocks (scenario 19 allows 2 s for `close()` to return, M1.md:925), in the known gaps of §1.1 (F71, F73, F79, F80), or during `lua_close` (M1.md:1112; E-S2.3). Scenario 66 (`close_runaway`) times `close()` to the return of `handleEvent` for a running loop; the free is checked through `live()` after the step.
14. **P4 (PLAN.md:153) cannot pass as written** (F47).
    - A bare `while true do end` ends at the soft abort, so the Monitor never hard-aborts it and never calls `close()`.
    - The Monitor's index is per JVM: `ComputerCraft-Computer-Monitor-0` only for the first context.
    - "`close()` … while `handleEvent` is running" is a race. A machine that aborts in microseconds can return before the Monitor's `close()`.
    - D43 rewords P4 and adds a case that forces the order.
15. **The lock stress test is defined three ways** (DESIGN.md:106: 4 threads, 1 kHz, 10 minutes; PLAN.md:153; the row: 60 s CI, 10 minutes locally; D17: the 10-minute run before G2). Its threads, its pass criteria and its CI job are undefined. §6.5 defines it; D44 places it.
16. **ABI.** The row is silent. A new status and a new native method change the contract, so `CCLJ_ABI` and `NativeMachine.ABI` go to 4, as S2 did for 3 (S2.md:147). Without the bump, an old library would pass the ABI check and fail with `UnsatisfiedLinkError` inside a CC:T listener.
17. **Tests and gate the row omits.** No Tier 1 cases, although M1.md:1043-1046 requires Tier 0/1/2 (S2.md:142-146 found the same for S2). Tier 0 is one line. The gate lacks the D31 form, the scan, the `CCLJ_DEBUG` run and the review sign-off. §1.2 and §6 add them.
18. **Rules that S6a changes besides L3 and the `NativeMachine` javadoc.**
    - The thread rules in `cclj_machine.h:17-28` ("by one thread at a time") and the `jni_machine.c:16-18` comment ("Java passes it only while it owns the machine").
    - L2 (M1.md:973): `nInterrupt` runs neither as the owner nor after the take.
    - I1 (M1.md:723) and the run-context tags (`cclj_machine.h:8-15`; M1.md:150-159): the hook raises and yields, and no tag fits. §4.1 adds the `HOOK` tag.
    - §3.8 (M1.md:451-461) has no row for `lua_yield`, `lua_isyieldable` or `luaJIT_interrupt`, nor for the new `luaJIT_abort` (D49; §4.8).
    - M1.md:737 ("In S1 no `TimeoutState` listener exists").
19. **DESIGN.md §3.2's hard-abort text describes S6b.** "Wrappers that see `aborting` yield or raise immediately" and "at most 42 µs, including `pcall` loops and a looping `xpcall` handler" were measured on the pause prototype, with the F1 wrappers (`reports/proto-pause.md:27`). S6a has no wrapper. The climb up nested coroutines works through the re-armed hook (§4.2; I19, I20; D49; F37, F38, F55).
20. **A hook error inside a `load` reader leaves hooks off for good** (F40). PLAN P3 and DESIGN.md:120 list `__gc` and `debug.sethook` as the hook-disabled contexts, not this one. D39.
21. **DESIGN.md:97, "about 30 times after one hard abort"**, holds only for a worker that stays stuck. A machine that stops at once gets one `close()` from its worker's `shutdown()` and at most one from the Monitor (F47, F63).
22. **Comments that S6a makes stale** (checked): `LuaJITMachine.java:40` ("Aborts (S6a) … are not implemented yet"); `NativeMachine.java:12-14` ("never held across a native call"), `:17-18`, `:207-210` ("S6a will also interrupt the Lua code"); `MachineSpecs.java:86-87` ("before S6a, a machine cannot be stopped"); `machine.c:77` ("Unused in S1"); `cclj_machine.h:70` ("6 stays reserved"). Also:
    - `NativeMachine.java:305` ("Java passes it only while it owns the machine"): add "except `nInterrupt`, under the lock".
    - `LuaJITMachine.java:129-130` ("On every path here, the native machine either does not exist yet or create has freed it"): add "or, when `addListener` threw, the `finally` frees it".
    - `natives/tests/README.md:84`, the lint table: §4.6 gives the new text.
    - The `NativeLibrary.java:7` class doc: it also links `nInterrupt`.
    - The `lint-natives.sh` header (`:10-17`): a line for the new once-only check.
    - `natives/tests/README.md:214` (the JavaExec tasks that run through the scan) and its CI table (`:236-237`): add `lockStress`.
    - The job comment of `.github/workflows/build.yml` (`:10-12`): add `lockStress` to the `mod` and `headless-windows-x86_64` lines.
    - `natives/luajit-patches/build-patched-luajit.sh:20`: "… pattern matching, sort, the parser, the `tostring` and `pairs` fallbacks, `string.format`, `string.char`, `math.min`/`max`, `table.concat`, `table.insert`, `unpack` and `__concat` calls" (D48, D50), and `luaJIT_abort()` (D49).
23. **M1.md labels.** F8 cites `CobaltLuaMachine.java:182-272` "(sources jar)", but those are reference-tree lines (jar 177-267). The S6a row, F9 and F21 also use reference-tree lines. M1.md §3.5 still shows `CCLJ_ABI 2` (M1.md:194). Fix these in the close step.
24. **BridgeProbe expects a YIELD after `close()` while running** (`BridgeProbe.java:812-817`, `:853-857`, `:934-944`). With S6a the resume ends `ST_ABORTED` (§6.2, item 26).
25. **Found while writing this spec, outside S6a: an OOM at a trace start segfaults** (F49). D45.
26. **PLAN.md:111's expectation is disproved** (F57). P2 defers the lexer poll (patch 11) to M2 and expects "the 64 MiB cap to keep a single parse below" CC:T's 3 s abandonment window. D48 moves the poll into S6a, as hunks of patch 07.
27. **"Lua stops at once" did not hold for a C resumer** (F55). The row assumes that nothing runs after the hook sees a hard abort. S6a's hook therefore yields only in the bios coroutine (§4.2, I20, F69). A `load` reader that is a host function makes host calls with no bytecode between them (F56). I18 adds a guard to `api_call`.
28. **The count hook does not always run when a request arrives** (F52). D47 changes patch 01.
29. **A hard abort on a stack that cannot yield does not stop Lua at once** (F65). The row's hard abort raises a Lua error where the hook cannot yield. D49 adds the abort error (§4.11; I19).
30. **Some C work reaches neither the count hook nor a poll for a long time** (F67, F68, F70, F71, F73). The row assumes that every long run of Lua reaches the hook.
    - `tostring`, `pairs` and `ipairs` can tail-call themselves forever through their own metamethod (F67). D50 adds a poll to their C fallbacks (§4.12).
    - `table.concat` of numbers with a large exponent runs for a long time in one call (F68). DESIGN.md:211 ("any single linear C operation stays well under 0.5 s") does not hold for it, and PLAN.md:111's inventory rule (anything worse than O(bytes touched) must poll) misses it: the call is linear. D50 adds a poll in its loop and keeps the call off traces.
    - `string.format` with a C `__tostring`, or with slow number conversions, runs no bytecode between its conversions (F70). D50 adds a poll before each conversion.
    - A sweep of every Lua-reachable C path found more such loops (F73): argument conversions, `table.insert(t, pos, v)`, `unpack`, a set in a pattern, and one concatenation with C `__concat` calls (F71). DESIGN.md:211's 0.5 s rule fails for each of them, and the inventory rule misses those that are linear in the bytes they touch. D50 polls in each (§4.12). What stays is §1.1's known gaps.

---

## 3. Facts S6a depends on

### 3.1 Facts reused from M1.md and S2.md

| # | How S6a uses it | Evidence |
|---|---|---|
| F2 | A request needs the count hook. The hook is installed in `cm_load`, before Java can register the listener. A request that arrives earlier is kept (F41, F62). | E-F2 |
| F3 | The hook finds the machine through the allocator's `ud` (`machine_of`, `machine.c:253-257`), from any coroutine of the state. No light userdata. | E-F3 |
| F4 | `CM_ST_ABORTED` sets `CM_DEAD`, so the bios coroutine, the only coroutine that the hook yields (I20), is never resumed again. | E-F4 |
| F5 | The same mechanism as D38: `luaL_where(L, level)` gives a position only for a Lua frame. | E-F5 |
| F10 | Corrected by F44: `addListener` also runs the listener, and `refresh()` never clears a flag. | E-F10 |
| F15 | The constructor still throws only `IOException` and `MachineException`. `addListener` comes last, and a failure after `create` frees the machine. | E-F15 |
| F18 | `ManagedTimeoutState` is public, and a test subclass can set the protected flags without calling the listeners (scenario 65). | E-F18 |
| F21 | An uncaught soft abort is an `error` with Cobalt's first two lines. The frame lists differ only in the log. | E-F21 |
| F32 | One event per work unit: one `cm_resume` is one work unit (D37). | E-F32 |

### 3.2 New facts

| # | Fact | Evidence | Consequence |
|---|---|---|---|
| F35 | **`luaJIT_interrupt` and the count hook.** `luaJIT_interrupt` makes two plain stores, `hookcount = 1` then `intr = 1`, with no fence, and any thread may call it while the state is alive. `lj_dispatch_ins` resets the count to `hookcstart`; `callhook` then clears `intr` and `intrskip` for a count event, checks the stack, and calls the hook, so a `luaJIT_interrupt` made by the hook itself survives the hook. `lj_dispatch_intrpoll` (patch 07) sets `intrskip = 4096` after a hook that returned normally. | E-F35 | The hook re-arms with `luaJIT_interrupt` (F37). `cm_request` with no bit set does not call it. D50 removes the skip after a normal return (§4.12, I23, F72). |
| F36 | **One hook per state.** `lua_sethook` writes the global state only, so one hook serves `co` and every coroutine Lua creates. It is not safe from another thread. A count-1 hook did not run during `cm_load`. | E-F36 | Install once, at the end of `load_body`, on the creating thread. Never from another thread. |
| F37 | **Count 1 is not a re-arm when the JIT is on; `luaJIT_interrupt` from the hook is.** JIT shapes hang with count 1 alone (§2.3 item 1). With `luaJIT_interrupt` in the hard-abort path, every hard-abort case of the probe ends `ABORTED`. | E-F37 | The hard-abort path calls `luaJIT_interrupt(L)` every time. No second `lua_sethook`. |
| F38 | **A hook yield.** `lua_yield` from a hook pushes a pseudo-frame and throws `LUA_YIELD`: it never returns, the resumer sees 0 values, and in the bios coroutine `lua_resume` returns `LUA_YIELD`. In a coroutine that Lua created, the hook throws the abort error (D49): the coroutine dies with status 7, `coroutine.resume` returns `false` and the value, and `coroutine.wrap` raises it again. Not yieldable (`lua_isyieldable` 0): a `gsub` callback, a `sort` comparator, `__lt` from `sort`, `format('%s')` → `__tostring`, a `load` reader, an `xpcall` handler, a patch 07 poll; an unchecked yield there raises `attempt to yield across C-call boundary`. | E-F38 | The hook yields only in the bios coroutine, when `lua_isyieldable`, and otherwise throws the abort error (D49, F55, I20). |
| F39 | **A hook error.** It skips `xpcall` handlers (patch 02). `luaL_error` from the hook prefixes the caller's position, not the interrupted line. In a patch 07 poll in a C function, frame 0 is that C function (`[C]:-1`); in `lj_meta_cat`'s poll it is the Lua function of the concatenation (F76); and in a bytecode builtin it is `[builtin:remove]` with line 0. | E-F39 | `soft_raise` walks to the first Lua frame (D38). The hard abort throws the abort error, which runs no handler either (D49). |
| F40 | **`lua_loadx` does not restore the hook state after an error.** A hook error inside a `load` reader leaves `HOOK_ACTIVE` set: every later hook, poll and abort is ignored, and compiled code exits at every trace entry. `lua_pcall` and `lua_cpcall` restore it, and the curated state keeps the native `load`. Probe of D39's fix: both hanging shapes then abort, and no other result changes. | E-F40 | D39. Without it, `while true do load(function() while true do end end) end` wedges the worker until CC:T abandons it. |
| F41 | **Requests persist across calls.** A request made while no Lua runs is served at the first bytecode of the next resume, before any other Lua code: a SOFT raises there (`bios.lua:2` after a yield on line 1), as on Cobalt. A request made before `cm_load` is served within one hook count (10⁴ bytecodes) or at the first trace entry, because `lua_sethook` resets the count (F62). CC:T never does this. | E-F41 | The entry check of HARD and CLOSE is a shortcut, not the only guard. |
| F42 | **Memory ordering.** The VM's `intr = 0` (plain) and the hook's read of the request bits, against the requester's bit update and its `intr = 1` (plain), form the "R" litmus shape: without a full fence on each side the request can be lost on x64 (store buffering) and on arm64. A lost request is served only by a later count in the interpreter, and never in a compiled loop. With a SEQ_CST fence after the update and before the read, the x64 probes lost no request; arm64: UNVERIFIED. | E-F42 | §4.2 `cm_request` and `cm_hook`. |
| F43 | **Cobalt's abort contract.** The interrupt handler: hard or disposed → `HardAbortError`; else soft and not yet thrown → `LuaError(ABORT_MESSAGE)`; else pause or continue; the listener clears `thrownSoftAbort` when not soft-aborted, and interrupts when soft or paused. `handleEvent`: closed check, filter, run, then `isHardAborted()` → `TIMEOUT`, before PAUSE, filter and `GENERIC_ERROR`; `HardAbortError` → `close()` and `TIMEOUT`, with no log. `close()`: flag, interrupt, `removeListener`; `printExecutionState` prints nothing. | E-F43 | §4.4. |
| F44 | **`TimeoutState` listeners.** `addListener` adds the listener and runs it at once, `removeListener` needs the same instance, `refresh()` calls the listeners only when a flag changed, `hardAbort()` and `reset()` always call them, `startTimer` and `setRemainingTime` call none, and a listener that throws propagates out of `refresh()`/`hardAbort()` and skips the listeners after it. `softAbort` and `paused` are plain fields and `hardAbort` is volatile; every listener call holds the `TimeoutState` monitor, with `computerLock`, `threadLock`, `ComputerExecutor.isOnLock` or no CC:T lock, and `close()` runs without that monitor, under `isOnLock` from `shutdown()` or with no lock (`immediateFail`, D40). No path takes `isOnLock` while it holds the `TimeoutState` monitor or `machine.lock`. | E-F44 | §4.4: the listener is one stored instance, guarded, never blocks, never calls CC:T. |
| F45 | **Cobalt's soft-abort text is `<short_src>:<line>: Too long without yielding`, with the line of the innermost Lua frame, also inside `string.find`/`match`/`gmatch`/`gsub`, a `sort` comparator, a builtin and a `load` reader.** The design's frame walk gives the same first line in every one of these shapes. The shapes of F58, F59, F60, F61, F70 and F77 give a different text (§2.2). | E-F45 | D38. |
| F46 | **`xpcall` and the soft abort.** Cobalt runs the message handler for a soft abort (`false\|H:bios.lua:3: …`) and turns a soft abort inside a looping handler into `false, "error in error handling"`. Patched LuaJIT runs no handler and returns the soft-abort text in both. | E-F46 | Planned deviations (§2.2, the `xpcall` rows). |
| F47 | **P4 as CC:T runs it.** A bare loop ends at SOFT; a loop that catches SOFT gets `TIMEOUT` at the hard abort, with a `close()` from the Monitor, in both Cobalt runs during `handleEvent`. Thread names are numbered per JVM; `ComputerThread.stop` waits the full timeout whenever a worker exists, then returns `workerCount == 0`, and after any abandonment it returns false for good. A worker that returns 1.5–3 s after the hard abort has been interrupted and ends with `An internal error occurred`, not `Too long without yielding`. | E-F47 | D43: the P4 bios catches SOFT; checks match the thread-name prefix; screen line 1 proves a prompt abort; `ctx.close(2, SECONDS) == true` proves no abandonment. |
| F48 | **A pending HARD and `reset()` on Cobalt.** HARD set while idle, then a matching event: `TIMEOUT`, no Lua runs. HARD set while idle, then a filtered event (`OK`, then `reset()`), then a matching event: the bios runs normally. A HARD set without the listener, then a normal yield or a return of the chunk: `TIMEOUT`. | E-F48 | D36, D40; scenarios 63–65, 65b. |
| F49 | **An OOM at the start of a trace segfaults, at 9b5cb5f already.** With the cap exhausted, the first hot loop of the state crashes in `trace_abort` → `penalty_pc` with a NULL start pc, because the recorder raised before it set `J->cur.startpc`; a loop that compiled before the cap was reached runs on, and which allocation failed is UNVERIFIED. In the same area, after traces start under an exhausted cap, the assert build fails at `lua_close` with a `close_state` memory-leak assertion, and not when every loop compiles first; the cause is UNVERIFIED. | E-F49 | D45. S6a's out-of-memory tests compile their loop before they exhaust the cap. |
| F50 | **Cost and reach of the count hook.** Count 10⁴ costs up to +24 % on interpreted code (geometric mean), the same at 10⁵, and nothing in compiled code; at count 1,000 a large loop body no longer compiles. The hook never runs inside a compiled loop unless a request arrives. | E-F50 | D42; D41 (no hook-written position). |
| F51 | **Allocation inside the hook.** `lua_getstack`, `lua_getinfo(L, "Sl")`, `lua_isyieldable`, `luaJIT_interrupt` and a hook `lua_yield` allocate nothing. The soft-abort message allocates: under an exhausted cap, `pcall` sees `not enough memory` and the soft abort is used up; the hard abort then still ends the machine, through the yield path. The hard-abort value must not allocate: a `lua_pushliteral` in the hook, under an exhausted cap, raises `not enough memory` (`LUA_ERRMEM`) in place of the abort, and every `pcall` frame catches that in turn, while `lua_rawgeti` of a string interned at load allocates nothing and runs no GC step. | E-F51 | §4.2: no special case for the soft abort; the hard abort pushes the interned value (D49). |
| F52 | **At the Lua stack limit, the count hook loses the request.** `callhook` clears `intr`, checks the stack for 1+LUA_MINSTACK (21) slots, and calls the hook only if the check does not raise, so in a frame within 21 slots of the limit (or of the allocated stack when the cap refuses growth) a request raises `stack overflow` before `cm_hook` runs: a compiled loop there is never stopped, a SOFT reaches the program's `pcall` as `stack overflow` and is not sent again (F44), one HARD from a host call at the boundary depth is lost, and with no request a regular count hook raises a spurious `stack overflow` (new with S6a, which installs the hook). Patch 07's poll has the same window, because it calls `callhook`, and D48's parser polls inherit it. | E-F52 | D47. |
| F53 | **The headroom hunk (D47) serves every request at the stack limit.** With the hunk of §4.9, the window cases of F52 end ABORTED, a SOFT in the window reaches the program's `pcall` as the soft-abort text, and no regression case changes the other way; under an exhausted cap, the growth raises `not enough memory` with the request still armed, and the hook runs at the first catching frame that has room, or `cm_resume` returns ERROR `not enough memory` if no frame up to the bios top has room. Cost: none outside the window; inside it, on Windows, 0.36 ms per hook call, because LuaJIT's allocator copies the stack for the growth and for the shrink; on Linux, none measurable. | E-F53 | D47; §4.9. |
| F54 | **`lj_state_relimitstack` can shrink the stack under a live frame: a segfault from pure Lua, at 9b5cb5f already.** It shrinks the stack to LJ_STACK_MAX when `top < LJ_STACK_MAX - 1 - LJ_STACK_ERREX`, but a Lua frame entered while the stack has the headroom size can end up to 41 slots above LJ_STACK_MAX; if that frame catches an error, `top` is low, the stack shrinks, and the frame then writes its registers past the end of the block. Recipe: recurse to within 42 slots of the limit; catch a stack overflow there; return 13 frames; call a function with 200 registers whose first statement is `pcall(error, 'x')`. A probe fix (shrink only when `top - stack < LJ_STACK_MAX - LJ_MAX_SLOTS`) removes the crash in every probe; its side effects are UNVERIFIED. | E-F54 | D45. D47 adds no new way to reach it and does not fix it. |
| F55 | **A C resumer runs a bytecode after the hard abort.** A hook yield leaves a `->cont_hook` pseudo-frame, which re-dispatches the interrupted bytecode with no hook, so each time a C library function (`table.sort`, `__lt` from `sort`, `gsub`, `string.format`, or BC_CAT through `__concat`) resumes a hook-yielded coroutine, that coroutine runs one more bytecode. If the re-run bytecode is a CALL of a host function, a CC:T API call runs after `aborting` is set, where Cobalt runs none; nested `string.format` calls whose `__tostring` functions are `wrap` functions multiply the re-runs per level, and three levels did not end in the probes; with the `api_call` guard (I18), no host call runs after `aborting`, and all other cases keep their results; with the hook yield only in the bios coroutine (§4.2, I20), the multiplication ends (F69). | E-F55 | The hook yields only in the bios coroutine (§4.2, I20, F69); I18; §5. |
| F56 | **A `load` reader that is a host function makes host calls with no bytecode between them.** The hook never runs there, so HARD and CLOSE are ignored: a reader that returns `" "` never grows the lexer buffer, so the cap never ends it, and other readers run until the cap; Cobalt hangs in the same shapes, because its function reader does not poll. CC:T reaches it after S4 (`os.setComputerLabel(" ")`, then `load(os.getComputerLabel)`); with the `api_call` guard it ends ABORTED after HARD and after CLOSE. | E-F56 | I18. D48's `lex_more` poll also ends it (F58). |
| F57 | **The parser is unpolled, and some sources make it quadratic.** The parser runs no bytecode, so the hook never runs during `load`, and the label check (`gola_findlabel`), `gola_fixup` at the end of a scope and the jump list of an `or` chain (`jmp_append`) cost O(n²): a 9.3 MB source of labels returns up to 12.9 s after a HARD made during the parse, where CC:T abandons the worker after 3 s and Cobalt, whose string reader polls once per byte, stops such a parse. Cobalt's `load` of a string lets the soft abort out, so `pcall(load, s)` returns `false, "bios.lua:3: …"`; without a poll, LuaJIT raises it after the parse, outside that `pcall`: `bios.lua:4: …`, uncaught. | E-F57 | D48; §2.3 item 26. |
| F58 | **The parser poll (D48) serves every request in the prototype's shapes and changes no parse result, except that a Lua stack overflow inside the parser now raises from `load(s)` (`pcall(load, s)` returns `false\|stack overflow`, where the build without D48 returns `true\|nil\|stack overflow`).** `load` of a string gives Cobalt's text and traceback (`false\|bios.lua:3: Too long without yielding`); a soft abort that lands in a parser poll of a function reader's source gives `nil` and the position of the `load` call (`nil\|bios.lua:9: …` for one piece, `nil\|bios.lua:7: …` for 60 KB pieces), where Cobalt raises it at the reader's next call, with the reader's line (`nil\|bios.lua:4: …`). Each part is needed (the `gola_fixup` poll, the end of the old skip rule, the rethrow), the cost is not measurable on ordinary Lua and a few percent on a token-dense source, and the unpolled stretches left are linear in the input, at most 34.9 ms (a 30 MB long comment). Under the 64 MiB cap a source is at most about 30 MB; this bound is an estimate. | E-F58 | D48; §4.10. |
| F59 | **A soft abort during a default-comparator `table.sort` is raised inside `sort`.** Patch 07 polls `sort`'s partition loops, so the hook runs there with `sort` as frame 0, and an enclosing `pcall` catches the abort: `false\|bios.lua:3: …`. Cobalt's heapsort never polls (`Cob/lib/TableLib.java:284-342`), so Cobalt raises the abort after `sort` returns, outside that `pcall`: `bios.lua:4: …`, uncaught. | E-F59 | A planned deviation (§2.2, scenario 69). |
| F60 | **`coroutine.wrap` adds its caller's position to a string error.** LuaJIT's `wrap` re-raises a string error through `lj_err_callermsg`, so a soft abort in a `wrap` function called from Lua code shows two positions (`bios.lua:5: bios.lua:3: Too long without yielding`), where Cobalt's `Wrapped` rethrows the error unchanged (`bios.lua:3: …`). `pcall(wrapfn)` (a C caller) gives the same text on both, and S6b's F1 wrapper removes the difference (M1.md:1052). | E-F60 | A planned deviation until S6b (§2.2, scenario 70). |
| F61 | **A tail call removes the frame that D38's walk would find.** A soft abort inside a polling C function reached by `return string.find(…)` or `return load(src)` gets the position of the caller's caller (`false\|bios.lua:2: …`), where Cobalt gives the line of the `return` (`false\|bios.lua:4: …`). LuaJIT without D48 gives the same text for `string.find`. | E-F61 | A planned deviation (§2.2, scenario 72). |
| F62 | **`lua_sethook` resets the count.** It sets `hookcount = hookcstart = count`, which replaces the `hookcount = 1` of an earlier `cm_request`. `intr` stays 1, so compiled code exits and serves the request, but the interpreter first runs up to 10⁴ bytecodes, host calls included. | E-F62 | F2, F41. CC:T never requests before `cm_load`. |
| F63 | **Two Option B races.** The Monitor's `close()` can be missing: its `refresh()` already sends HARD and the hook serves it at once, and `immediateFail` (from `abortWithTimeout()`) calls `close()` only if `ComputerExecutor.machine` is not null, which the worker's `shutdown()` may set to null first. CC:T starts its second worker lazily (a `queue()` with no idle worker and `workerCount < 2` adds `ComputerCraft-Computer-Worker-1`), so after B5, B6's first tick can come while the first worker still runs `shutdown()` and the REPEAT unit: a new worker name with no abandonment. | E-F63 | D43: B5 prints whether a Monitor `close()` came, and only B6 requires one. No worker-name check: B3's `ctx.close(2, SECONDS) == true` proves that no worker was abandoned (F47). |
| F64 | **What the test tools can see.** TSan models neither `__atomic_thread_fence` (gcc prints `-Wtsan` for it) nor the VM's accesses to `intr` inside the uninstrumented library, so a clean TSan run covers races on `cm_machine`'s fields only, not F42's ordering. `lua_gethookmask` masks with HOOK_EVENTMASK (0x0f), so it cannot show HOOK_ACTIVE (0x10), the flag that F40 leaves set; `G(L)->hookmask & HOOK_ACTIVE` shows it. `machine_test.c` has no per-case watchdog (only `machine-test.sh`'s `timeout` of 900 s bounds a run, and it names no case), and `run-harnesses.sh` passes preempt with 33 OK of 35 and the two expected hangs (`X_finalizer_loop`, `X_lua_hook_loop`); "25/25" (PLAN.md:15) counts only the loop shapes. | E-F64 | §6.1 items 13–15; §8.2 step 1, §8.3 item 2. |
| F65 | **Without D49, a hard abort on a stack that cannot yield costs one raise per Lua `pcall` frame.** The hook's `lua_error` (and the guard's) is a Lua error: each `pcall` or `xpcall` frame on a stack that cannot yield catches it, and the re-armed hook raises again at that frame's next bytecode. A pure-Lua program under the 64 MiB cap can hold enough nested `pcall` frames (`cascadeS_120`, §6.1 13q; its variant `cascadeM_120` uses `gsub` callbacks) to keep the worker up to 3.37 s after HARD or CLOSE, where CC:T interrupts the worker after 1.5 s and abandons it after 3 s; Cobalt stops at once (its `pcall` nesting also stops at about 100 levels), and SOFT is not affected (one raise). | E-F65 | D49; §2.3 item 29. |
| F66 | **The abort error (D49) ends the prototype's shapes and changes no other outcome.** Each C frame costs at most two throws when it holds a `pcall` frame, no message handler runs, `coroutine.wrap` re-raises the abort error as it is, no status changes in the regression, and ASan and UBSan report nothing on Ubuntu 26.04. `cascadeM_120` (F65) cannot run on a 1 MiB thread on any build: its 120 nested `gsub` calls overflow the native stack during setup, before the request. It needs S6b's C-stack guard. The C stack bounds the C frames, and a throw through k C frames that hold no `pcall` frame costs O(k²) in the search phase, with or without D49, as any error does: 4,000 nested `sort` comparators without `pcall` end up to 175 ms after HARD. | E-F66 | D49; §4.11. |
| F67 | **A fast function that tail-calls itself through its own metamethod ignores every request.** `tostring`'s C fallback and `ffh_pairs` (`pairs`, `ipairs`) hold the only two `FFH_TAILCALL` returns: when the metamethod is the function itself (`__tostring = tostring`, or `__call = tostring` with `__tostring = o`), the VM tail-calls it again, forever, with no bytecode, no count hook and no poll, and under CC:T the worker spins for good. With a poll at the start of both C fallbacks (D50), every shape ends ABORTED after HARD or CLOSE, SOFT gives the soft-abort error at the first Lua frame (`false\|bios.lua:3: Too long without yielding` for `pcall(tostring, o)` on line 3), and the regression shows no other change; Cobalt raises `false\|bios.lua:3: stack overflow` at once for `tostring` and `pairs` (`bios.lua:7` for the `__call` shape) and reads no `__ipairs`, so `pcall(ipairs, o)` returns `true` and its iterator. | E-F67 | D50; §2.2; §4.12; Tier 0 13r. |
| F68 | **`table.concat` of numbers with a large exponent kept the worker up to 88 s after HARD; D50's poll ends it at the next element.** `table.concat` formats each number with patch 05's round trip (format `%.15g`, scan it back with `lj_strscan_scan`, use `%.17g` if the value differs), and the scan of a 15-digit text with an exponent near ±300 is slow, so one call runs no poll for a long time, also on a trace, which calls `lj_buf_puttab` directly. With a poll before each element of `lj_buf_puttab` and no compiled `table.concat` (D50), HARD and CLOSE end within one element, also in a hot loop; Cobalt does not poll in `table.concat` either, but the same call ends there before CC:T's 1.5 s interrupt. | E-F68 | Fixed in S6a (D50, §4.12); a soft abort inside the call is a planned deviation (§2.2, F77). |
| F69 | **The bios-only hook yield closes F55 and changes no other status.** With `cm_hook` yielding only in the bios coroutine (§4.2), `fmt_chain` with three levels, a hang before, ends ABORTED, and the regression shows no other status change; the soft abort is unchanged, and the cost is two throws where one hook yield passed a Lua-created coroutine that loops under `pcall`. No sanitizer report, except a native stack overflow during the setup of runs on a 1 MiB thread with and without the change (S6b's C-stack guard). No C function in the curated state catches the abort error and keeps resuming a coroutine; C loops whose callback is a catching C function (`pcall`, `xpcall`, `coroutine.resume`) go on until their next poll (`table.sort`, `string.gsub`, and `string.format` with D50's format poll, F70). Lua code cannot resume the bios coroutine: whenever Lua code runs, it is running, or normal when it has resumed another coroutine, and `coroutine.resume` refuses both. | E-F69 | §4.2; I16, I20; Tier 0 13q. |
| F70 | **`string.format` with a C `__tostring` makes one unpolled C call per `%s` argument; D50's format poll ends it at the next conversion.** Without the poll, a C `__tostring` (`table.maxn` or `table.concat` over a large table, or `pcall` with a C `__call`) or a slow number conversion runs no bytecode for up to about 29,000 arguments in one call, and a probed shape does not end 120 s after HARD, where CC:T abandons the worker after 3 s and Cobalt runs on as well. With the poll, a soft abort that arrives there is raised inside `format` with the line of the `format` call, which a `pcall` around the call catches (Cobalt: the next interpreted instruction, outside that `pcall`); `o` is taken after the poll, because the poll can reallocate the Lua stack; `format` keeps its output in `G->tmpbuf` across the poll, so a hook run that returns normally and allocates or runs the GC corrupts it (I21); at `%s` of anything but a string the recorder stitches, stops or aborts the trace, so `format` runs from the interpreter; at the C-stack edge (a 1 MiB thread), the poll's throw path needs as much C stack as a Lua `__tostring` at the same place, one `sort` nesting level more than a hook at a bytecode, so it adds no new C-stack edge (S6b's C-stack guard); and the regression shows no other change. | E-F70 | D50; §2.2; §4.12; I21; Tier 0 13q, 13r. |
| F71 | **Every C loop of the curated state that calls a callable per iteration polls (D50), and one callee call stays in flight.** The loops are `table.sort` (comparator, `__lt`), `string.gsub` (function and table replacement, `__index`), `string.format` (`__tostring`), the `load` reader, an `xpcall` handler and `lj_meta_cat` (BC_CAT: up to 197 `__concat` calls in one instruction, which no probed trace held); finalizers are unreachable, the other call sites are removed or not opened, and `lua_concat` gets only strings and numbers. `format`, `gsub`, the `load` reader and `lj_meta_cat` poll before each callee call, `sort` polls after at most 11 comparisons (with `string.find` as the comparator, 7 of them are plain scans of a long string), and an `xpcall` handler runs once per ordinary error and never for the abort error, so the stretch left is one callee call, or up to eleven comparisons for `sort`. The slowest single C call bounds each call outside a rehash (F79), and the longest stretch measured is 0.71 s (`sort` with `string.find`). | E-F71 | §1.1 "Known gaps"; §2.3 item 30; D50; §9. |
| F72 | **D48's skip delayed a request by up to 4,096 callee calls; with no skip, the next poll serves it.** A request that arrived while the hook ran from a poll, after its load of `intr_req`, armed `intrskip` = 4,096, and in a C loop with C callees (`string.format` or `gsub` with `table.maxn` as `__tostring` or `__index`) each skipped poll followed a whole callee call, so HARD returned up to 13.8 s later; a re-sent request did not end the skip, and under CC:T a SOFT that the listener sends again when only `paused` changes opens the window. With `g->intrskip = 0` after every normal return, the same probes end at the next poll, a hook that re-arms runs again at the next poll, and Tier 0 13n's skip case keeps its result. | E-F72 | D50 (§4.12, I23); F35; §4.2 "Spurious calls". |
| F73 | **A sweep of every Lua-reachable C path found the stretches that run over 100 ms after HARD with no poll.** They are C loops with a costly step (the argument conversions of `math.min`, `math.max` and `string.char`, each O(length) for a numeric string; `table.concat` (F68); `table.insert(t, pos, v)` over a border far out in the hash part; `unpack` over number keys that share one hash chain; `max_expand`, which scans a whole set per subject char; one concatenation with C `__concat` calls), one callee under a polled loop (F71), the rehash of colliding number keys (F79), JIT traces (F80), single calls (`string.gsub`'s `add_s`, plain `string.find`) and the throw through nested C frames (F66); every other path stays below 100 ms, measured or bounded by reading. The worst kept a worker 691 s after HARD (`math.max` over 29,000 copies of a 30 MB numeric string), and Cobalt runs on in most of these shapes too. | E-F73 | D50 (§4.12, F74); §1.1 "Known gaps"; §2.3 item 30. |
| F74 | **A poll before each step ends every C-loop stretch of the sweep within one step, and changes nothing else.** With §4.12's polls and no skip, each shape of those loops ends at most 31 ms after HARD or CLOSE (one conversion of a 29 MB numeric string), on Windows, AlmaLinux 8 and Ubuntu 26.04 under ASan and UBSan, also where a trace held the loop before. The regression shows no other change: the only differences are the changed shapes and run-to-run variation that reruns confirm, with no new ASSERT line, no new sanitizer report and `cm_free` 0 in every run. The prototype compared its sets with the build without the change on Windows (every set, release and assert), AlmaLinux 8 (every set, release and assert) and Ubuntu 26.04 (`lreg`, `lr3`, `qr` and `sf`, only the assert build under ASan and UBSan); on both Linux systems `lreg`, `lr3` and `st` ran only on the build before `string.char`'s convert-first loop and `unpack`'s re-check. The shared regression harness then ran every set of each platform on the final build: on Windows and AlmaLinux 8 release and assert, on Ubuntu 26.04 again only the assert build under ASan and UBSan, and on both Linux systems also on a 1 MiB thread. It gave the prototype's outcome in every case that the prototype had run there. | E-F74 | D50; §4.12; Tier 0 13s. |
| F75 | **What the new polls hold across the hook.** `table.concat` keeps its output in `G->tmpbuf` across its poll, as `string.format` does: a hook run that returns normally and uses the buffer corrupts the output, memory-safely. `string.char` takes `G->tmpbuf` only after all its conversions, so it does not depend on I21; a build that took the buffer first crashed under a hook that broke I21. `unpack` checks its stack room again after a poll that served a request, because a hook that runs the GC can shrink the stack below the room that `lua_checkstack` made; a build without the check wrote past the stack under such a hook. | E-F75 | I21, I22; Tier 0 13s (`concat_soft_normal`, `i21_break_char`, `i21_break_unpack`). |
| F76 | **A poll with a Lua frame on top needs the PC that the VM saved.** `lj_meta_cat`'s poll is the only one with a Lua frame on top. The hook runs in `lj_vm_cpcall`'s C frame, where `lua_getinfo` looks for that frame's PC and finds none, so `soft_raise` skipped the frame: a soft abort in a top-level concatenation had no position, and in a function it named the caller's line. With `lj_dispatch_intrpoll` copying the saved PC into that C frame, the message names the concatenation's line on every platform. | E-F76 | §4.12 (`lj_dispatch_intrpoll`); Tier 0 13s `soft_cat_top`, `soft_cat_fn`. |
| F77 | **A soft abort inside the new polls is raised inside the call.** Inside `math.max`, `math.min`, `string.char`, `table.concat`, `table.insert(t, pos, v)` or `unpack` it names the line of the call, and a `pcall` around the call catches it, where Cobalt finishes the call and raises the abort at the next instruction, outside that `pcall`; inside a concatenation it names the concatenation's line, in the same function, so it differs from Cobalt only when the next instruction is on another line (`bios.lua:6:` against Cobalt's `bios.lua:7:` for a top-level concatenation). A soft abort caught inside `table.insert(t, pos, v)` leaves the slots that the loop moved (one value twice, the new value missing), as after any error in that loop; the other functions change nothing that the program sees. | E-F77 | Planned deviations (§2.2); Tier 0 13s SOFT. |
| F78 | **D50's polls cost almost nothing with no request pending, except where a trace compiled `table.concat`.** Each poll is one load and one branch. Per conversion, element, slot, lookup or call, the measured difference is a fraction of a nanosecond, in the interpreter and in compiled code. It is largest for `string.char` in the interpreter, where the poll comes with a second loop over the arguments. `table.concat` is no longer compiled, so a call that a trace held before now stitches or ends the trace: up to +41 % for a call of 10 short strings. | E-F78 | D50 accepts it; §4.12 "Cost". |
| F79 | **The rehash of a table whose number keys share one hash chain is one unpolled O(n²) call.** `lj_tab_resize` reinserts each key with a lookup that walks the chain, `hashnum` has no seed, so Lua code can craft such keys, and the reinsert loop holds a half-filled node array that only a local refers to, so no poll can run inside it; a constructor of such keys in `load` rehashes its template between two parser polls. A table store kept the worker up to 270 s after HARD (524,288 keys), and Cobalt shows the same kind of stretch for keys crafted for its own hash. Two fixes cut it: reinsert without the lookup (prototyped alone, on Windows release only), or a per-state seed in `hashnum` and in the JIT's inline hash (not prototyped), which also removes the long chain walks of `unpack` and of single lookups. | E-F79 | Known gap (§1.1). D50 places the fix in S6b; D50 (b) moves the first fix into S6a. |
| F80 | **A JIT trace that makes many data-sized calls (string calls, string-to-number conversions, `#t` over colliding number keys) runs unpolled between its tests of `intr`.** Patch 01 tests `intr` only at a trace's start and at its loop, and `lj_dispatch_intrpoll` refuses to run on a trace, so a trace of many plain `string.find` calls over a long subject, of `string.rep` calls, of conversions of long numeric strings (IR_STRTO, also from `math.max` and `string.char` on a trace, by reading), or of `#t` over a table whose last array slot is set and whose number keys share one hash chain (IR_ALEN calls `lj_tab_len`, whose absent probes walk the chain) kept the worker up to 17.7 s after HARD; `table.concat` no longer compiles (F68). Two fixes cut it: an `intr` test after each IR call whose cost grows with its data, IR_ALEN included (or after every call), or no recording of a string coercion (not prototyped). | E-F80 | Known gap (§1.1); D50 places the fix in S6b. |

### 3.3 Baseline: what S6a replaces (NOW)

| Where (NOW) | What it does now | S6a |
|---|---|---|
| `cclj_machine.h:8-15` | Four run-context tags; none fits a hook. | Add `HOOK` (§4.1). |
| `cclj_machine.h:17-28` | Thread rules: one thread at a time. | Add the `cm_request` exception. |
| `cclj_machine.h:58-59` | `CCLJ_ABI 3` | 4 |
| `cclj_machine.h:69-70` | Statuses 0–5; "6 stays reserved for S6a's CM_ST_ABORTED". | `CM_ST_ABORTED 6`, `CM_RQ_*`, `CM_ABORT_TEXT`, `cm_request`, `cm_test_abort`, `cm_test_i21break`. |
| `machine.c:5-22` | Rules: no word on hooks. | A rule for `cm_hook` and the one `lua_sethook`. |
| `machine.c:28-30` | No `luajit.h`. | `#include "luajit.h"` (the lint forbids only `jni.h` there, `lint-natives.sh:164`; the Lua headers are forbidden only in `jni_machine.c`, `:173-181`). |
| `machine.c:75-78` | `intr_req` padded to its own cache line; "Unused in S1". | Used: `CM_RQ_*` bits, atomics only. |
| `machine.c:570-576` | `api_call` phase 1: argument checks; no abort test. | The I18 guard, which throws the abort error (D49). |
| `machine.c:741-816` | `load_body` steps 1–7; no hook. | Step 7b: the interned abort text (D49). Step 8: the hook. |
| `machine.c:971-1000` | `frame_text` decides "C frame" inline (`:978`). | Shares `frame_is_c` with `soft_raise`. |
| `machine.c:1047-1049` | `resume_body` fetches `co` from `co_ref` and type-checks it. | Then writes `co_L`, the only coroutine that the hook may yield (I20). |
| `machine.c:1102-1130` | After `lua_resume`: YIELD keeps the machine; 0 is RETURNED; an error is ERROR. | `aborting` or `LUAJIT_ERRABORT` first: ABORTED, DEAD. |
| `machine.c:1134-1169` | `cm_resume`: DEAD, event checks, then the resume. | HARD or CLOSE at entry → ABORTED, no Lua call; clears `soft_done`. |
| `jni_machine.c:16-18` | "Java passes it only while it owns the machine." | The `nInterrupt` exception. |
| `jni_machine.c:131-264` | Six natives. | Seventh: `nInterrupt`. |
| `lint-natives.sh:192-210`, `:256-265` | `lua_sethook` forbidden by name and by `nm`. | Exactly one call, in `machine.c`; `nm` keeps it out of `jni_machine.o` (§4.6). |
| `natives/tests/README.md:84` | The lint table: `lua_sethook` forbidden; `nm` checks "the four Lua functions". | `lua_sethook` once, in `machine.c`; `nm` checks four names in `jni_machine.o` and three in `machine.o` (§4.6). |
| `01-interrupt.patch` (`callhook`, `lj_dispatch.c:388-418`) | Clears `intr`, then a stack check that can raise before the hook (F52). | D47: at the stack limit the count hook gets the error-handler headroom (§4.9). |
| `lj_err.c` (`err_unwind`), `lib_base.c` (`lj_ffh_coroutine_wrap_err`), `luajit_rolling.h` | Every `pcall` frame catches every error. `coroutine.wrap` re-raises an error as `LUA_ERRRUN`, with its caller's position for a string (F60). | Patch 01, D49: the status `LUAJIT_ERRABORT` and `luaJIT_abort`; only the outermost `pcall` frame of a C frame catches it; `wrap` re-raises it as it is (§4.11). |
| `lib_base.c` (`ffh_pairs`, `tostring`'s C fallback) | A metamethod that is the function itself makes the fast function tail-call itself forever, with no bytecode and no poll (F67). | D50, patch 07: `lj_intr_poll` first (§4.12). |
| `lj_strfmt.c` (`lj_strfmt_putarg`, `:368-476`) | `string.format` calls a C `__tostring` once per `%s` argument, or converts a number, with no bytecode and no poll between conversions (F70). | D50, patch 07: `lj_intr_poll` before each conversion, before `o` is taken (§4.12). |
| `lib_math.c` (`math_min`, `math_max`), `lib_string.c` (`string_char`, `max_expand`), `lib_table.c` (`table_insert`), `lib_base.c` (`unpack`), `lj_buf.c` (`lj_buf_puttab`), `lj_meta.c` (`lj_meta_cat`) | One C call converts every argument, moves every slot, looks up every index, scans a whole set per subject char, formats every element or makes every `__concat` call of one concatenation, with no poll between the steps (F68, F71, F73). | D50, patch 07: `lj_intr_poll` before each step (§4.12). |
| `lj_ffrecord.c` (`recff_table_concat`) | A trace calls `lj_buf_puttab`, where no poll can run (F68). | D50, patch 07: `table.concat` is not compiled (§4.12). |
| `02-xpcall-handler-in-hook.patch` | `lj_err.c` only. | Adds a `lj_load.c` hunk (D39). |
| `07-interruptible-patterns.patch` | Polls in the pattern matcher and in `table.sort`; skips 4,096 polls after every normal hook return (`lj_dispatch.c:488`). | D48: polls in the parser too; `load` of a string re-raises a run-time error from the parse (§4.10). D49: both forms of `load` re-raise the abort error (§4.11). D50: polls in the C loops of §4.12's list, and no skip after a normal hook return (§4.12). |
| `NativeMachine.java:12-27` | Lock javadoc: never held across a native call. | The `nInterrupt` exception (L3). |
| `NativeMachine.java:48-55`, `:64`, `:66-71` | `Outcome` doc; `ABI = 3`; statuses 0–5. | `ST_ABORTED`; `ABI = 4`; `RQ_*`. |
| `NativeMachine.java:207-223` | `close()` only marks a running machine. | Sends CLOSE while running, on every call. |
| `NativeMachine.java:232-237` | `stateName()`. | Kept; add `stateText()` (D41). |
| `NativeMachine.java:305-317` | Six native declarations. | `nInterrupt`. |
| `NativeLibrary.java:37-56` | Loads, checks the ABI. | Also links `nInterrupt`. |
| `LuaJITMachine.java:38-48` | Class doc: "Aborts (S6a) … not implemented yet". | Rewrite. |
| `LuaJITMachine.java:75`, `:96-139` | `env` only; no listener. | `timeout`, `listener`; `addListener` last. |
| `LuaJITMachine.java:162-228` | `TIMEOUT` only at `:183` and `:202`; a status 6 would reach the INTERNAL branch at `:221-227`. | `ST_ABORTED` → `TIMEOUT`; D40 checks. |
| `LuaJITMachine.java:230-234`, `:236-243` | `printExecutionState`: state only; `close()`: `vm.close()`. | D41; `removeListener` first. |
| `MachineSpecs.java:66-94`, `:213-218`, `:250-261` | Class doc; anonymous timeout; `Env.event` with no `reset()`. | `SpecTimeout`; `reset()` after each step; triggers; an action before the machine is constructed (scenario 71). |
| `MachineSpecs.java:1270-1273`, `:1404-1416` | Option B watchdog 120 s; B3 `ctx.close(1, SECONDS)`. | 180 s; B5, B6; B3 `ctx.close(2, SECONDS)`. |
| `SpecAPI.java:27-38` | Latches, `machine`. | `timeout`, `gates`; `gate`, `soft`, `hard`, `silentHard`. |
| `BridgeProbe.java:812-817`, `:853-857`, `:934-944` | YIELD after `close()` while running. | ABORTED (§6.2 item 26); a host function `ws` for item 27. |
| `common/build.gradle:325-334`; `.github/workflows/build.yml:465`, `:529` | No stress task. | `lockStress` (§6.5), with `LuaJITMachine`'s log level at `error`. |

---

## 4. Design

### 4.0 Files

| File | Change | Your review |
|---|---|---|
| `natives/src/cclj_machine.h` | ABI 4, `CM_ST_ABORTED`, `CM_RQ_*`, `CM_ABORT_TEXT`, `cm_request`, the `HOOK` tag, the thread rule, `cm_test_abort`, `cm_test_i21break` | line by line |
| `natives/src/machine.c` | `luajit.h`; struct fields (`co_L` among them); `frame_is_c`, `soft_raise`, `push_abort_text`, `cm_hook` with the bios-only yield (I20); `api_call`'s guard (I18, D49); `load_body` steps 7b and 8; `resume_body`'s `co_L` store and step 7; `cm_resume` entry; `cm_request`; the test hooks `cm_test_abort` and `cm_test_i21break`; comments | line by line |
| `natives/src/jni_machine.c` | `nInterrupt`; the file comment | line by line |
| `natives/luajit-patches/01-interrupt.patch` | D47: `callhook`'s slow path; `lj_state_hookgrowstack`, `lj_state_hookrelimitstack` (§4.9). D47 replaces the `callhook` hunk (`lj_dispatch.c`) with two hunks and adds two file sections, `lj_state.c` and `lj_state.h`. D49: `LUAJIT_ERRABORT` and `luaJIT_abort` (`luajit_rolling.h`, `lj_err.c`); `err_abortframe` and its call in `err_unwind`; the `coroutine.wrap` re-raise (`lib_base.c`); two `Makefile.dep` lines (§4.11). The regenerated patch 01 has 11 file sections and 19 hunks; at 9b5cb5f the patch has 6 and 8 (E-S4.11) | line by line (the hunks) |
| `natives/luajit-patches/02-xpcall-handler-in-hook.patch` | D39: the `lj_load.c` hunk (§4.5); 2 hunks in all | line by line (the hunk) |
| `natives/luajit-patches/07-interruptible-patterns.patch` | D48: polls in `lex_scan`, `lex_more`, `gola_fixup`; the `load` rethrow; reworded comments (§4.10). D49: both `load` forms re-raise the abort error (§4.11). D50: the polls of §4.12's list in `lib_base.c`, `lib_math.c`, `lib_string.c`, `lib_table.c`, `lj_buf.c`, `lj_meta.c` and `lj_strfmt.c`; `table.concat` not compiled (`lj_ffrecord.c`); no skip and the saved PC in `lj_dispatch_intrpoll`; the header and `intrpoll`'s doc comment (§4.12). The regenerated patch 07 has 14 file sections and 38 hunks; at 9b5cb5f the patch has 6 and 17 (E-S4.12) | line by line (the new hunks) |
| `natives/luajit-patches/README.md` | the texts that §4.5 (02, D39), §4.9 and §4.11 (01, D47, D49), and §4.10, §4.11 and §4.12 (07, D48, D49, D50) give, under "Differences from the `docs/` copy" | diff |
| `natives/luajit-patches/build-patched-luajit.sh` | the comment at :20 only (D48, D49, D50) | diff |
| `natives/tests/lint-natives.sh`, `natives/tests/README.md` | §4.6; the lint table (`README.md:84`); `lockStress` in the JavaExec task list (`README.md:214`) and the CI table (`:236-237`) | diff |
| `natives/tests/machine/machine_test.c` | items 13 and 14; the case watchdog; the new host functions | skim |
| `docs/port-1.21.1/artifacts/s6a/` | `EVIDENCE.md` and the bios files of Tier 0 13m and 13s (`bios/`, with their `README.md`), all in commit 0; the TSan harness and its script (item 15) | skim |
| `…/natives/NativeMachine.java` | `ST_ABORTED`, `RQ_*`, ABI 4, `interrupt`, `close`, `stateText`, `nInterrupt`, javadoc | line by line (lifecycle) |
| `…/natives/NativeLibrary.java` | links `nInterrupt` | diff |
| `…/computer/LuaJITMachine.java` | listener, constructor, `handleEvent`, `close`, `printExecutionState`, javadoc | line by line |
| `BridgeProbe.java`; `MachineSpecs.java`, `SpecAPI.java`; new `LockStress.java` | Tier 1 (items 18–27); Tier 2 and Option B; the stress test | skim |
| `common/build.gradle`; `.github/workflows/build.yml` | `lockStress`; the CI steps at `:465` and `:529`; the job comment (`build.yml:10-12`) | diff |
| `docs/port-1.21.1/` | this spec with "As built" notes; M1.md, DESIGN.md and PLAN.md at close | diff |

A hunk count is the number of `@@` lines that a patch file has for its files; an `#include` line counts only when it has a hunk of its own.

No changes to `build-natives.sh`: it already compiles the glue with `-funwind-tables` (`:126`), which a Lua error through a hook needs, and it exports any `Java_*` symbol (`:155`, `:210`). No code change to `build-patched-luajit.sh`: the changed patches keep their numbers, and the script applies `0*.patch` (`:56`; E-S4.11). The script's comment at `:20` changes (§2.3 item 22 gives the text); §4.0's table lists that edit. `natives/src/cclj.c` keeps its M0 self-test (`:168-315`); the lint still exempts it.

### 4.1 C API (`cclj_machine.h`)

```c
/* (tags) */
**   HOOK           cm_hook and the functions only it calls: the count hook (S6a). It runs on the thread of the
**                  lua_resume, between two bytecodes of any coroutine of the machine, or inside a C library function
**                  or VM helper that polls (patch 07; frame 0 is that C function, or for lj_meta_cat's poll the Lua
**                  function of the concatenation, F76; nothing is yieldable). It may raise or throw
**                  the abort error (luaJIT_abort, D49), and may yield only in the bios coroutine, when
**                  lua_isyieldable. It never calls Java. A path that returns normally calls no Lua API function
**                  that allocates or runs the GC: string.format and table.concat poll with their output in
**                  G->tmpbuf (I21).

/* (the both-tags sentence, :15, gains) push_abort_text carries HOOK and LUA_CFUNCTION: cm_hook and api_call's
** guard both call it. */

/* (thread rules, new bullet) */
** - The one exception (S6a): cm_request may run on any thread while the machine is alive, also while another thread
**   owns it and from a cm_host_fn. It touches only intr_req (atomics) and calls luaJIT_interrupt. A cm_request that
**   overlaps cm_free is a use after free: NativeMachine calls it only under its lock while the handle is not 0.

#define CCLJ_ABI 4                 /* NativeMachine.ABI must match; checked once after System.load. 3 (S2): events
                                      and the filter record. 4 (S6a): cm_request and CM_ST_ABORTED */

#define CM_ST_ABORTED   6          /* S6a: a hard abort, or close() while running, ended the machine ->
                                      MachineResult.TIMEOUT; dead; message CM_ABORT_TEXT, no traceback */

/* Request bits of cm_request (S6a). */
#define CM_RQ_SOFT   0x1u          /* TimeoutState.isSoftAborted() */
#define CM_RQ_HARD   0x2u          /* TimeoutState.isHardAborted() */
#define CM_RQ_CLOSE  0x4u          /* close() while a resume runs; never cleared */
#define CM_RQ_ALL    0x7u
#define CM_ABORT_TEXT "Too long without yielding"   /* CC:T's TimeoutState.ABORT_MESSAGE */

/* UNPROTECTED, any thread (the exception above), also from a cm_host_fn. With CM_RQ_CLOSE in bits: adds CLOSE and
** leaves SOFT and HARD as they are. Otherwise: bits replace SOFT and HARD (the TimeoutState flags as they are now;
** 0 clears both), and CLOSE stays. If any bit is set afterwards, calls luaJIT_interrupt. Never blocks, allocates,
** raises, or takes the busy flag. CM_ST_OK; CM_ST_INTERNAL for NULL or a wrong magic (nothing written).
*/
int cm_request(cm_machine *m, uint32_t bits);
```

- `cm_resume`'s comment gains: "`CM_ST_ABORTED` when a hard abort or CLOSE ended the machine (in the hook or in `api_call`'s guard), or when HARD or CLOSE was set at entry (then no Lua call)."
- The test hook, under `CCLJ_TEST`: `void cm_test_abort(const cm_machine *m, int *aborting, int *soft_done, uint32_t *req, long *hooks);` reads `aborting`, `soft_done`, `intr_req` and the number of hook calls. Between calls, or from a `cm_host_fn` on the owner thread (phase 2), where Tier 0 counts the host calls made while `aborting` is 1 (13d). The Tier 0 case watchdog also calls it from its own thread while a resume runs. That read races with the hook and serves only the diagnostic line printed before exit 1.
- A second test hook, under `CCLJ_TEST`: `void cm_test_i21break(cm_machine *m, int mode);`. Mode 1 makes every normal return of `cm_hook` first call `lua_pushfstring` and `lua_pop`; mode 2 makes it first call `lua_gc(L, LUA_GCCOLLECT, 0)`; mode 0 restores the design. It breaks I21 on purpose, so that Tier 0 13r and 13s run what I21 protects, and run the I22 sites under a hook that breaks I21, `unpack`'s re-check included (I22, F75). Only the owner thread calls it, between calls.
- `CM_HOOK_COUNT` (10000, D42) lives in `machine.c`: Java never needs it.

### 4.2 `machine.c`

**Includes and rules.** Add `#include "luajit.h"` after `lualib.h` (`machine.c:30`). It declares `luaJIT_interrupt`, and with patch 01 also `luaJIT_abort` and `LUAJIT_ERRABORT` (D49). The file rules (`:5-22`) gain: "`lua_sethook` is called once, in `load_body` step 8. The hook (`cm_hook`, tag `HOOK`) is the only code that yields or raises outside a `lua_cpcall` body or `api_call`, and it yields only in the bios coroutine."

**Struct** (`machine.c:75-106`):

```c
  uint32_t intr_req;         /* ... S6a: CM_RQ_* bits; any thread, __atomic only
                                (cm_request, cm_hook, api_call, cm_resume) */
  ...
  int co_ref;                /* ... (unchanged) */
  lua_State *co_L;           /* S6a, VM thread only: the bios coroutine. resume_body writes it before each lua_resume;
                                L's index 1 anchors co for the whole resume. cm_hook only compares it with L. */
  ...
  int aborting;              /* S6a, VM thread only: the hook or api_call's guard began a hard abort; never cleared */
  int soft_done;             /* S6a, VM thread only: this work unit raised its soft abort (cm_resume clears it) */
  int abort_ref;             /* S6a, D49: registry ref of the interned CM_ABORT_TEXT; load_body step 7b writes it
                                once, before the hook exists; push_abort_text reads it */
#ifdef CCLJ_TEST
  long test_hooks;           /* cm_test_abort: hook calls */
  int test_i21break;         /* cm_test_i21break: 0, or the mode that breaks I21 on a normal return (13r, 13s) */
#endif
```

`cm_new` leaves these fields at 0 (`calloc`). `load_body` step 7b sets `abort_ref`. `co_L` stays NULL until the first resume, and no Lua code runs before then.

**`frame_is_c(ar)`** (`UNPROTECTED`, pure): true for `what == "C"` or a `short_src` that starts with `[builtin:`. `frame_text` uses it in place of its inline test (`machine.c:978`), so both apply one rule.

**`soft_raise(L)`** (`HOOK`; raises, never returns):
1. For `level = 0, 1, …` while `lua_getstack(L, level, &ar)`:
   - `lua_getinfo(L, "Sl", &ar)`; if `!frame_is_c(&ar)` and `ar.currentline > 0`, push `"%s:%d: " CM_ABORT_TEXT` with `short_src` and `currentline` (`lua_pushfstring`), then `lua_error`.
2. If no frame qualifies, push `CM_ABORT_TEXT` and `lua_error`.

`L` is the running coroutine, so the walk sees the frames Cobalt sees (F45). It stops at the first Lua frame: level 0 in Lua code; inside a C function or a builtin, the first level whose frame is not a C frame (level 2 when `pcall` called the C function, because `pcall` keeps its own frame). `lua_getinfo` with `"Sl"` allocates nothing (F51). Only `lua_pushfstring` allocates, and its failure raises `not enough memory` in place of the soft-abort text (F51).

**`push_abort_text(m, L)`** (`HOOK` and `LUA_CFUNCTION`; D49):

```c
/* Pushes the hard-abort value: the CM_ABORT_TEXT string that load_body step 7b interned and anchored in the
** registry. lua_rawgeti allocates nothing and runs no GC step, so under an exhausted cap the push cannot raise
** "not enough memory" in place of the abort (F51). The value is never shown: resume_body writes CM_ABORT_TEXT
** itself, and no Lua code runs after a catch. */
static void push_abort_text(cm_machine *m, lua_State *L)
{
  lua_rawgeti(L, LUA_REGISTRYINDEX, m->abort_ref);
}
```

The hook and the guard always have a free stack slot: `callhook` checks for 1+LUA_MINSTACK slots or gives D47's headroom, and a C function has LUA_MINSTACK slots.

**`cm_hook(L, ar)`** (`HOOK`):

```c
static void cm_hook(lua_State *L, lua_Debug *ar)
{
  cm_machine *m = machine_of(L);
  uint32_t rq;
  (void)ar;
  if (m == NULL) return;
#ifdef CCLJ_TEST
  m->test_hooks++;
#endif
  __atomic_thread_fence(__ATOMIC_SEQ_CST);        /* callhook's g->intr = 0 comes before this load (F42) */
  rq = __atomic_load_n(&m->intr_req, __ATOMIC_SEQ_CST);
  if (m->aborting || (rq & (CM_RQ_HARD | CM_RQ_CLOSE)) != 0) {
    m->aborting = 1;
    luaJIT_interrupt(L);                          /* re-arm: the next bytecode and the next trace entry (F37) */
    if (L == m->co_L && lua_isyieldable(L)) {   /* a hook yield only in the bios coroutine; elsewhere the abort */
      lua_yield(L, 0);                            /* error ends the coroutine (I20). A yield never returns (F38). */
      return;
    }
    push_abort_text(m, L);                        /* elsewhere: the abort error (D49). Only the outermost */
    luaJIT_abort(L);                              /* pcall of this C frame catches it; the next bytecode comes back */
  }
  if ((rq & CM_RQ_SOFT) != 0 && !m->soft_done) {
    m->soft_done = 1;
    soft_raise(L);
  }
#ifdef CCLJ_TEST
  if (m->test_i21break == 1) { lua_pushfstring(L, "%s", "x"); lua_pop(L, 1); }   /* breaks I21 on purpose */
  else if (m->test_i21break == 2) lua_gc(L, LUA_GCCOLLECT, 0);                   /* (S6a.md 4.1, 13r, 13s) */
#endif
}
```

**The bios-only yield (I20, F55, F69).** The hook yields only when `L` is the bios coroutine `co`. In any other coroutine it throws the abort error: the coroutine dies with status 7, `coroutine.resume` returns `false` and the value, `coroutine.wrap` raises it again, and the resumer's next bytecode runs the re-armed hook. So no coroutine but `co` is ever hook-yielded, and `co` is DEAD after the abort (F4). Lua code cannot resume `co` either (F69). So I20 holds, and the nested `string.format` calls of F55 end (F69). The cost: a Lua-created coroutine that loops under `pcall` takes two throws where one hook yield passed it (F69).

**Where `co_L` is written.** `resume_body` writes it right after it fetches `co` from `co_ref` and checks it (below). From S4 to M2 the bios can reach the real registry and remove `co_ref` (M1.md:1111). `co` could then be collected between resumes, and a later Lua-created coroutine could get its address and be allowed to hook-yield. Written per resume, `co_L` always names the thread that L's index 1 anchors while the hook can run. A store in `load_body` step 7 behaves the same before S4 (F69).

What the hook does and does not do:
- **Calls:** `machine_of` (`lua_getallocf`), the two atomics, the read of `m->co_L` (a pointer compare), `luaJIT_interrupt`, `lua_isyieldable`, `lua_yield`, `lua_rawgeti` (`push_abort_text`), `luaJIT_abort`, `lua_pushliteral`/`lua_pushfstring`, `lua_getstack`, `lua_getinfo(L, "Sl")`, `lua_error`. Nothing else, except under `CCLJ_TEST`: `cm_test_i21break`'s modes add `lua_pushfstring`, `lua_pop` or `lua_gc` before a normal return (§4.1).
- **Never:** Java, `lua_sethook`, any call on `co` by name (the bios-only yield only compares `L` with `m->co_L`), a write to `msg`, `state`, `result`, `busy` or `co_L`, a malloc, a lock, or a wait.
- **A normal return (I21):** the path that returns calls only `machine_of` (`lua_getallocf`) and the atomics. It allocates nothing, runs no GC step and does not touch `G->tmpbuf`, which `string.format` and `table.concat` hold across their polls (D50, F70, F75). The soft abort and the hard abort push values only on paths that raise or throw, and the function then unwinds and drops its buffer.
- **Priority:** hard abort (or CLOSE), then the soft abort once, then nothing. PAUSE is not a bit (D21).
- **The hard-abort throw (D49):** `push_abort_text` pushes the interned text, and `luaJIT_abort` throws it with the status `LUAJIT_ERRABORT`. I19 gives the catch rule. §4.11 ("Why the outermost `pcall` of each C frame") gives the cost on a stack that cannot yield (F65, F66). A Lua-created coroutine costs the same: its outermost `pcall` catches one throw, and the next throw ends the coroutine. The push allocates nothing, so an exhausted cap cannot turn the throw into `not enough memory` (F51).
- **Spurious calls:** the regular count (every 10⁴ bytecodes) and a cleared request run the hook with nothing to do; it returns. In a patch 07 poll, such a return sets no skip (I23, D50): a request that arrives while the hook runs, after its load of `intr_req`, is served at the next poll (F72).

**`api_call` phase 1: the host-call guard (I18)** (after the `host_fn` check, `machine.c:571`):

```c
  if (m->aborting || (__atomic_load_n(&m->intr_req, __ATOMIC_SEQ_CST) & (CM_RQ_HARD | CM_RQ_CLOSE)) != 0) {
    m->aborting = 1;                              /* S6a, I18: no host call starts after a hard abort or CLOSE */
    luaJIT_interrupt(L);                          /* re-arm, as the hook does (F37) */
    push_abort_text(m, L);
    return luaJIT_abort(L);                       /* the abort error, as the hook throws it (D49) */
  }
```

- **Why.** Two paths reach a host call after the hook should have stopped Lua. A `load` reader that is a host function makes host calls with no bytecode between them (F56). A request lost to the stack check (F52) waits for the next one; D47 closes that path, and the guard serves such a request at the next host call too. A third path, a C resumer that re-ran the interrupted bytecode, which can be a CALL (F55), is closed by the bios-only yield above; the guard would refuse that host call too.
- **Where.** Phase 1 runs on the VM thread, where a raise is allowed (I1). `aborting` stays a VM-thread field. The load of `intr_req` is the same atomic load as the entry check's. It needs no fence: a load that misses a new request lets this one host call start, and the hook still serves the request (F42).
- **What follows.** The outermost `pcall` of the C frame may catch the throw. `aborting` and the re-arm then end the machine at the next bytecode, as after the hook's throw. The push allocates nothing, and no `xpcall` handler runs (D49).
- **SOFT is not part of the guard.** A soft abort is a Lua error that the program may catch, and host calls after it are normal, as on Cobalt.
- **Probe.** F55, F56, F66 and F69 give the results.

**`load_body` steps 7b and 8** (after `machine.c:813-814`):

```c
  /* 7b. The hard-abort value (D49), interned once while memory is still free; push_abort_text reads it. */
  lua_pushliteral(L, CM_ABORT_TEXT);
  m->abort_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  /* 8. The count hook (S6a), on the creating thread: the only lua_sethook of the machine bridge (F36). */
  lua_sethook(L, cm_hook, LUA_MASKCOUNT, CM_HOOK_COUNT);
  return 0;
```

Step 7 is unchanged: it does not write `co_L`. Step 8 comes after every step that can fail, so a machine whose load failed has no hook and is never resumed. Step 7b runs inside `load_body`'s `lua_cpcall`: a failure is a load ERROR, as for every other step. It comes before step 8, so the hook never runs without the value. `lua_sethook` resets the count, so a request made before `cm_load` waits up to one count or the first trace entry (F62). CC:T never makes one.

**`cm_resume`** (`machine.c:1134-1169`): two changes, both before any Lua call.

```c
  } else if (n > CM_EVENT_MAX - (m->state == CM_NEW ? 1u : 0u)) {     /* unchanged */
    ...
  } else if ((__atomic_load_n(&m->intr_req, __ATOMIC_SEQ_CST) & (CM_RQ_HARD | CM_RQ_CLOSE)) != 0) {
    m->state = CM_DEAD;                                               /* S6a: HARD or CLOSE at entry */
    msg_setz(m, CM_ABORT_TEXT);
    res = CM_ST_ABORTED;                                              /* no Lua call; the event is not delivered */
  } else {
    m->soft_done = 0;                                                 /* S6a: one cm_resume is one work unit (D37) */
    m->in_event = event; ...                                          /* unchanged from here */
```

The event checks keep their order, so a malformed record is still `INTERNAL` (I10).

**`resume_body`** (`machine.c:1047-1049`, `:1102-1130`): `co_L` before the resume, and the abort first after it.

```c
  co = lua_tothread(L, -1);                                           /* unchanged */
  if (co == NULL) return raise_text(L, "bios coroutine missing");    /* unchanged */
  m->co_L = co;                                                       /* S6a: the hook may yield only in co (I20);
                                                                         L's index 1 keeps co alive for this resume */
  ...
  st = lua_resume(co, n);                                             /* 6 */
  if (m->aborting || st == LUAJIT_ERRABORT) {                         /* 7. S6a: YIELD (a hook yield), ERRABORT, */
    m->state = CM_DEAD;                                               /*    ERRRUN, ERRMEM, or 0 after a catch */
    msg_setz(m, CM_ABORT_TEXT);
    m->result = CM_ST_ABORTED;
  } else if (st == LUA_YIELD) {                                       /* unchanged from here */
```

No `yield_filter`, `render_error` or `append_traceback` runs for an abort. `co` may hold a hook-yield pseudo-frame or an error value; DEAD keeps it from ever running again (F4), and `lua_close` frees it. `aborting` is set before every `luaJIT_abort` call, so `st == LUAJIT_ERRABORT` adds nothing today. It keeps the mapping right if a later caller forgets `aborting` (D49).

**`cm_request`** (`UNPROTECTED`, any thread):

```c
int cm_request(cm_machine *m, uint32_t bits)
{
  uint32_t old, nw;
  if (m == NULL || m->magic != CM_MAGIC) return CM_ST_INTERNAL;
  bits &= CM_RQ_ALL;
  old = __atomic_load_n(&m->intr_req, __ATOMIC_RELAXED);
  do {
    nw = (bits & CM_RQ_CLOSE) != 0 ? old | CM_RQ_CLOSE
                                   : (old & CM_RQ_CLOSE) | (bits & (CM_RQ_SOFT | CM_RQ_HARD));
  } while (!__atomic_compare_exchange_n(&m->intr_req, &old, nw, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  if (nw != 0) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);   /* the new bits before luaJIT_interrupt's plain stores (F42) */
    luaJIT_interrupt(m->L);
  }
  return CM_ST_OK;
}
```

- It reads `m->L`, which `cm_new` writes once before the handle exists (`machine.c:1190`), and `magic`, as a tripwire.
- It never reads or writes `busy`, `state`, `msg`, `result`, `aborting`, `soft_done`, `co_ref`, `co_L`, `used` or `limit`.
- **The ordering argument (F42).** The requester does: update the bits (SEQ_CST), fence, `intr = 1`. The hook does: (`callhook`) `intr = 0`, fence, load the bits. Suppose the hook's load misses the new bits. Then, by the two fences, the requester's `intr = 1` comes after the hook's `intr = 0`, so `intr` stays 1, and the next trace entry or bytecode runs the hook again. So a request is never lost, only served one hook run later.
- The plain stores of `luaJIT_interrupt` race with the VM in the C11 sense. They are aligned 1-byte and 4-byte stores; patch 01 documents them as async-safe (`lj_dispatch.c:351-362`). The `hookcount = 1` hint may be lost to the interpreter's non-atomic decrement; then the hook runs at the next regular count (F35).

**Status and message of each new path:**

| Path | Status | Message | `msg_tb` | `state` |
|---|---|---|---|---|
| HARD or CLOSE set at `cm_resume` entry (after the event checks) | ABORTED | `Too long without yielding` | none | DEAD |
| `lua_resume` returns with `aborting` set (any status; set by the hook or by `api_call`'s guard), or with `LUAJIT_ERRABORT` | ABORTED | `Too long without yielding` | none | DEAD |
| a soft abort that nothing catches | ERROR | `bios.lua:N: Too long without yielding`, then the traceback | set | DEAD |
| a soft abort whose message cannot be allocated, uncaught | ERROR | `not enough memory`, then the traceback | set | DEAD |
| a request at the stack limit under an exhausted cap, when no frame up to the bios top has room for the hook (F53) | ERROR | `not enough memory`, then the traceback | set | DEAD |
| a request in a frame within 21 slots of the limit while the stack already has the headroom size (a stack overflow was caught within 42 slots of the limit), with no `pcall` below it (§4.9) | ERROR | `stack overflow`, then the traceback | set | DEAD |
| `cm_resume` on a machine after ABORTED | INTERNAL | `machine is dead` | none | DEAD |

### 4.3 `jni_machine.c`

```c
/* NO_LUA. NativeMachine.nInterrupt(h, bits): cm_request. The one native method that Java calls while another thread
** may own the machine: NativeMachine calls it only under its lock while the handle is not 0, so the machine is not
** freed under it. No JNI call; never blocks. h == 0 does nothing (NativeLibrary links the method that way).
*/
JNIEXPORT void JNICALL Java_io_github_mindbound_cclj_natives_NativeMachine_nInterrupt(JNIEnv *env, jclass cls,
                                                                                      jlong h, jint bits)
{
  (void)env; (void)cls;
  if (h != 0) (void)cm_request(machine_of_handle(h), (uint32_t)bits & CM_RQ_ALL);
}
```

- J1–J6 hold trivially: no JNI call, no allocation, no exception.
- The file comment (`jni_machine.c:16-18`) gains: "except `nInterrupt`, which Java calls under its lock from any thread while the handle is not 0."
- It needs no export change (§4.0).

### 4.4 Java

**`NativeMachine`** (package `natives`, JDK-only):

```java
public static final int ABI = 4;
public static final int ST_OK = 0, ST_YIELD = 1, ST_RETURNED = 2, ST_ERROR = 3, ST_INTERNAL = 4, ST_BUSY = 5,
    ST_ABORTED = 6;
/** Request bits (cclj_machine.h CM_RQ_*): the TimeoutState flags, and close() while running. */
public static final int RQ_SOFT = 1, RQ_HARD = 2, RQ_CLOSE = 4;

private int requested;          // guarded by lock: the bits last sent (D41)
private long requestedAt;       // guarded by lock: System.nanoTime() when they last changed

/**
 * The timeout request: bits are RQ_SOFT and RQ_HARD as the TimeoutState shows them now. They replace the previous
 * ones, and 0 clears them. Any thread; never blocks. The one native call made under the lock (L3): the lock keeps
 * the handle from being freed under it. Does nothing once the machine is freed.
 */
public void interrupt(int bits) {
    bits &= RQ_SOFT | RQ_HARD;
    synchronized (lock) {
        if (handle == 0) return;
        note((requested & RQ_CLOSE) | bits);
        nInterrupt(handle, bits);
    }
}

public void close() {
    long toFree = 0;
    synchronized (lock) {
        if (!closed) {
            closed = true;
            if (!running) {
                toFree = handle;
                handle = 0;
            }
        }
        // Every close() during a resume: CC:T repeats it each Monitor tick (S6a.md 2.3 item 9).
        if (running && handle != 0) {
            note(requested | RQ_CLOSE);
            nInterrupt(handle, RQ_CLOSE);
        }
    }
    if (toFree != 0) free(toFree);         // outside the lock, as before
}

/** For printExecutionState: the state and the last request. Never calls native code. */
public String stateText() { synchronized (lock) { … } }   // "running; abort requested (soft, hard) 1503 ms ago"
                                                          // or "idle; no abort requested"

static native void nInterrupt(long h, int bits);          // package-private: NativeLibrary links it
```

- `note(bits)` sets `requested` and, when the bits change, `requestedAt`.
- `resume` needs no code change. `ST_ABORTED` takes the generic branch (`NativeMachine.java:178-189`): it reads the message `Too long without yielding`, and the `finally` closes and frees the machine (`:191-202`).
- Javadoc:
  - the class rule (`:12-14`): "never held across a native call, an upcall or a call into CC:T, with one exception: `nInterrupt`, which makes two atomic operations and two stores, and never blocks (L3)";
  - the `close()` bullet (`:17-18`) and the method doc (`:207-210`): "a running resume is interrupted (CLOSE) and ends `ST_ABORTED` or `closedWhileRunning`";
  - `Outcome.message` (`:48-55`) names `ST_ABORTED`.

**`NativeLibrary.ensureLoaded`**: after the ABI check (`NativeLibrary.java:43-47`), call `NativeMachine.nInterrupt(0, 0)`. The JVM links the method there, at load time, under NativeLibrary's class monitor only (`ensureLoaded` is `static synchronized`), never under `machine.lock` or a `TimeoutState` monitor. A library without it fails there, with a sticky `UnsatisfiedLinkError`, instead of inside a CC:T listener.

**`LuaJITMachine`:**

```java
private final TimeoutState timeout;
private final Runnable listener = this::onTimeout;   // one instance: removeListener compares by identity (F44)

public LuaJITMachine(MachineEnvironment environment, InputStream bios) throws IOException, MachineException {
    env = environment;
    timeout = environment.timeout();
    if (!NativeLibrary.isLoaded()) throw new MachineException("CCLuaJIT natives are not loaded");
    NativeMachine made = null;
    boolean ok = false;
    try {
        … unchanged up to create …
        vm = made = NativeMachine.create(this::call, MEMORY_LIMIT, SECURE.nextLong(), spec.toByteArray(), biosBytes);
        timeout.addListener(listener);   // last: it runs the listener at once (F44); the hook exists (F2)
        ok = true;
    } catch (… unchanged …) {
    } finally {
        if (!ok && made != null) {       // only addListener can fail after create: an allocation failure
            try { timeout.removeListener(listener); } catch (Throwable ignored) { }
            made.close();
        }
    }
}

/** The TimeoutState listener: under the TimeoutState monitor, on any thread. Never throws, never blocks. */
private void onTimeout() {
    try {
        vm.interrupt((timeout.isSoftAborted() ? NativeMachine.RQ_SOFT : 0)
            | (timeout.isHardAborted() ? NativeMachine.RQ_HARD : 0));
    } catch (Throwable ignored) {
        // A throw here would leave refresh(), hardAbort() or reset() and skip the listeners after this one (F44).
    }
}
```

- **Listener rules.** It reads the flags under the `TimeoutState` monitor, where the plain `softAbort` is consistent (`TS:66-68`). It ignores `isPaused()` (D21). It takes only `machine.lock`, briefly, and calls only `nInterrupt`. It never calls into CC:T.
- **Visibility.** A listener call on another thread sees `vm`: the field is written before `addListener` releases the `TimeoutState` monitor, and that thread takes the same monitor first.
- **`handleEvent`** (`LuaJITMachine.java:200-211`), after the `closedWhileRunning` test:

```java
if (outcome.closedWhileRunning()) return MachineResult.TIMEOUT;
if (outcome.status() == NativeMachine.ST_ABORTED) return MachineResult.TIMEOUT;   // closed and freed; no log (F43)
if (outcome.status() == NativeMachine.ST_YIELD) {
    if (timeout.isHardAborted()) {         // D40: CLM:137, a hard abort that came after the last hook run
        close();
        return MachineResult.TIMEOUT;
    }
    filter = outcome.filter();
    return MachineResult.OK;
}
if (outcome.status() == NativeMachine.ST_RETURNED)
    return timeout.isHardAborted() ? MachineResult.TIMEOUT : MachineResult.GENERIC_ERROR;   // D40
```

  The S2 path for a `close()` during the conversion (`:180-184`) does not change.
- **`close()`:**

```java
@Override
public void close() {
    try {
        timeout.removeListener(listener);  // first, holding no lock of ours: when it returns, no listener call is in
    } catch (Throwable ignored) {          // flight and none will come (F44). Holding machine.lock here could
    }                                      // deadlock the Monitor (DESIGN.md:98)
    vm.close();                            // takes machine.lock; interrupts a running resume (CLOSE)
}
```

  Cobalt's order is flag, interrupt, then `removeListener` (`CLM:164-168`). The observable result is the same, because `vm.close()` interrupts by itself.
- **`printExecutionState`** (D41): `out.append("CCLuaJIT machine: ").append(vm.stateText()).append('\n')`. Pure Java under `machine.lock`; safe on the Monitor after `close()`.
- **Class doc** (`:38-48`): aborts are implemented; the listener's threads; `timeout` and `listener` are final, `filter` stays the one mutable field.

### 4.5 Patch 02: `lua_loadx` restores the hook state (D39)

`02-xpcall-handler-in-hook.patch` gains one hunk in `lj_load.c`, `lua_loadx` (`lj_load.c:68-82`):

```c
  global_State *g = G(L);
  uint8_t oldh = hook_save(g);
  ...
  status = lj_vm_cpcall(L, NULL, &ls, cpparser);
  if (status) hook_restore(g, oldh);  /* CC: an error raised by a hook in the reader leaves the hook active; restore
                                         the hook state as lua_cpcall and lua_pcall do (S6a, D39) */
```

- Both patch 02 hunks concern errors raised in a hook, and `build-patched-luajit.sh` applies only `0*.patch`, so a new file would need a number; DESIGN.md reserves 09–12 (`DESIGN.md:69-72`).
- The patch's header and `natives/luajit-patches/README.md` ("Differences from the `docs/` copy") gain one sentence each.
- Probe: F40.
- Upstream LuaJIT has the same gap. Reporting it upstream is optional.
- D49 does not need D39, and D39 is still needed (§4.11, "Dependencies").

### 4.6 Lint (`natives/tests/lint-natives.sh`)

- Remove `lua_sethook` from `FORBIDDEN` (`:193-195`), the name scan.
- In the `nm` check (`:256-265`), keep `lua_sethook` for `jni_machine.o`, which must not reference it, and drop it only for `machine.o`. The `nm` check exists for spellings that the source scan cannot see, such as a macro or token pasting (`:16-17`); a token-pasted prototype needs no Lua header.
- Add the source count: exactly one identifier `lua_sethook` in the scanned sources, in `machine.c` (comments and literals removed with `strip_c`, as the name check does at `:203-209`). `cclj.c` stays exempt (`:200-202`); its M0 self-test calls `lua_sethook` twice, on its own state.
- The header (`:10-17`) gains a line for the once-only check. `natives/tests/README.md:84` says: `lua_sethook` is allowed once, in `machine.c`; `nm` checks four Lua functions in `jni_machine.o` and three in `machine.o`.
- `luaJIT_interrupt` and `luaJIT_abort` need no rule: only `machine.c` and `cclj.c` include `luajit.h`.

### 4.7 Call paths

**A. A soft abort in `while true do end` (CC:T).**
1. **[Worker W]** `handleEvent(null, null)` → `vm.resume` → `nResume` → `cm_resume`: entry checks pass; `soft_done = 0`; `lua_resume`. The loop compiles to a trace.
2. **[Monitor M, 7 s]** `refresh()` sets SOFT and, under the `TimeoutState` monitor, runs the listener: `vm.interrupt(RQ_SOFT)` → `machine.lock` → `nInterrupt` → `cm_request`: bits SOFT, fence, `luaJIT_interrupt`. M releases the locks.
3. **[W]** The trace's guard sees `intr`, exits; `lj_trace_exit` sets the count to 1; the next bytecode runs `callhook` → `intr = 0` → `cm_hook`: fence, load SOFT; `soft_done = 1`; `soft_raise` walks to level 0 (`bios.lua:1`) and raises.
4. **[W]** Nothing catches it: `lua_resume` returns `LUA_ERRRUN`; `aborting` is 0; `render_error` and `append_traceback`; ERROR; DEAD. Java frees the machine and returns `error("bios.lua:1: Too long without yielding\nstack traceback:\n\tbios.lua: in main chunk")`, with the WARN log.

**B. A hard abort in a `pcall` loop (CC:T, P4).**
1. **[M, 8.5 s]** `refresh()` sets HARD → listener → `cm_request(SOFT|HARD)`. Then `hardAbort()` → listener again (same bits). Then `abortWithTimeout()` → `close()` (step 4).
2. **[W]** The hook sees HARD: `aborting = 1`, `luaJIT_interrupt`. It runs in the bios coroutine (`L == m->co_L`), and the `pcall` body is yieldable, so it yields; the yield passes the `pcall` frame (`lj_err.c:177-181`); `lua_resume` returns `LUA_YIELD`.
3. **[W]** `aborting` → ABORTED, DEAD. `resume`'s `finally` takes the lock: `running = false`; status ≠ YIELD, so `handle = 0`; it frees outside the lock. `handleEvent` returns `TIMEOUT`.
4. **[M]** `close()` → `removeListener` → `vm.close()`. If W's `finally` ran first: `closed` is set, `handle` is 0, nothing more. If not: `closed = true`; `running` and `handle != 0`, so `nInterrupt(CLOSE)` under the lock; W then reports `closedWhileRunning` → `TIMEOUT`. If W's `shutdown()` ran first, `immediateFail` finds `ComputerExecutor.machine` null and makes no `close()` call (F63).
5. **[W, CC:T]** `TIMEOUT` → `displayFailure("Error running computer", "Too long without yielding")` → `shutdown()` → `close()` again (`CE:552-556`, `:422-449`): returns at once.

**C. `close()` from another thread while the worker is in `nResume`.**
1. **[Closer C]** `LuaJITMachine.close()` → `removeListener` (the `TimeoutState` monitor only) → `vm.close()` → `machine.lock` → `closed = true`; `running`, so `nInterrupt(handle, RQ_CLOSE)` → CLOSE (sticky), `luaJIT_interrupt`. C releases the lock and returns.
2. **[W]** Lua: the hook sees CLOSE → hard-abort path → ABORTED. If W is in a host call (phase 2), the hook runs at the first bytecode after the call returns. In a `load` reader that is a host function, the next host call refuses (I18), and the abort follows.
3. **[W]** `resume`'s `finally`: `closedDuring = true`; frees. `handleEvent` returns `TIMEOUT` (D6).

**D. An abort that arrives between resumes.**
- HARD while idle (the Monitor's tick raced `afterWork`, or `stop()`): `cm_request(SOFT|HARD)` keeps the bits and arms the interrupt.
  - CC:T's `reset()` then runs the listener with no flag: `cm_request(0)` clears both. The next unit runs normally, as on Cobalt (F48).
  - If no `reset()` comes before the next `cm_resume`, the entry check gives ABORTED with no Lua call. CC:T calls `reset()` after every unit (`CT:792-793`), so there only a direct caller or a test reaches it (scenario 63, Tier 0 13f).
- SOFT while idle and not reset: the next resume raises it at its first bytecode, as Cobalt does (F41).
- An event filtered by Java makes no native call. Its `reset()` clears a pending HARD, as on Cobalt.

**E. A request while a compiled loop runs at the Lua stack limit (D47).**
1. **[W]** The running frame sits within 21 slots of the stack limit, and the stack has its full size (LJ_STACK_MAX). A compiled loop runs.
2. **[M]** `cm_request(SOFT|HARD)`: bits, fence, `luaJIT_interrupt`.
3. **[W]** The trace exits; `lj_dispatch_ins` → `callhook`: `intr = 0`. The room test fails, so `intr = 1`, `hookcount = 1`, and `lj_state_hookgrowstack` resizes the stack to LJ_STACK_MAX + LJ_STACK_ERREX. Then `hookcount = hookcstart`, `intr = 0`, and `cm_hook` runs: HARD → `aborting = 1`, re-arm, yield (in the bios coroutine; the abort error elsewhere) → ABORTED.
4. **[W]** With SOFT alone, the hook raises the soft abort; the unwinder's `lj_state_relimitstack` shrinks the stack at the catching `pcall`. After a hook that returns normally (nothing to do), `lj_state_hookrelimitstack` shrinks it to LJ_STACK_MAX.
5. **[W]** If the growth raises (the cap refuses it, or the stack already uses the headroom), the request stays armed. The error unwinds to the frame that catches it, and the hook runs at that frame's next bytecode. If nothing catches it, `cm_resume` returns ERROR (§4.2's table).

**F. A hard abort while `load` parses a string (D48).**
1. **[W]** `load(s)` → `lua_loadx` → `cpparser` under `lj_vm_cpcall`. `lex_scan` polls before every token (`lj_intr_poll`).
2. **[M]** `cm_request(SOFT|HARD)` → `luaJIT_interrupt`.
3. **[W]** The next poll → `lj_dispatch_intrpoll` → `callhook` → `cm_hook`: HARD → `aborting = 1`, re-arm. Nothing is yieldable inside the parser, so the hook throws the abort error (D49). `intrpoll` restores the hook state and re-throws the status as it is; `lua_loadx` returns `LUAJIT_ERRABORT` and restores the hook state again (D39); `load` re-raises it, from either form (D49). The outermost `pcall` around `load` in the same C frame may catch it.
4. **[W]** The next bytecode runs the re-armed hook: yield or throw → ABORTED.
5. With SOFT alone, the soft abort leaves `load(s)` as a Lua error: `pcall(load, s)` returns `false, "bios.lua:3: Too long without yielding"`, as on Cobalt (F58).

**G. A hard abort on a stack that cannot yield (D49).**
1. **[W]** The program holds 8,000 nested `pcall` frames inside a `gsub` callback, and a compiled loop runs at the bottom (Tier 0 13q runs the same shapes behind `table.sort` comparators; the `gsub` form: F65 and F66).
2. **[M]** `cm_request(SOFT|HARD)` → `luaJIT_interrupt`.
3. **[W]** The hook sees HARD: `aborting = 1`, re-arm. The callback cannot yield, so the hook pushes the interned text and calls `luaJIT_abort`. The unwinder finds the innermost `pcall` frame, and `err_abortframe` moves the catch to the outermost `pcall` frame inside the callback's C frame. That `pcall` returns `false` and the value.
4. **[W]** The callback's next bytecode runs the re-armed hook, which throws again. No `pcall` is left in that C frame, so `gsub`'s `lua_call` passes the error on, as any error. The next C frame's outermost `pcall` catches it, or `lua_resume` returns `LUAJIT_ERRABORT`.
5. **[W]** So each C frame costs at most two throws. At a coroutine boundary, `coroutine.resume` returns `false` and the value, and the hook throws again in the resumer; `coroutine.wrap` re-raises the abort error. Once the error reaches a yieldable point of the bios coroutine, the hook yields there. `resume_body` maps the result to ABORTED.

**H. A hard abort while a C function resumes Lua-created coroutines (F55, I20).**
1. **[W]** The bios runs `pcall(string.format, fmt, unpack(args))` in a loop. Each argument's `__tostring` is a `coroutine.wrap` function whose body runs `string.format` the same way, three levels deep, and the innermost one loops (Tier 0 13q `fmt_chain`).
2. **[M]** `cm_request(SOFT|HARD)` → `luaJIT_interrupt`.
3. **[W]** The hook runs in the innermost wrap's coroutine. `L != m->co_L`, so it throws the abort error, although that stack could yield. No `pcall` lies in that coroutine: it dies with status 7, and `wrap` re-raises the error in `string.format`'s `lua_call`, which passes it on.
4. **[W]** The error leaves each level the same way. In the bios coroutine, the outermost `pcall` of its C frame catches it; the next bytecode runs the re-armed hook, which yields (`L == m->co_L`). `resume_body` maps the YIELD to ABORTED: 2 hook runs in all.
5. Without the bios-only yield, each wrap hook-yielded, and each `__tostring` call resumed it for one more bytecode (F55), with no end (F69).

**I. A hard abort while `string.format` calls a C `__tostring` (D50, F70).**
1. **[W]** The bios runs `string.format` with 7,990 `%s` arguments whose `__tostring` is `table.maxn` over a large table (Tier 0 13r `fmt_maxn`). Each call runs no bytecode.
2. **[M]** `cm_request(SOFT|HARD)` → `luaJIT_interrupt`.
3. **[W]** `table.maxn` returns. `lj_strfmt_putarg` polls before the next conversion → `lj_dispatch_intrpoll` → `callhook` → `cm_hook`: HARD → `aborting = 1`, re-arm. The poll runs in `lj_vm_cpcall`, so nothing is yieldable, and the hook throws the abort error (D49). `intrpoll` re-throws it, and `format` unwinds; its output in `G->tmpbuf` is dropped.
4. **[W]** No `pcall` lies around this `format` call, so `lua_resume` returns `LUAJIT_ERRABORT`, and `resume_body` maps it to ABORTED: 1 hook run, at most one `table.maxn` call after the request. With a `pcall` around `format`, its outermost `pcall` catches the throw, and the next bytecode runs the re-armed hook, which yields in the bios coroutine.
5. With SOFT alone, the hook raises the soft abort inside `format`, with the line of the `format` call (§2.2).
6. Without the format poll, `format` made all 7,990 calls first (F70).

### 4.8 Invariants, lock order and Lua C API rules

| Rule | How S6a keeps it |
|---|---|
| I1 | Extended: no raising Lua call outside a `PROTECTED` body, `api_call` phases 1 and 3, **or `HOOK`**. The hook runs inside `lua_resume`, under the resume frame. `luaJIT_abort` is such a call (D49). |
| I2 | No Lua call in phase 2. `cm_request` may run in phase 2 (a host call that closes the machine or calls `refresh()`); `luaJIT_interrupt` is two stores, not a Lua call. |
| I4 | No static state: `aborting`, `soft_done`, `abort_ref`, `co_L` and `intr_req` are per machine. |
| I5 | The hook runs no Lua code: no `__gc`, and a hook run never starts another. |
| I6 | One free per handle, outside the lock. The lock is never held across `nResume`, `nFree`, an upcall or a CC:T call. `nInterrupt` is the one native call under it. |
| I10, I11 | The entry check is a refusal before any Lua call. The new `resume_body` branch sets `result` and `msg`. |
| **I13 (new)** | The library calls `lua_sethook` once per machine, in `load_body` step 8, on the creating thread. Nothing changes the hook afterwards. |
| **I14 (new)** | `cm_request` is the only C entry point that may overlap another call on the same machine. It touches `intr_req` with atomics and calls `luaJIT_interrupt`; it reads `m->L` and `magic`; it takes no flag, allocates nothing, never blocks. The bits are updated, then a SEQ_CST fence, then `luaJIT_interrupt`. The hook fences before it reads them (F42). |
| **I15 (new)** | Java calls `nInterrupt` only while holding `machine.lock` with `handle != 0`, so it never overlaps `cm_free`. The one exception is the link call `nInterrupt(0, 0)` in `NativeLibrary.ensureLoaded`, which does nothing (§4.3). |
| **I16 (new)** | Once the hook or `api_call`'s guard sets `aborting`, the glue runs no further `lua_resume(co)` on that machine: every result is ABORTED, and the state is DEAD. The hook yields only in `co` (I20). |
| **I17 (new)** | The listener is registered after the native machine exists and removed before `close()` takes `machine.lock`. It runs under the `TimeoutState` monitor, takes only `machine.lock`, never throws, never blocks, never calls CC:T. |
| **I18 (new)** | No host call starts once `aborting` is set or HARD or CLOSE is visible in `intr_req`: `api_call` checks both in phase 1, before the upcall, then sets `aborting`, re-arms and throws the abort error (§4.2, D49). |
| **I19 (new)** | Where the hook does not yield (in every coroutine but `co`, and where the stack cannot yield, I20), and in `api_call`'s guard, the hard abort is the abort error: `luaJIT_abort` with the value that `load_body` step 7b interned. Only the outermost `pcall` or `xpcall` frame of each C frame catches it, no message handler runs, and the push allocates nothing. `aborting` and the re-arm come first, so Lua code never runs after a catch (D49). |
| **I20 (new)** | `cm_hook` yields only when `L == m->co_L`, the bios coroutine, which `resume_body` writes before each `lua_resume` while L's index 1 anchors it. In every other coroutine the hard abort is the abort error (I19). So no coroutine but `co` is ever hook-yielded, and no C function can resume a hook-yielded coroutine after the abort (F55, F69). |
| **I21 (new)** | A `cm_hook` path that returns normally does not re-arm (no `luaJIT_interrupt`), makes no Lua API call that allocates, formats or runs the GC (no `lua_push*`, `lua_newtable`, `lua_concat`, `luaL_*` or `lua_gc`), and does not touch `G->tmpbuf`. Patch 07 polls inside `string.format` and `table.concat`, which keep their output in `G->tmpbuf` across the poll, `format` also in the pass that LuaJIT's retry does not protect (D50, F70, F75). The raising paths (`soft_raise`, the abort error) may push, because the function then unwinds and drops its buffer. M2's pause path (D21), whose deferral returns normally without re-arming (DESIGN.md:131), must keep this rule. Only `cm_test_i21break` breaks it, under `CCLJ_TEST` (§4.1). |
| **I22 (new)** | A patch 07 poll site holds nothing across `lj_intr_poll` that the hook may move: it takes stack pointers after the poll or restores them from offsets (`lj_meta_cat` also sets `L->top` first); `string.char` takes `G->tmpbuf` only after its conversions; `unpack` checks its stack room again after a poll that served a request. Only `string.format` and `table.concat` keep `G->tmpbuf` across a poll, and I21 protects it (D50, F75). |
| **I23 (new)** | `lj_dispatch_intrpoll` sets `g->intrskip = 0` after every normal return of the hook, and nothing sets it to another value: the next poll runs the hook whenever `g->intr` is set (D50, F72). A skip that M2 adds for its own deferral must not apply to a poll that precedes a callee call. |

**Lock order** (no thread holds a later lock while it waits for an earlier one):
`computerLock`, `threadLock` or `ComputerExecutor.isOnLock` (CC:T), or none → `TimeoutState` monitor → `machine.lock`.
- The listener runs under the `TimeoutState` monitor, with one of CC:T's locks or none, and takes `machine.lock`. The constructor's first listener run comes under `isOnLock` (`turnOn` → `createLuaMachine`, `CE:386-415`).
- `LuaJITMachine.close()` calls `removeListener` holding none of ours, then takes `machine.lock` alone. CC:T calls it under `isOnLock` from `shutdown()` (`CE:422-449`), and with no lock from `immediateFail` (`abortWithTimeout`, `abortWithError`) and from D40 (F44).
- No path takes `isOnLock` while it holds the `TimeoutState` monitor or `machine.lock` (`tick` uses `tryLock`, `CE:297`).
- No holder of `machine.lock` waits for anything: `resume` (field writes), `close` (field writes, `nInterrupt`), `checkOpen`, `stateName`, `stateText`, `interrupt` (`nInterrupt`). Upcalls and `nResume` run without it.
- No task runs with `-ea`, so CC:T's lock-cycle check (`cct-src/.../util/ThreadUtils.java:26-32`) is off; it would cover only CC:T's own locks, not the `TimeoutState` monitor or `machine.lock`. The stress test of §6.5 checks the order by running.

**Lua C API rules (M1.md §3.8) that change:**
- `lua_sethook`: once in the machine bridge, in `load_body` step 8 (the lint, §4.6; `cclj.c`'s self-test is exempt). The machine bridge is `machine.c` and `jni_machine.c`.
- `luaJIT_interrupt`: `cm_request` (any thread), `cm_hook` and `api_call` phase 1 (the I18 guard) only.
- `lua_isyieldable`, `lua_getstack`, `lua_getinfo(L, "Sl")`: cannot raise or allocate; allowed in `HOOK`.
- `lua_yield`: only in `cm_hook`, only when `L == m->co_L` and `lua_isyieldable` returned true (I20).
- `lua_pushliteral`, `lua_pushfstring`, `lua_error`: in `HOOK` too, for the soft abort (`soft_raise`), and only on that raising path (I21).
- `lua_gc`, and `lua_pushfstring` with `lua_pop` on a normal return: only in `cm_hook` under `CCLJ_TEST`, in `cm_test_i21break`'s modes (§4.1).
- `lua_rawgeti(L, LUA_REGISTRYINDEX, m->abort_ref)`: in `HOOK` and in `api_call` phase 1 (`push_abort_text`). It allocates nothing and runs no GC step.
- `luaJIT_abort` (new, patch 01, D49): only in `cm_hook`'s throw branch (any coroutine but `co`, or a stack that cannot yield; I20) and in `api_call`'s guard, after `aborting = 1` and `luaJIT_interrupt`, with `push_abort_text`'s value on top.

### 4.9 Patch 01: the count hook at the stack limit (D47)

`01-interrupt.patch` replaces its `callhook` hunk (`lj_dispatch.c`) and gains the file sections `lj_state.c` and `lj_state.h` (§4.0). Everything new stands under `LUAJIT_ENABLE_INTERRUPT`. The prototype's files: E-S4.9. The regenerated patch 01, with the D47 and D49 hunks: §4.11.

**`callhook`** (`lj_dispatch.c:388-418`), the count event only. A new local, `int extra = 0;`, marks a hook that runs in the headroom.

```c
#ifdef LUAJIT_ENABLE_INTERRUPT
    if (event == LUA_HOOKCOUNT &&
        (mref(L->maxstack, char) - (char *)L->top) <=
        (ptrdiff_t)(1+LUA_MINSTACK)*(ptrdiff_t)sizeof(TValue)) {
      g->intr = 1;                /* CC: the request stays armed while the stack grows; if the growth raises, */
      g->hookcount = 1;           /* the hook runs at the next instruction, in the frame that catches the error */
      extra = lj_state_hookgrowstack(L, 1+LUA_MINSTACK);
      g->hookcount = g->hookcstart;
      g->intr = 0;
    } else
#endif
    lj_state_checkstack(L, 1+LUA_MINSTACK);
    ...                           /* the hook runs, as before */
#ifdef LUAJIT_ENABLE_INTERRUPT
    if (extra)                    /* CC: the hook returned: take the headroom back */
      lj_state_hookrelimitstack(L);
#endif
```

**`lj_state.c`** (declared in `lj_state.h`):

```c
int LJ_FASTCALL lj_state_hookgrowstack(lua_State *L, MSize need)
{
  if (L->stacksize + need >= LJ_STACK_MAX && L->stacksize <= LJ_STACK_MAXEX) {
    resizestack(L, LJ_STACK_MAX + LJ_STACK_ERREX);   /* may raise: out of memory */
    lj_state_checkstack(L, need);                    /* raises only if top is beyond the limit */
    return 1;
  }
  lj_state_growstack(L, need);                       /* below the limit: as before */
  return 0;
}

void LJ_FASTCALL lj_state_hookrelimitstack(lua_State *L)
{
  if (L->stacksize > LJ_STACK_MAXEX && L->top - tvref(L->stack) <= LJ_STACK_MAX)
    resizestack(L, LJ_STACK_MAX);                    /* the size before the hook: every live frame fits */
}
```

- **When it runs.** Only for a count event, and only when the room test fails; the test is `lj_state_checkstack`'s own expression. Line, call and return hooks keep upstream's behaviour. With room, the hook costs one more `if (extra)` (F53).
- **The headroom.** LJ_STACK_MAX + LJ_STACK_ERREX is the size that `lj_state_growstack` already gives an error handler, so all of LuaJIT handles a stack of that size. `lj_state_shrinkstack` returns early, `lj_state_growstack` takes its second-level branch, and `lj_state_relimitstack` brings the stack back to the limit. The headroom is given only at the limit (`stacksize + need >= LJ_STACK_MAX`) and only once (`stacksize <= LJ_STACK_MAXEX`). After the resize, the room is at least 41 slots for any `top <= maxstack`.
- **The interrupt flag.** `intr` is still cleared where patch 01 clears it now: before the hook's fence and its load of `intr_req`. So F42's pairing is unchanged. The slow path sets `intr` and `hookcount` before the growth and clears them after it; a request that arrives during the growth is read by the hook. If the growth raises with no request pending, the hook runs once more at the catching frame and returns (a spurious call).
- **Termination.** The hook runs before the catching frame's next instruction, so each re-raise unwinds at least one more frame. Every catch in LuaJIT's library returns to a Lua frame, and `machine.c`'s host functions call no Lua. So the chain ends at a frame with room, or at the bios top with ERROR `not enough memory` (the cap) or ERROR `stack overflow` (§4.2's table, F53). The second case happens when the stack already had the headroom size: a stack overflow was caught within 42 slots of the limit, so `lj_state_relimitstack` kept the headroom. `lj_state_hookgrowstack` then calls `lj_state_growstack`, which throws `LUA_ERRERR` (`lj_state.c:143-147`). The hook never runs, and `aborting` stays 0. The repository's LuaJIT ends the same way (E-S4.9).
- **The shrink after a normal return is needed.** Without it, a leaf with 20 pad values above the normal maximum still runs after hooks in the window (F53), and every hook in the window would create F54's precondition. `cm_alloc` never refuses a shrink.
- **Callers, the JIT and the GC.** `lj_dispatch_ins` and `lj_dispatch_intrpoll` already accept a stack reallocation inside `callhook`, because upstream's check can grow the stack there; patch 07 documents that a poll's caller holds no stack pointer across it. `callhook` never runs on a trace (`lj_dispatch_intrpoll` checks `jit_base`), and `resizestack` relocates `jit_base`. `lj_mem_realloc` runs no GC step, and a GC step inside the hook does not shrink a stack above LJ_STACK_MAXEX.
- **Yields.** A hook yield in the window never comes back to `callhook`, so no shrink runs; the machine never resumes after ABORTED. A host that resumed would keep the headroom until the next error unwinds (not probed; CCLuaJIT never does this).
- **The patch file.** The new hunk headers use line numbers of `vendor/luajit` HEAD (047efd3b). Patches 02–08 apply unchanged: the hunk keeps the two context lines of patch 07's `callhook` hunk (`if (event == LUA_HOOKCOUNT)` and `g->intr = 0;`). The prototype's builds: E-S4.9.
- **README.** `natives/luajit-patches/README.md` gains one paragraph: patch 01 also gives the count hook the error-handler headroom at the stack limit, so a request is never lost to the hook's stack check (S6a, D47).
- **Not covered.** TSan did not run on the new code; the hunk adds no access from another thread. F54 stays (D45).

### 4.10 Patch 07: the parser poll (D48)

`07-interruptible-patterns.patch` gains the hunks of the table below (§4.0). The prototype's files: E-S4.10. The regenerated patch 07, with D49's `load` lines and D50's hunks: §4.12.

| Where | Change |
|---|---|
| `lj_lex.c`, `lex_scan` | `lj_intr_poll(ls->L);` at the top: once per token. |
| `lj_lex.c`, `lex_more` | `lj_intr_poll(ls->L);` before each reader call. A C function as the reader (`math.random`) feeds one endless token and runs no bytecode. |
| `lj_parse.c`, `gola_fixup` | `lj_intr_poll(ls->L);` once per entry of its O(n²) loop, which reads no token. |
| `lj_dispatch.c`, `lj_dispatch_intrpoll` | No poll is skipped after a normal return of the hook: D50's `g->intrskip = 0;` replaces `g->intrskip = LJ_INTR_CSKIP;` (§4.12, I23). D48 alone needs only that a normal return with `g->intr` clear sets no skip (`g->intrskip = g->intr ? LJ_INTR_CSKIP : 0;`, F58). Step 1 takes patch 07's header and `intrpoll`'s doc comment from §4.12, and adds one rewording to the header's `lib_base.c` item and to the `lib_base.c` load comment: the rethrow also covers a Lua stack overflow in the parser. |
| `lib_base.c`, `load` of a string | `if (status == LUA_ERRRUN) lj_err_throw(L, LUA_ERRRUN);` after `luaL_loadbufferx`, under `LUAJIT_ENABLE_INTERRUPT`: a run-time error raised during the parse (the hook's, or a Lua stack overflow in the parser) propagates, as on Cobalt for the hook's. D49 extends the line to `LUAJIT_ERRABORT` and adds one for the reader form (§4.11). |

`lj_lex.c` and `lj_parse.c` also include `lj_dispatch.h`.

- **Why each part.** F58 measures each one. Without the `gola_fixup` poll, one stretch stays unpolled. With the old skip rule, a HARD after a used-up SOFT waits: `cm_hook` returns normally without re-arming on a second SOFT, and one parser poll can cost milliseconds. Without the rethrow, the soft abort becomes `load`'s second result, and the program sees a failed load.
- **Where it lives.** In patch 07, which already has `lj_intr_poll`, `lj_dispatch_intrpoll`, the gate `-DLUAJIT_ENABLE_INTERRUPT` and the skip rule. A new file `11-….patch` would be skipped without a message by `build-patched-luajit.sh:56` and by `machine-test.sh:73`'s assert-build stamp, which both use `0*.patch` (S2.md:676 notes the glob). D39 chose a hunk in patch 02 for the same reason.
- **Yield.** `lj_dispatch_intrpoll` runs the hook inside `lj_vm_cpcall`, so `lua_isyieldable` is 0 there. On HARD or CLOSE, `cm_hook` re-arms and throws the abort error (D49). Before D49's `load` lines, `load(function)` returned `nil` and the next bytecode aborted. With them, `load` re-raises the abort. The hook counts of the probes: E-S4.10.
- **Unwinding.** The parser already unwinds from all three sites: a reader error or `lj_err_mem` in `lex_more`, a syntax error or out of memory in `lex_scan`, `lj_lex_error` in `gola_fixup`. `lj_lex_setup` sets up `vstack`, `bcstack` and the buffer before it reads the first character, and `lj_lex_cleanup` frees them after any error. `intrpoll` restores the hook state and `L->top`; D39 restores the hook state in `lua_loadx` again.
- **GC.** The parser already runs a GC step at every name and string token (`lj_parse_keepstr` → `lj_gc_check`, `lj_parse.c:252`). `lex_scan` polls just before such a step, `lex_more` before a reader call (where a Lua reader runs any code), and `gola_fixup` before `fs_finish` allocates the prototype; the label names are anchored in `kt`, and `vstack` is outside the Lua heap.
- **The rethrow.** A string load returns `LUA_ERRRUN` for the hook's error and for a Lua stack overflow inside the parser. The parser pushes one slot per nested function (`lj_parse.c:1636`) and one for the chunk name (`:2725`), and `lj_err_stkov` raises `LUA_ERRRUN`. Near the stack limit, `load(s)` then raises `stack overflow`, where the build without D48 returns `nil` and the message: `pcall(load, s)` gives `false|stack overflow` in place of `true|nil|stack overflow` (Tier 0 13n, `winnest`). If the stack already has the headroom size, the overflow is `LUA_ERRERR`, and `load` still returns `nil`. Cobalt's parser uses no Lua stack, so this shape is not comparable (§5). A syntax error gives `LUA_ERRSYNTAX` (patch 08's C-stack check in the parser also uses `lj_lex_error`), and a memory error gives `LUA_ERRMEM`; both still return `nil` and the message. `lj_err_throw` runs no `xpcall` handler, the same rule as for every other hook error (patch 02). `load` with a function reader still returns `nil` and the message for a run-time error, as Cobalt's `ProtectedCall` does. The abort error (D49) propagates from both forms (§4.11).
- **Hosts that load from C.** `machine.c` loads the bios in step 6 and installs the hook in step 8, so the bios parse never runs the hook. `cclj.c` also loads before its own `lua_sethook`.
- **README.** `natives/luajit-patches/README.md` gains one paragraph under "Differences from the `docs/` copy": patch 07 also polls in the parser (`lex_scan`, `lex_more`, `gola_fixup`); `load` of a string re-raises a run-time error from the parse; DESIGN.md had reserved number 11 for this poll (S6a, D48). D50's README text names the end of the skip (§4.12).
- **M2.** M2's pause defers without re-arming (DESIGN.md:131). A skip that M2 adds must not apply to a poll that precedes a callee call (I23).

**Together.** The hunks touch different code: D47 changes `callhook`; D48 adds callers of `lj_intr_poll`; D50 changes `lj_dispatch_intrpoll`'s skip rule (§4.12). A parser poll at the stack limit then gets D47's headroom, because `lj_dispatch_intrpoll` calls `callhook`.
- **D48 needs D47.** Without D47, a request that reaches a parser poll near the stack limit fails `callhook`'s room test, also a request with nothing to do (a second SOFT). D48's rethrow then makes `load(s)` of a valid chunk raise `stack overflow` (§7 D47 (a)).
- **Built together.** The builds and runs of 01 (D47), the D39 lines and 07 (D48) together, and with the D49 hunk: E-S4.10, F66.
- **Not yet run.** Tier 0 (`machine-test.sh`, items 1–14) on every OS, under ASan and UBSan, and the harnesses on AlmaLinux 8 stay UNVERIFIED until step 1. TSan does not check the hunks: item 15 links the uninstrumented `libluajit.a` (F64).

### 4.11 Patches 01 and 07: the abort error (D49)

`01-interrupt.patch` gains the file sections `lj_err.c`, a second block in `luajit_rolling.h`, `lib_base.c` and `Makefile.dep` (§4.0). `07-interruptible-patterns.patch` changes its `load` hunk. Every new line in `lj_err.c` and `lib_base.c` stands under `LUAJIT_ENABLE_INTERRUPT`; the `luajit.h` define and declaration and the two `Makefile.dep` lines are unconditional, as `luaJIT_interrupt`'s declaration is. The prototype's regenerated patch 01 is a drop-in replacement that also carries D47. Its regenerated 07 also carries D48, and the sweep's 07 (§4.12) supersedes it (E-S4.11, with the prototype's diffs). The prototype's `machine.c` change has a `CM_UNPINNED` switch for a probe comparison, which the real change drops. The LuaJIT line numbers in this section refer to the prototype's working tree (E-S4.11: vendor 047efd3b, the patches of D39, D47 and D48, and the D49 hunk), not to the build tree at 9b5cb5f.

**The API** (`luajit_rolling.h`, which the build turns into `luajit.h`), above the `luaJIT_interrupt` declaration:

```c
/* Abort error. Raises the value at the top of the stack like lua_error(), but with the status LUAJIT_ERRABORT and
** without calling a message handler. Only available with -DLUAJIT_ENABLE_INTERRUPT builds. Never returns.
** Of the pcall and xpcall frames between the error and the next C frame, only the outermost one catches it, and
** returns false and the value. Every C frame catches it as before: lua_pcall, lua_cpcall and lua_resume return
** LUAJIT_ERRABORT, coroutine.resume returns false and the value (the coroutine is dead), and coroutine.wrap
** raises it again with the same status. */
#define LUAJIT_ERRABORT		7
LUA_API int luaJIT_abort(lua_State *L);
```

Patch 08's `luajit_rolling.h` hunk uses the three lines after the `luaJIT_interrupt` declaration as context. A block there makes 08 fail to apply, so the block sits above that declaration.

**`lj_err.c`.**
- `luaJIT_abort` calls `lj_err_throw(L, LUAJIT_ERRABORT)`. No message handler runs: handlers run only in `lj_err_run` (`lj_err.c:937`). Lua code cannot raise the status; only a C caller of `luaJIT_abort` can.
- In `err_unwind`'s cleanup, at the `pcall` frame that would catch, a status-7 throw moves the catch outward:

```c
#ifdef LUAJIT_ENABLE_INTERRUPT
	if (errcode == LUAJIT_ERRABORT)
	  frame = err_abortframe(L, frame, cf);
#endif
```

- `err_abortframe` walks from the innermost `pcall` frame of the C frame `cf` toward the bottom of the stack, and returns the last `pcall` or `xpcall` frame it passed. It stops at the first frame that does not belong to `cf`, with the tests that `err_unwind` uses:

```c
static TValue *err_abortframe(lua_State *L, TValue *frame, void *cf)
{
  TValue *pf = frame, *bot = tvref(L->stack)+LJ_FR2;
  int32_t nres = cframe_nres(cframe_raw(cf));
  TValue *ctop = nres < 0 ? restorestack(L, -nres) : NULL;   /* the base of a C frame without a Lua frame */
  frame = frame_prevd(frame);
  while (frame > bot && !(ctop && frame < ctop)) {
    switch (frame_typep(frame)) {
    case FRAME_LUA: case FRAME_LUAP: frame = frame_prevl(frame); break;
    case FRAME_VARG: frame = frame_prevd(frame); break;
    case FRAME_CONT:
      if (frame_iscont_fficb(frame)) return pf;               /* an FFI callback */
      frame = frame_prevd(frame); break;
    case FRAME_PCALL: case FRAME_PCALLH: pf = frame; frame = frame_prevd(frame); break;
    default: return pf;           /* FRAME_C (lua_call), FRAME_CP (lua_pcall, a coroutine's base) */
    }
  }
  return pf;
}
```

**`lib_base.c`** (`lj_ffh_coroutine_wrap_err`): `if (co->status == LUAJIT_ERRABORT) lj_err_throw(L, LUAJIT_ERRABORT);` before the string test, so `wrap` re-raises the abort error as it is. Without it, `lj_err_callermsg` turns the abort into `LUA_ERRRUN` with a position: the innermost `pcall` catches it, and an `xpcall` handler runs Lua code during the abort.

**`Makefile.dep`.** `lj_err.o` and `lib_base.o` now include the generated `luajit.h`. The two lines make a parallel `make` build it first.

**Patch 07, `load`.** The string form re-raises `LUA_ERRRUN` or `LUAJIT_ERRABORT`: `if (status == LUA_ERRRUN || status == LUAJIT_ERRABORT) lj_err_throw(L, status);`. The reader form re-raises `LUAJIT_ERRABORT`: `if (status == LUAJIT_ERRABORT) lj_err_throw(L, status);` after `lua_loadx`. Without these lines, `load` returned `nil` and the value, and the next bytecode threw again.

**How each caller reports it** (the prototype's unit check: F66):

| Caller | Result |
|---|---|
| Lua `pcall`, `xpcall` | Only the outermost frame of the C frame catches it: `false` and the value. No `xpcall` handler runs. |
| `lua_pcall` | `LUAJIT_ERRABORT` if no Lua `pcall` frame lies between the error and the `lua_pcall`. Otherwise the outermost of those frames catches it, and `lua_pcall` returns as usual when the function ends. |
| `lua_cpcall` | `LUAJIT_ERRABORT`. |
| `lua_resume` | `LUAJIT_ERRABORT`; `lua_status` is 7; the value is at the top of the coroutine. |
| `coroutine.resume` | `false` and the value. `coroutine.status` is `dead`; a second resume gives `false, "cannot resume dead coroutine"`. |
| `coroutine.wrap` | Re-raises `LUAJIT_ERRABORT` with the same value. |
| `lua_loadx` | `LUAJIT_ERRABORT`; D39 restores the hook state (`lj_load.c:81`). |
| `load`, both forms | Re-raises `LUAJIT_ERRABORT`. |
| `lj_dispatch_intrpoll` (patch 07) | Re-throws the status as it is (`lj_dispatch.c:511`). |
| a JIT trace exit | `lj_err_trace` re-throws any status but `LUA_ERRRUN` as it is (`lj_err.c:982-987`). |

**Why the outermost `pcall` of each C frame.**
- **Linear when each C frame holds a `pcall` frame.** Each throw's search phase stops at the innermost catcher. When the innermost C frames hold no `pcall` frame, the search passes them, and each personality call walks the Lua frames again, from the throw point to its C frame (quadratic in those C frames, as for any error, F66). LuaJIT has this cost for every error, and D49 does not change it. The cleanup walks the rest of the catching C frame once, and that C frame is then gone. So, when each C frame holds a `pcall` frame, each Lua frame is walked at most twice, and each C frame adds at most two throws (F66).
- **The same native frame catches in both phases.** The search phase (`err_unwind(L, cf, 0)`; SEH at `lj_err.c:329`, DWARF at `:498`) is unchanged and stops at the innermost `pcall` frame. `err_abortframe` only moves outward inside the same C frame. All Lua frames of one C frame run on one interpreter frame, so `RtlUnwindEx` and `_URC_INSTALL_CONTEXT` land where the search phase chose. Only `L->base` differs, and the cleanup sets it to the chosen frame. The internal unwinder (`lj_err.c:840`) and the ARM EHABI handler (`:741`) go through the same `err_unwind` case.
- **Every C caller keeps its contract.** A `lua_call` caller (`sort`, `gsub`, `tostring`, a `load` reader, the metamethod paths of the C API) is unwound as by any error. `lua_pcall`, `lua_cpcall`, `lua_resume`, `lua_loadx` and `lj_dispatch_intrpoll` get a nonzero status and treat it as any error. LuaJIT's other protected calls (`gc_call_finalizer`, the trace recorder, `lj_state_cpgrowstack`, `cpfinalize`) run no hook, and `newproxy` is removed.
- **The skipped frames are unwound.** `unwindstack(L, L->base)` closes every open upvalue at or above the catching frame and moves the error value, then calls `lj_state_relimitstack`, as for any catch. `hook_leave` runs at a `FRAME_PCALL` catch, as before. `lj_err_throw` sets `L->status = LUA_OK` first, also inside an `xpcall` handler; the resume boundary stores 7 into the dead coroutine.
- **D47.** `lj_state_relimitstack` takes the headroom back at the catch, as for any error. The hook enters no frame, and no bytecode runs between a catch and the next throw, so the hunk adds no way to reach F54.
- **What it leaves visible.** The outermost `pcall` of each C frame returns `false` and the value, and the hook throws again before the next bytecode runs. Lua code never runs after the catch. Only a C caller of that `pcall` sees the result (for example `table.sort(t, pcall)`). It then calls Lua again, and that Lua code throws at its first bytecode. Patch 07's polls end such loops at their next poll (§4.12's list; F70, F71).

**Why status 7.** `LUA_ERRFILE` is 6 (`lauxlib.h:19`). `lj_err_mem` also treats `L->status == LUA_ERRERR+1` (6) as "inside `lua_open`". A dead coroutine keeps its status, and `lua_resume` on it pushes a message, which can raise `not enough memory` on that thread; with status 6 that path would unwind to a NULL C frame (by reading). 7 is free in `lua.h`, `lauxlib.h` and LuaJIT. It fits the 8-bit `L->status` and the 8-bit error-code fields of the SEH code and the DWARF exception class.

**The patch files.**
- Patch 01 owns the status, the API, the catch rule, the `wrap` re-raise and the `Makefile.dep` lines. The API belongs next to `luaJIT_interrupt` in `luajit_rolling.h`, which only 01 edits before 08. In patch 02, the hunk would depend on 01's header.
- Patch 07 owns the two `load` lines: both sit in D48's `load` hunk.
- In the regenerated 01, the old hunks keep their text; their `@@` line numbers now match vendor HEAD (047efd3b). In the D49 prototype's regenerated 07, only the `load` hunk changes, and the `lj_dispatch.c` hunk numbers move by 3 and 24 lines.
- The regenerated set lacks the D39 lines: they go into patch 02 (§4.5). Step 1 adds them, and rewords 07's comments (§4.10). The build of the regenerated set: E-S4.11.
- **README.** `natives/luajit-patches/README.md` gains one paragraph: patch 01 also adds the abort error (`LUAJIT_ERRABORT`, `luaJIT_abort`), which only the outermost `pcall` of each C frame catches, and `coroutine.wrap` re-raises it as it is; patch 07's `load` re-raises it (S6a, D49).

**Dependencies.** D49 does not need D39: `load` re-raises the abort error, and the catching `pcall` frame or resume base clears HOOK_ACTIVE (`lj_err.c:201`, `:234-235`). D39 is still needed for a hook error that `load` returns, which is a soft abort in a function reader (scenario 60). D49 needs I18, whose guard it changes. Its two `load` lines extend D48's hunk; without D48 they form a hunk of their own. It does not need D47. The prototype's patch files carry D47 and D48, so without either of them, step 1 regenerates the files.

**Not covered (UNVERIFIED).**
- macOS and Linux arm64: the arm64 DWARF and the ARM EHABI paths share `err_unwind`, but nobody built them. The internal unwinder (`LJ_UNWIND_EXT` off): by reading only.
- A status-7 throw with a trace frame on the C stack: `cm_hook` and the guard cannot reach it (the hook runs in the interpreter, and `intrpoll` refuses to run on a trace). FFI callback frames (FFI is off) and `FRAME_PCALLH` frames (CCLuaJIT has no Lua hooks): not probed.
- A build without `LUAJIT_ENABLE_INTERRUPT`: by reading, the preprocessor removes every new line in `lj_err.c` and `lib_base.c`; the `luajit.h` define and declaration and the two `Makefile.dep` lines are unconditional, as `luaJIT_interrupt`'s declaration is. Without the define, `luaJIT_abort` is declared and not defined. Not built.
- A program that replaces the registry value (after S4 exposes `debug.getregistry`): harmless by reading, not probed.
- The Java side end to end (CC:T's 1.5 s interrupt and 3 s abandonment): only the C machine probes ran. TSan: not run; the hunk adds no access from another thread.
- ASan's cost per throw (`__asan_handle_no_return` at each `lj_err_throw`): inferred, not profiled.

### 4.12 Patch 07: the polls in C loops, and no skip (D50)

`07-interruptible-patterns.patch` gains the polls of the list below, the recorder change in `lj_ffrecord.c`, and two changes in `lj_dispatch_intrpoll`: no skip after a normal return of the hook, and the saved PC of a Lua frame on top. §4.0 counts the file sections and hunks. The line numbers here refer to the build tree. The sweep's prototype regenerated patch 07 with every hunk of this section and those of D48 and D49; step 1 starts from it (E-S4.12).

**D50's polls** (the one list):

| File, function | Poll | What the caller re-reads or keeps across the poll |
|---|---|---|
| `lib_base.c`, `ffh_pairs` (`pairs`, `ipairs`) | the first statement | Nothing is taken yet (F67). |
| `lib_base.c`, the C fallback of `tostring` | the first statement | Nothing is taken yet (F67). |
| `lj_strfmt.c`, `lj_strfmt_putarg` (`string.format`) | before each conversion | `o` is taken after the poll; `sb` is `G->tmpbuf` (I21; F70). |
| `lib_math.c`, `math_min` (also `math_max`) | before each argument conversion | `L->base` and `L->top` are read again in each iteration (F73). |
| `lib_string.c`, `string_char` | before each argument conversion | Every argument is converted first, and `G->tmpbuf` is taken after the conversions (I22; F75). |
| `lib_string.c`, `max_expand` | once per subject char when the item is a set (`[...]`); once per 4,096 bytes otherwise, as before | Only pointers into anchored strings (F73). |
| `lib_table.c`, `table_insert` (three arguments) | before each slot that it moves | `dst` and `src` are taken after the poll (F73, F77). |
| `lj_buf.c`, `lj_buf_puttab` (`table.concat`) | before each element | `sb` is `G->tmpbuf` (I21); `recff_table_concat` no longer compiles the call (F68, F75). |
| `lib_base.c`, `unpack` | before each lookup, when `G(L)->intr` is set | `L->top` is read again; the stack room is checked again after the poll (I22; F75). |
| `lj_meta.c`, `lj_meta_cat` | before each `__concat` call, when `G(L)->intr` is set | `top` is kept as an offset; for BC_CAT, `L->top` is set first; `lj_dispatch_intrpoll` passes the saved PC (F71, F76). |

**`lj_dispatch_intrpoll`** (`lj_dispatch.c`):
- **No skip.** After a normal return of the hook, `g->intrskip = 0;` replaces D48's rule, and the define `LJ_INTR_CSKIP` goes (I23, F72). The field `intrskip` (`lj_obj.h`), its decrement in `lj_intr_pollg` (`lj_dispatch.h:150-152`) and its clear in `callhook` stay, so that M2 can add a skip for its own deferral.
- **The saved PC.** When a Lua frame is on top (`curr_funcisL(L)`: only `lj_meta_cat`'s poll), `lj_dispatch_intrpoll` passes the PC that the VM saved in its C frame. The protected part, `intrpoll_cp`, stores it in the C frame of `lj_vm_cpcall` before it calls `callhook`, so `lua_getinfo` gives the hook the current line of that Lua frame (F76).

The code of the fallbacks and of `string.format` (`lib_base.c` already includes `lj_dispatch.h`, `:34`):

```c
static int ffh_pairs(lua_State *L, MMS mm)      /* lib_base.c:87: the C fallback of pairs and ipairs */
{
  TValue *o;
  cTValue *mo;
  lj_intr_poll(L);  /* CC: __pairs = pairs tail-calls itself and runs no bytecode. */
  o = lj_lib_checkany(L, 1);
  mo = lj_meta_lookup(L, o, mm);
  ...                                            /* unchanged from here */

LJLIB_ASM(tostring)		LJLIB_REC(.)           /* lib_base.c:328: the C fallback of tostring */
{
  TValue *o;
  cTValue *mo;
  lj_intr_poll(L);  /* CC: __tostring = tostring tail-calls itself and runs no bytecode. */
  o = lj_lib_checkany(L, 1);
  ...                                            /* unchanged from here */

#include "lj_lib.h"                              /* lj_strfmt.c:22 */
#include "lj_dispatch.h"                         /* new: lj_intr_poll */

int lj_strfmt_putarg(lua_State *L, SBuf *sb, int arg, int retry)   /* lj_strfmt.c:368 */
  ...
    } else {                                     /* :381: the conversion branch */
      TValue *o;
      /* CC: poll before each conversion. A C __tostring or a slow number
      ** conversion runs no bytecode, so no count hook runs between them.
      ** The hook may reallocate the stack, so o is taken after the poll.
      ** sb is G->tmpbuf: a hook that returns normally must not use it or run the GC.
      */
      lj_intr_poll(L);
      o = &L->base[arg++];                       /* was :382, TValue *o = &L->base[arg++]; */
      if (arg > narg)
        lj_err_arg(L, arg, LJ_ERR_NOVAL);
      ...                                        /* unchanged from here */
```

The other polls, with their comments shortened (the regenerated patch has the full text; unchanged lines left out; `lib_math.c` and `lj_buf.c` gain `#include "lj_dispatch.h"`, and `lj_meta.c` gains it with `lj_state.h`):

```c
LJLIB_ASM(math_min)		LJLIB_REC(math_minmax IR_MIN)    /* lib_math.c:91; math_max shares it */
{
  int i = 0;
  do {
    /* CC: poll before each conversion. One call takes up to about 29,000
    ** string arguments, and each conversion costs O(length).
    */
    lj_intr_poll(L);
    lj_lib_checknumber(L, ++i);
  } while (L->base+i < L->top);
  return FFH_RETRY;
}

LJLIB_ASM(string_char)		LJLIB_REC(.)                  /* lib_string.c:66 */
{
  int i, nargs = (int)(L->top - L->base);
  char *buf;
  for (i = 1; i <= nargs; i++) {
    int32_t k;
    lj_intr_poll(L);          /* CC: as in math.min; no pointer into G->tmpbuf lives across it */
    k = lj_lib_checkint(L, i);                /* leaves the number in the argument slot */
    if (!checku8(k))
      lj_err_arg(L, i, LJ_ERR_BADVAL);
  }
  buf = lj_buf_tmp(L, (MSize)nargs);
  for (i = 1; i <= nargs; i++)
    buf[i-1] = (char)lj_lib_checkint(L, i);
  ...                                         /* unchanged from here */

  while ((s+i)<ms->src_end && singlematch(uchar(*(s+i)), p, ep)) {   /* lib_string.c:323, max_expand */
    i++;
    if (*p == '[') {  /* CC: a set is scanned whole for each char. */
      ms_poll(ms);
    } else {
      ms_poll_scan(ms, s+i);
    }
  }

    for (n = lj_lib_checkint(L, 2); i > n; i--) {   /* lib_table.c:89, table_insert */
      TValue *dst;
      cTValue *src;
      lj_intr_poll(L);        /* CC: the border (#t) can lie far out in the hash part */
      dst = lj_tab_setint(L, t, i);
      src = lj_tab_getint(t, i-1);
      ...                                           /* unchanged from here */

    for (;;) {                                      /* lj_buf.c:245, lj_buf_puttab (table.concat) */
      cTValue *o;
      char *w;
      /* CC: poll before each element. sb is G->tmpbuf, so a hook that
      ** returns normally must not use it or run the GC. A trace never
      ** calls this function (recff_table_concat()).
      */
      lj_intr_poll(sbufL(sb));
      o = lj_tab_getint(t, i);
      ...                                           /* unchanged from here */

static void LJ_FASTCALL recff_table_concat(jit_State *J, RecordFFData *rd)   /* lj_ffrecord.c:1449 */
{
#ifdef LUAJIT_ENABLE_INTERRUPT
  recff_nyiu(J, rd);   /* CC: lj_buf_puttab() polls; a trace cannot. Stitch, or stop the trace. */
#else
  ...                  /* the recorder code as before */
#endif
}

  do {                                              /* lib_base.c:239, unpack */
    cTValue *tv;
#ifdef LUAJIT_ENABLE_INTERRUPT
    if (LJ_UNLIKELY(G(L)->intr)) {
      lj_intr_poll(L);                              /* CC: a lookup can walk a long hash chain */
      lj_state_checkstack(L, (MSize)(e - i));       /* a hook that runs the GC can shrink the stack */
    }
#endif
    tv = lj_tab_getint(t, i);
    ...                                             /* unchanged from here */

      cTValue *mo;                                  /* lj_meta.c:245, lj_meta_cat, the metamethod branch */
#ifdef LUAJIT_ENABLE_INTERRUPT
      if (LJ_UNLIKELY(G(L)->intr)) {
	ptrdiff_t ofs = savestack(L, top);          /* CC: up to 197 calls; a C __concat runs no bytecode */
	if (!fromc) L->top = curr_topL(L);          /* the VM does not set L->top for BC_CAT */
	lj_intr_poll(L);
	top = restorestack(L, ofs);
      }
#endif
      mo = lj_meta_lookup(L, top-1, MM_concat);
      ...                                           /* unchanged from here */

static TValue *intrpoll_cp(lua_State *L, lua_CFunction dummy, void *ud)   /* lj_dispatch.c */
{
  UNUSED(dummy);
  if (ud) setcframe_pc(cframe_raw(L->cframe), (const BCIns *)ud);   /* CC: the saved PC of a Lua frame on top */
  callhook(L, LUA_HOOKCOUNT, -1);
  return NULL;
}
  ...                                               /* in lj_dispatch_intrpoll: */
    status = lj_vm_cpcall(L, NULL, curr_funcisL(L) ?
      (void *)(uintptr_t)cframe_pc(cframe_raw(L->cframe)) : NULL, intrpoll_cp);
    ...
    L->top = restorestack(L, top);
    g->intrskip = 0;   /* CC: no skip after a normal return (I23) */
```

- **Why these polls.** `ffh_pairs` and `tostring`'s fallback hold the only `FFH_TAILCALL` returns of LuaJIT's C fallbacks (`lib_base.c:94`, `:335`; F67). `lj_strfmt_putarg` makes one conversion per iteration of its loop and polls before each one, and one `string.format` call takes up to about 29,000 arguments (F70). The sweep found every other C loop with a costly step (F73), and a poll before each step cuts its stretch to one step (F74). The other C loops that call Lua poll before each callee call (`gsub`, the `load` reader, and `lj_meta_cat` with this list), poll between `sort`'s comparisons (F71), or make one call. What stays is §1.1's known gaps.
- **The first statement.** In the two fallbacks the poll comes before any stack pointer is taken, because `lj_dispatch_intrpoll` may reallocate the stack. A fast-function fallback is an allowed caller (`lj_dispatch.c:463-464`); the VM reloads `BASE` from `L->base` after a fallback, which `math_min` and `string_char` rely on. In `lj_strfmt_putarg` the poll comes before `o` is taken (F70). The rest of what `putarg` holds across the poll survives a hook that returns normally: integers, the format string (stack slot 1 anchors it), and `sb`, which points to `G->tmpbuf`. `lj_dispatch_intrpoll` restores `L->top` by offset. Without `LUAJIT_ENABLE_INTERRUPT`, `lj_intr_poll` is empty (`lj_dispatch.h:148-156`). Every poll of the list keeps I22: the table gives what each one re-reads.
- **The temporary buffer (I21).** `string.format` keeps its output in `G->tmpbuf` across the poll, also in its second pass, which LuaJIT's retry does not protect, and `table.concat` keeps its output there too (F75). A hook run that returns normally must therefore not use `tmpbuf` and must not run a GC step, whose atomic phase shrinks `tmpbuf` (`lj_gc.c:647`). `cm_hook`'s normal return makes no Lua API call (I21). Its raising paths (`soft_raise`, the abort error) never return, so the function unwinds and drops its buffer. `string.char` and `unpack` do not depend on I21 (I22, F75).
- **The JIT.** `lj_strfmt_putarg` never runs on a trace. The recorder compiles `%s` of a string and the number formats as calls of `lj_strfmt_putf*`, and at `%s` of anything else (NYI) it stitches (from a plain CALL), stops the trace (from CALLM, as in 13q and 13r) or aborts a short trace. So `format` calls `__tostring` only from the interpreter, where the poll runs. A trace holds unpolled number conversions of `format` for one loop iteration at most, and it tests `intr` at its loop (patch 01). `table.concat` is not compiled either: `recff_table_concat` calls `recff_nyiu`, with the same three outcomes (F68). The fallbacks of `math.min`, `math.max` and `string.char` run only from the interpreter; on a trace their string arguments are IR_STRTO conversions, which belong to the known gap of F80.
- **What the hook does there.** As in every patch 07 poll, nothing is yieldable. HARD and CLOSE throw the abort error (D49). SOFT raises the soft-abort text with the position of the first Lua frame (D38), or `Too long without yielding` when the coroutine has no Lua frame (as in F61). Inside a polled call, that position is the line of the call, and a `pcall` around the call catches the soft abort; in a concatenation it is the line of the concatenation (F76). Both are planned deviations (§2.2; F70, F77).
- **Cost.** With no request pending, each poll is one load and one branch, and the polls cost almost nothing per step. A call of `table.concat` that a trace compiled before now stitches or ends the trace, and costs more (F78). D50 accepts that cost.
- **Results.** F67, F70, F72, F74, F75, F76.
- **The patch owner.** Patch 07 holds every other poll and the build switch `-DLUAJIT_ENABLE_INTERRUPT`, and its `lib_base.c` section already holds the `load` hunk. No other patch touches `lj_strfmt.c`, `lib_math.c`, `lj_buf.c`, `lj_ffrecord.c` or `lj_meta.c` (E-S4.12).
- **Header.** Patch 07's header becomes the text below (the sweep's prototype wrote it; E-S4.12). Step 1 adds §4.10's rewording to its `lib_base.c` item.

```
CCLuaJIT patch 07: interruptible C library loops (pattern matching,
table.sort, plain find, the parser, the tostring and pairs fallbacks,
string.format, string.char, math.min/max, table.concat, table.insert,
unpack, __concat calls)
Gate: -DLUAJIT_ENABLE_INTERRUPT (needs patch 01). Applies on top of 01-06.

- lib_string.c: match() (every backtracking step), the max_expand and
  matchbalance scan loops poll G(L)->intr (the flag set by luaJIT_interrupt()).
  max_expand() polls once per char when the item is a set ([...]), because
  it scans the whole set for each char; otherwise once per 4096 bytes.
  string.char() polls before each argument conversion: a numeric string
  converts in O(length), and one call takes up to about 29,000 arguments.
  It takes its buffer (G->tmpbuf) only after the conversions.
  lib_table.c: table.sort's partition loops poll it too (adversarial inputs
  make the quicksort O(n^2) without any Lua code running). table.insert(t,
  pos, v) polls before each slot it moves: the border (#t) can lie far out
  in the hash part.
- lib_math.c: math.min() and math.max() poll before each argument
  conversion, as string.char() does.
- lj_buf.c: lj_buf_puttab() (table.concat) polls before each element. A
  number with a large exponent costs about 25 us (patch 05's round trip),
  and one call can take millions of elements.
  lj_ffrecord.c: table.concat is not compiled (the recorder stitches, stops
  or aborts the trace), because a trace cannot poll.
- lj_meta.c: lj_meta_cat() polls before each __concat call. One
  concatenation makes up to 197 metamethod calls, and a C __concat runs no
  bytecode. It sets L->top first: the VM does not set it for BC_CAT.
- lj_lex.c, lj_parse.c: the parser polls once per token (lex_scan), once per
  reader call (lex_more) and once per entry of the O(n^2) goto/label fixup at
  the end of a scope (gola_fixup). The parser runs no bytecode, and crafted
  sources make it slow without limit (labels, 'or' chains).
  lib_base.c: load(string) re-raises a run-time error from the parse (the
  hook's error), as Cobalt does; syntax and memory errors still return nil
  and the message. load(function) still returns nil and the message.
  Both forms re-raise an abort error (LUAJIT_ERRABORT, luaJIT_abort(),
  patch 01) as it is. tostring() and pairs()/ipairs() poll first in their C
  fallbacks: a metamethod that is the function itself (__tostring =
  tostring) makes them tail-call themselves with no bytecode. unpack() polls
  before each lookup: a lookup can walk a long hash chain (number keys with
  one hash). After a poll it checks its stack room again.
- lj_dispatch.c: lj_dispatch_intrpoll() runs the installed count hook from
  inside the C function, in a protected C frame (lj_vm_cpcall): the hook can
  raise an error (re-thrown in the C function, like "pattern too complex";
  an abort error, patch 01, is caught by the outermost pcall of the C frame;
  xpcall handlers are skipped as for other hook errors, patch 02), cannot
  yield (lua_isyieldable() == 0, lua_yield() raises an error), and may call
  lua_sethook/luaJIT_interrupt and grow the Lua stack. A hook that returns
  normally must not run the GC or use G->tmpbuf: string.format and
  table.concat keep their output in G->tmpbuf across their polls. No poll
  is skipped: the next poll runs the hook whenever G(L)->intr is set.
  Never runs on a trace.
- lj_str.c: lj_str_find() (plain find; also called from JIT-compiled code and
  the recorder, where polling is impossible) switches from memchr/memcmp to
  the Two-Way algorithm after a work budget: worst case O(n+m) instead of
  O(n*m); typical searches are unchanged.
- lj_strfmt.c: lj_strfmt_putarg() (string.format) polls before each
  conversion. A C __tostring (table.concat, table.maxn, pcall) or a slow
  number conversion runs no bytecode, and one format call takes up to
  about 29,000 arguments.
```

- **The doc comment of `lj_dispatch_intrpoll`.** It becomes the text below (the sweep's prototype wrote it; E-S4.12):

```c
/* Service a pending interrupt request (luaJIT_interrupt()) from inside a
** long-running C library function or VM helper: pattern matching,
** table.sort, the parser inside load() (lex_scan(), lex_more(),
** gola_fixup()), the tostring and pairs fallbacks, string.format,
** string.char, math.min/math.max, table.concat, table.insert, unpack and
** the __concat calls of one concatenation (lj_meta_cat()).
** Called via lj_intr_poll()/lj_intr_pollg() when G(L)->intr is set.
**
** The installed count hook is called exactly as at a bytecode boundary
** (event LUA_HOOKCOUNT, currentline -1, top frame = the poll's caller), with
** two differences:
** - It runs inside a protected C frame (lj_vm_cpcall), so the C function
**   below cannot be resumed after a yield: lua_isyieldable() returns 0 and
**   lua_yield() raises "attempt to yield across C-call boundary".
** - An error raised by the hook is re-thrown with lj_err_throw() in the
**   context of the C function. Like any other error raised by a library
**   function (e.g. "pattern too complex"), it unwinds the C function's
**   frames and is caught by the nearest pcall/xpcall/lua_pcall/resume. An
**   abort error (LUAJIT_ERRABORT, luaJIT_abort(), patch 01) is caught by the
**   outermost pcall/xpcall of the C frame instead. Like errors from ordinary
**   hooks (see lj_err_run()), it does not run xpcall message handlers.
** No poll is skipped: the next poll calls the hook whenever G(L)->intr is
** set, so a request that arrives while the hook runs is served at the next
** poll. A hook that re-arms with luaJIT_interrupt(L) and returns normally is
** called again at the next poll, and at the next bytecode boundary (where
** the count hook runs because luaJIT_interrupt() sets hookcount to 1).
**
** Safety: the caller must be C code running on behalf of the interpreter
** (a lua_CFunction, a fast function fallback, or a VM helper that sets
** L->top first, as lj_meta_cat() does; the hook then sees the PC that the
** VM saved for the Lua frame on top). On a JIT-compiled trace the call
** does nothing. The hook may reallocate the Lua stack, so the caller must
** not hold pointers into the Lua stack across the call; L->top is
** preserved. A hook that returns normally must not run the GC or use
** G->tmpbuf: string.format (lj_strfmt_putarg()) and table.concat
** (lj_buf_puttab()) keep their output in G->tmpbuf across their polls.
** A hook that raises an error may do both.
*/
```

- **README.** `natives/luajit-patches/README.md` gains, in 07's paragraph: patch 07 also polls at the start of the `tostring` and `pairs`/`ipairs` C fallbacks, which otherwise can tail-call themselves with no bytecode; it polls before each conversion of `string.format`, which otherwise can make up to about 29,000 C calls or slow number conversions with no bytecode; it polls before each argument conversion of `math.min`, `math.max` and `string.char`, before each element of `table.concat` (which the JIT then no longer compiles), before each slot that `table.insert(t, pos, v)` moves, before each lookup of `unpack`, once per char when `max_expand` matches a set, and before each `__concat` call of one concatenation; and no poll is skipped after a normal return of the hook (S6a, D50).
- **Not covered.** macOS and Linux arm64: not built; `lj_meta_cat`'s VM callers on the other targets reload `BASE` after the call by reading only. `buffer:putf`, the other caller of `lj_strfmt_putarg` (`lib_buffer.c:155`), is unreachable in the curated state, because only `require` loads `string.buffer` and the curated state does not open the package library; it also writes its own buffer, not `G->tmpbuf`. The sweep's prototype did not repeat the format prototype's scan of the C-stack edge (F70) for the new polls; by reading, they sit in C functions and fast-function fallbacks as `string.format`'s does, and `lj_meta_cat`'s poll runs one C frame shallower. The variant that removes `intrskip`, its decrement and its clear was not built. `run-harnesses.sh` did not run on the sweep's build. No release build ran on Ubuntu 26.04: the prototype and the shared regression harness ran only its assert build, under ASan and UBSan, and there the vendor UBSan report at `lj_buf.h:170` ends all runs but one of `cat198_concat` (198 operands with `__concat = table.concat`) before the abort (F74). The Java side end to end (CC:T's 1.5 s interrupt and 3 s abandonment): only the C machine probes ran. Step 1 runs Tier 0 13q, 13r and 13s on every platform.

---

## 5. Outcome mapping additions (to M1.md §3.12 and S2.md §5)

| Native outcome | `MachineResult` | VM afterwards |
|---|---|---|
| ABORTED (a hard abort, or CLOSE, during the resume; seen by the hook or by `api_call`'s guard) | `TIMEOUT`; no log line, as Cobalt (`CLM:149-151`) | freed |
| ABORTED at entry (HARD or CLOSE pending, no Lua call) | `TIMEOUT`; the event is not delivered, as on Cobalt (F48) | freed |
| A filtered event while HARD is pending | `OK`, no native call (unchanged) | kept; `reset()` then clears the HARD |
| YIELD or RETURNED with `timeout.isHardAborted()` (D40) | `TIMEOUT` | closed and freed |
| An uncaught soft abort | `error("bios.lua:N: Too long without yielding\nstack traceback:…")`, logged at WARN | freed |
| ERROR `not enough memory` from a request at the stack limit under an exhausted cap (F53; D40 does not apply to ERROR) | `error("not enough memory\nstack traceback:…")`, logged at WARN | freed |
| ERROR `stack overflow` from a request within 21 slots of the limit while the stack already has the headroom size, with no `pcall` below it (§4.2, §4.9; D40 does not apply) | `error("stack overflow\nstack traceback:…")`, logged at WARN | freed |
| `close()` while running (now interrupts) | `TIMEOUT` (`closedWhileRunning`, unchanged) | freed by the worker |

| What Lua sees | LuaJIT | Cobalt |
|---|---|---|
| a soft abort in Lua code | catchable `bios.lua:N: Too long without yielding`, except inside a `coroutine.wrap` function called from Lua code (§2.2, until S6b; F60) | same |
| a soft abort inside `string.find`, `match`, `gmatch`, `gsub`, a `table.sort` comparator, a builtin | the same text, with the innermost Lua frame's line (D38) | same |
| a soft abort during a default-comparator `table.sort` | raised inside `sort`; an enclosing `pcall` catches it (F59) | planned deviation (§2.2, F59) |
| a soft abort inside a polling C function reached by a tail call | the caller's caller's position (F61) | planned deviation (§2.2, F61) |
| a soft abort while `load` parses a string | raised inside `load`; `pcall(load, s)` returns `false, "bios.lua:3: …"` (D48) | same |
| a soft abort while `load` parses a function reader's source (not in the reader's code) | `nil` and the position of the `load` call (F58) | planned deviation (§2.2, F58) |
| `load(s)` of nested functions near the Lua stack limit | raises `stack overflow` (F58) | not comparable: Cobalt's parser uses no Lua stack |
| a soft abort under `xpcall` | the handler does not run | planned deviation (§2.2, F46) |
| a soft abort inside a looping `xpcall` handler | `false, "bios.lua:N: Too long without yielding"` | planned deviation (§2.2, F46) |
| a soft abort whose message cannot be allocated | `not enough memory` | UNVERIFIED (Cobalt allocates in the JVM) |
| a soft abort at the stack limit when the stack cannot grow (an exhausted cap, or a stack that already uses the error headroom) | the `pcall` around the window sees `not enough memory` or `stack overflow`; the soft abort is raised at the next bytecode of the frame that caught it (F53) | not comparable: Cobalt's stack limit and memory accounting differ |
| a hard abort | no host call starts after the hook first sees it (I18). On a stack that cannot yield, and in every coroutine but the bios coroutine, the hard abort is the abort error (I19, I20; D49, F38, F55). A C loop whose callback is a catching C function (`pcall`, `xpcall`, `coroutine.resume`) goes on until its next poll (§4.12's list; F69, F71) | nothing (`HardAbortError`) |
| a soft abort while `string.format` makes C calls (a C `__tostring`, or slow number conversions) | raised inside `format`, with the line of the `format` call; a `pcall` around that call catches it (F70) | planned deviation (§2.2, F70) |
| a soft abort inside `math.max`, `math.min`, `string.char`, `table.concat`, `table.insert(t, pos, v)` or `unpack` | raised inside the call, with the line of the call; a `pcall` around that call catches it (F77) | planned deviation (§2.2, F77) |
| a soft abort while one concatenation makes `__concat` calls | the line of the concatenation, in the same function (F76, F77) | the next instruction's line: a planned deviation when that is another line (§2.2, F77) |
| a request while `tostring`, `pairs` or `ipairs` calls itself through its own metamethod (`__tostring = tostring`) | D50's poll serves it: HARD and CLOSE end the machine; SOFT gives the soft-abort text with the position of the first Lua frame, `false\|bios.lua:3: …` for `pcall(tostring, o)` on line 3 (F67) | planned deviation (§2.2, F67) |

---

## 6. Tests

### 6.1 Tier 0 (`machine_test.c`; Windows and Alma 8 with the assert build, Ubuntu 26.04 under ASan and UBSan)

The host functions gain `t.gate()` (sets a flag the test thread waits for, and, at its first call in a run, records the hook count of `cm_test_abort` for 13q–13s), `t.req(bits)` (calls `cm_request` from phase 2, returns nothing, and counts its calls for 13d and 13o), `t.closeme()` (`cm_request(CM_RQ_CLOSE)` from phase 2), `t.report(…)` (records its arguments for the check), `t.ws()` (returns `" "`, 13p) and `t.now()` (returns a monotonic clock in milliseconds, 13s `set_scan`). `t.capnow(n)` gains an optional slack: the cap becomes the bytes in use plus n (13m). `t.mark()` also counts the calls it gets while `cm_test_abort` reports `aborting` 1 (§4.1). A request "after the gate" comes from a second thread (`thr_start`, `machine_test.c:98-157`), 100 ms after the gate unless the case gives another delay. Every case checks `cm_test_abort` and, for an abort, `msg` exactly `Too long without yielding` with `tb == SIZE_MAX`, then `cm_resume` → INTERNAL `machine is dead`, then `cm_free` → OK.

Each S6a case runs under a watchdog thread. After 10 s it prints the case name and `cm_test_abort`, then ends the process with exit 1. It does not wait for the VM thread. Without it, a hang would cost `machine-test.sh`'s 900 s timeout and name no case (F64).

**Item 13 (aborts), new.**
- **13a hook.** After `cm_load`: `lua_gethook(L) != NULL`, `lua_gethookmask(L) == LUA_MASKCOUNT`, `lua_gethookcount(L) == 10000` (through `cm_test_state`). Before `cm_load` and after a failed load: no hook. `cm_request(NULL, …)` → INTERNAL.
- **13b soft-abort texts** (each first line exactly):
  - `while true do end` → ERROR `bios.lua:1: Too long without yielding`, then `stack traceback:`;
  - a loop in `f` called on line 4 → `bios.lua:2: …`, traceback `bios.lua: in local 'f'`, `bios.lua:4: in main chunk`;
  - `pcall(function() … end)` → `false|bios.lua:2: …`;
  - `pcall(string.find, s, '.-.-.-.-b$')` on line 2 → `false|bios.lua:2: …`; the same through `match`, `gsub`, a wrapping function, and a `gmatch` loop (`bios.lua:4`);
  - an uncaught `string.find` on line 3 → `bios.lua:3: …`;
  - a `sort` comparator looping on line 2 → `false|bios.lua:2: …`;
  - `table.remove` (a builtin) in a loop on line 3 → `false|bios.lua:3: …`;
  - a coroutine and a `wrap` function → `false|bios.lua:2: …`, and `dead`;
  - the planned deviations of §2.2 (F46): `xpcall` with a handler and a looping handler → `false|bios.lua:2: …` (no `H:`).
- **13c soft abort, once and per unit (E-S6.1).**
  - Two bounded loops in one `pcall` each, SOFT sent twice in the unit: exactly one raised.
  - Three units of `pcall(loop); coroutine.yield(e)`, with `cm_request(0)` after each (the `reset()`): three YIELDs, each filter `bios.lua:2: Too long without yielding`; then HARD → ABORTED.
  - SOFT requested while idle, then `cm_request(0)`: the next unit runs normally.
  - SOFT requested while idle and not cleared: the next resume raises `bios.lua:2: …` before line 2's host call runs (F41).
  - SOFT from a host call (`t.req(1)` on line 1): `bios.lua:2: …`.
- **13d hard-abort shapes**, each ABORTED, the request to the return of `cm_resume` under 100 ms: a loop; a `pcall` loop; a looping `xpcall` body and handler; a handler looping after `error`; three nested coroutines; `pcall(coroutine.wrap(loop))`; a `gsub` callback loop; a `sort` comparator loop; `string.find` in a `pcall` loop; a compiled parent resuming a `wrap` function and a coroutine; `gsub` with a `wrap` function; `sort` with a `wrap` comparator; a `gsub` table replacement with `__index` calling a `wrap` function; `load(coroutine.wrap(loop))`; `local o = setmetatable({}, {__tostring = function() while true do end end})\nwhile true do pcall(string.format, "%s", o) end` (not yieldable, F38).
  - **No host call after the abort (I18, I20, F55).** `t.mark` counts the calls it gets while `aborting` is 1. Each of these ends ABORTED with that count 0:
    - `r_hm_sort_dense`: `local t2 = {} for i = 1, 2e5 do t2[i] = (i * 7919) % 2e5 end\nlocal m = t.mark\nlocal w = coroutine.wrap(function() while true do m() m() m() m() m() m() m() m() end end)\nwhile true do pcall(table.sort, t2, w) end`, HARD 150 ms after the start. Without the bios-only yield and without I18, such calls run.
    - `e_sort_wrap_host`: `local w = coroutine.wrap(function()\n  while true do t.mark(t.req(2)) end\nend)\nlocal x = {} for i = 1, 100 do x[i] = i end\nlocal ok, e = pcall(table.sort, x, w)\nt.report(ok and 1 or 2)\nwhile true do end`. The HARD comes from `t.req(2)`, so the hook runs at the CALL of `t.mark` in `w`'s coroutine, throws the abort error, and the wrap re-raises it (I20). Without the bios-only yield, the hook yielded there; then, without I18, `sort` resumed `w`, and `t.mark` ran once. Also no `t.report`.
    - `e_sort_lt_is_wrap`: the same `w` as the `__lt` metamethod of the elements, and `table.sort(x)` with no comparator.
    - `sort_host_cmp` (I18 alone): `t.gate()\nlocal x = {2, 2, 2, 2, 2}\nlocal ok, e = pcall(table.sort, x, t.req)\nt.mark()\nwhile true do end`, with no other request. The host function is the comparator, so `sort` calls it with no bytecode between the calls. The first call sends HARD; the guard refuses the next one. Expected: ABORTED, `t.req` called exactly once, marks 0. Without I18, `t.req` runs again before `sort`'s first poll. The three cases above pass with I18 or with the bios-only yield alone: with I20 the wrap's coroutine dies, so `sort` never re-runs its CALL.
- **13e `aborting` maps every status:** an uncaught throw in a `gsub` callback (`LUAJIT_ERRABORT`, D49; `LUA_ERRRUN` without D49); `return pcall(string.gsub, …)` (the coroutine returns, `lua_resume` 0); a hook yield (`LUA_YIELD`). All ABORTED.
- **13f at entry.** HARD requested while SUSPENDED, then `cm_resume` with an event: ABORTED, `aborting` 0, `cm_test_used` unchanged, the bios's `t.mark` never called. The same on `CM_NEW`.
- **13g from phase 2.** `t.req(2)` and `t.closeme()` on line 1, `t.mark()` on line 2: ABORTED, marks 0.
- **13h CLOSE stays.** CLOSE, then `cm_request(0)`, then `cm_request(SOFT)`: the request word is `0x5`; the next resume is ABORTED at entry.
- **13i before the hook.** SOFT requested on `CM_NEW` before `cm_load`, then a loop: ERROR `bios.lua:1: …`.
- **13j out of memory.** The loop compiles first (F49), then `t.capnow()`:
  - SOFT: `pcall` returns `not enough memory`; the soft abort is used up;
  - then HARD: ABORTED.
- **13k `load` readers (D39).** HARD in `while true do load(function() while true do end end) end` → ABORTED. SOFT inside a reader (`load` returns `nil, "bios.lua:3: …"`), then HARD in a later loop → ABORTED. Without D39 the second case hangs, and the case watchdog fails the run after 10 s. The first ends ABORTED through D49's re-raise (§4.11 "Dependencies").
- **13l the hook stays.** After 13c's three units, `lua_gethookcount(L)` is still 10000 and the mask still `LUA_MASKCOUNT`. And `(G(L)->hookmask & HOOK_ACTIVE) == 0` between calls; this is checked after every S6a case (`lj_obj.h`), because `lua_gethookmask` cannot show HOOK_ACTIVE (F64).
- **13m the Lua stack limit (D47, F52, F53).** The scan, the regular-hooks case and the cap case use the bios files that commit 0 adds (§8.2): `docs/port-1.21.1/artifacts/s6a/bios/stkov_scan.lua`, `stkov_interp_5.lua`, `stkov_cap2_5_0.lua`, `stkov_cap2_5_200.lua` and `stkov_cap2_10_0.lua`. The probes built them in C; `machine_test.c` uses the exact text of these files, because the k ranges and line numbers below follow from it. Each file defines `leaf(...)`, which sets `reached`, and `rec(n, k)`, which declares 180 locals (`local a1, a2, …, a180`) and calls `leaf(unpack(PAD, 1, k))` at depth 0, with `PAD = {1, …, 300}`. A binary search then finds the deepest depth `lo` whose leaf is reached, so `pcall(rec, lo, k)` enters the leaf with k pad values near the stack limit. Each check also runs on the assert build, and no case lowers the cap before its loops compile (F49).
  - **Scan** (`stkov_scan.lua`, 26 lines). The leaf runs `while true do end` on line 5 (`mode = 1`), and line 9 is `rec`'s `leaf(unpack(PAD, 1, k))`. After the search, one unit per k from 125 to 160: `t.gate()`, `pcall(rec, lo, k)`, and a yield of the result. SOFT 30 ms after each gate, `cm_request(0)` between units: for k = 125–154 the `pcall` returns `false, "bios.lua:5: Too long without yielding"`; for k = 155–160 it returns `false, "bios.lua:9: too many results to unpack"` (the leaf is not reached). Without D47, the upper k of the first range give `bios.lua:5: stack overflow` (F52).
  - **No host call in the window.** For K = 3 to 9:

    ```lua
    local K = <K>
    local max, target = 0, math.huge
    local function g() while true do end end
    local function f(n)
      max = n
      if n >= target then
        while true do pcall(g) end
      end
      f(n + 1)
    end
    pcall(f, 1)
    target = max - K
    local ok, e = pcall(f, 1)
    t.report(max)
    error(tostring(e), 0)
    ```

    The first `pcall(f, 1)` overflows and sets `max`. Then `while true do pcall(g) end` runs at `max - K`, with no host call. HARD 500 ms after the start, and in a second run CLOSE (`cm_request(HARD|CLOSE)` sets CLOSE only, §4.1): each ABORTED within 100 ms of the request, `hooks` 1. Without D47 every one of these hangs, with I18 too.
  - **Regular hooks, no request** (`stkov_interp_5.lua`, 38 lines). This file has the probe's other prefix: the same `leaf` and `rec`, with the switches `lmode` and `rmode`. Its tail finds `kmax`, the largest pad k whose leaf is reached. The leaf at `kmax - 5` runs an interpreted loop (`lmode = 2`: a new closure per step), so regular count hooks run in the window. `t.report(1, 1, …)`: the `pcall` returns `true` (without D47: a spurious `stack overflow`). Then a leaf with `kmax + 20` pad values is not reached: `t.report(2, 0, 0, …)` with `too many results to unpack`. The stack limit is back.
  - **The cap** (`stkov_cap2_<off>_<slack>.lua`, 42 lines, the same prefix): every loop compiles first (`lim = 1000`, then `lim = -1`), then `t.capnow(slack)`, then `t.gate()` and the window with `kmax - off` pad values, where the leaf spins in its compiled loop. SOFT|HARD 100 ms after the gate, no repeat. For (off, slack) = (5, 0), (5, 200) and (10, 0): ABORTED in 10 of 10 runs each (without D47: fewer, F53).
- **13n the parser (D48, F57, F58).** The bios, given here in full:
  - `labels_multi` (8 functions of 65,000 labels, 9.3 MB, built in the bios):

    ```lua
    local p = {}
    for i = 1, 65000 do p[i] = "::l" .. i .. ":: do end" end
    local body = "local function f() " .. table.concat(p, " ") .. " end\n"
    p = nil
    local s = string.rep(body, 8)
    body = nil
    t.gate()
    local f, e = load(s)
    t.mark()
    while true do end
    ```

    HARD, and on a second machine CLOSE, 50 ms after the gate: ABORTED within 100 ms of the request, marks 0. Without D48 the case misses the 100 ms bound (F58).
  - `random_hard`: `t.gate()\nlocal f, e = load(math.random)\nt.mark()\nwhile true do end`. HARD 50 ms after the gate: ABORTED within 100 ms, marks 0. Without D48 the case misses the 100 ms bound (F58).
  - `skip_soft_soft_hard`, two `pcall(load, src)` of a 100,000-term `or` chain: `local src = "local a local x = a" .. string.rep(" or a", 1e5)\nt.gate()\nlocal ok1, e1 = pcall(load, src)\nt.report(ok1 and 1 or 2)\nlocal ok2, e2 = pcall(load, src)\nt.mark()\nwhile true do end`. SOFT 20 ms, SOFT 1,500 ms and HARD 2,600 ms after the gate. `t.report(2)` once (the first SOFT left the first `load`); marks 0 when the HARD is sent (the second parse still runs); ABORTED within 100 ms of the HARD. With patch 07's old skip rule the case misses the 100 ms bound (F58); with no skip it keeps its result (F72).
  - `soft_load_string` (the bios of scenario 68), SOFT 20 ms after the gate: ERROR `false|bios.lua:3: Too long without yielding`, then `stack traceback:`, `[C]: in function 'error'`, `bios.lua:4: in main chunk`.
  - `soft_load_reader_one` (the bios of scenario 68b), SOFT 20 ms after the gate: ERROR `nil|bios.lua:9: Too long without yielding` (§2.2).
  - `winnest`, a Lua stack overflow inside the parser, with no request:

    ```lua
    local K = 8
    local src = string.rep("local function f() ", 60) .. string.rep("end ", 60)
    local max, target, res = 0, math.huge, "not reached"
    local function f(n)
      max = n
      if n >= target then
        local ok, e, e2 = pcall(load, src)
        res = tostring(ok) .. "|" .. tostring(e) .. "|" .. tostring(e2)
        error("LEAF " .. res, 0)
      end
      f(n + 1)
    end
    pcall(f, 1)
    target = max - K
    local ok, e = pcall(f, 1)
    error(tostring(e), 0)
    ```

    ERROR, first line `LEAF false|stack overflow|nil`: the parser's stack overflow is `LUA_ERRRUN`, and D48's rethrow raises it from `load` (F58). Without D48: `LEAF true|nil|stack overflow`.
  - 13k's reader cases keep their results.
- **13o one request at the boundary depth (F52).** One machine for each K from 4 to 12, and no request but the one from `t.req(2)`:

    ```lua
    local K = <K>
    local max, target, sent = 0, math.huge, false
    local function f(n)
      max = n
      if n == target then t.req(2) sent = true end
      f(n + 1)
    end
    pcall(f, 1)
    target = max - K
    pcall(f, 1)
    if not sent then error("not reached", 0) end
    t.mark()
    error("not stopped", 0)
    ```

    `t.req` counts its calls, and each K is judged by that count:
    - No `t.req` call: the call to the host function overflowed before `api_call` ran. The run ends ERROR `not reached`, and the K is skipped.
    - One `t.req` call: the run ends ABORTED, and `t.mark` is never called (marks 0). The hook serves the request at `sent = true`, with D47's headroom when needed.

    At least one K ends ABORTED. No K can hang: the last line is an error. A build without D47 gives ERROR `not reached` at the boundary K although `t.req` ran: the hook's stack check raises `stack overflow` before `sent = true`, and I18 cannot serve the request, because no host call follows. The case then fails.
- **13p a host-function `load` reader (F56, I18).** `t.gate()\nlocal f, e = load(t.ws)\nt.report(1)\nwhile true do end`, where `t.ws` returns `" "`: HARD 50 ms after the gate → ABORTED within 100 ms, no `t.report`; the same with CLOSE. Without I18 and D48: a hang.
- **13q the abort error, the bios-only yield and the format poll (D49, D50, F65, F66, F69, F70; E-S6.1).** "Hook calls" counts the hook runs from the first `t.gate()` (which records the count, §6.1's host functions) to the return of `cm_resume`. Each case runs on every Tier 0 platform.
  - `cascadeS_120`: 120 coroutines, each with 16,000 nested `pcall` frames behind a `table.sort` comparator, under the 64 MiB cap; the loop runs at the bottom of the last one:

    ```lua
    local PER, LEVELS = 16000, 120
    local n, k = PER, LEVELS
    local chain, level
    chain = function()
      if n == 0 then
        if k == 0 then t.gate() while true do end end
        k = k - 1; n = PER
        coroutine.resume(coroutine.create(level))
        return
      end
      n = n - 1
      pcall(chain)
    end
    level = function() table.sort({1, 2}, function() chain() return false end) end
    level()
    t.mark()
    while true do end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, marks 0. The hook calls are printed. Without D49 the case misses the 100 ms bound (F65).
  - `cascadeW_120`: the same bios with `coroutine.wrap(level)()` in place of `coroutine.resume(coroutine.create(level))`. HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 130 hook calls (without the `wrap` re-raise or without D49: more, F66).
  - `xpcall_nest`: 4,000 nested `xpcall`s behind a comparator, each handler a loop:

    ```lua
    local runs = 0
    local function h(m) runs = runs + 1 for i = 1, 1e5 do end return m end
    local function chain(n)
      if n == 0 then t.gate() while true do end end
      local ok = xpcall(function() chain(n - 1) end, h)
      return ok
    end
    table.sort({1, 2}, function() chain(4000) return false end)
    t.mark()
    error("end runs=" .. runs, 0)
    ```

    HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (without D49: more, F66). No handler runs.
  - `xpcall_guard`: the same bios with `while true do t.nop() end` at the bottom, so `api_call`'s guard or the hook throws first. HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (without D49: more, F66).
  - `load_string_nest`: `load` of a 6 MB string in a loop, under 8,000 nested `pcall`s behind a comparator; the parser poll throws:

    ```lua
    local src = string.rep("x = 1 ", 1e6)
    local function chain(n)
      if n == 0 then t.gate() while true do load(src) end end
      pcall(chain, n - 1)
    end
    table.sort({1, 2}, function() chain(8000) return false end)
    t.mark()
    while true do end
    ```

    HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (without D49: more, F66).
  - `load_reader_nest`: the same with a function reader of 60 KB pieces:

    ```lua
    local piece = string.rep("x = 1 ", 1e4)
    local function chain(n)
      if n == 0 then
        t.gate()
        while true do
          local k = 0
          load(function() k = k + 1 if k > 100 then return nil end return piece end)
        end
      end
      pcall(chain, n - 1)
    end
    table.sort({1, 2}, function() chain(8000) return false end)
    t.mark()
    while true do end
    ```

    HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (without D49: more, F66).
  - `fmt_chain` (F55, I20): nested `string.format` calls whose `__tostring` functions are `coroutine.wrap` functions, 7,990 arguments per call and three levels:

    ```lua
    local N, D = 7990, 3
    local fmt = string.rep('%s', N)
    local function mk(level)
      if level == D then
        return coroutine.wrap(function() t.gate() while true do end end)
      end
      local inner = mk(level + 1)
      local o = setmetatable({}, {__tostring = inner})
      local args = {} for i = 1, N do args[i] = o end
      return coroutine.wrap(function()
        while true do local s = string.format(fmt, unpack(args)) end
      end)
    end
    local w1 = mk(1)
    local o = setmetatable({}, {__tostring = w1})
    local args = {} for i = 1, N do args[i] = o end
    while true do pcall(string.format, fmt, unpack(args)) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls, and no host call after the gate. The bios has no `t.mark`: its last loop never ends on its own. Without the bios-only yield, neither request ends the run, and the case watchdog fails it (F69).
  - `sort_resume_fmt` (I20): `coroutine.resume` as a `sort` comparator, over coroutines that run `string.format` with a `wrap` `__tostring`:

    ```lua
    local N = 7990
    local inner = coroutine.wrap(function() t.gate() while true do end end)
    local o = setmetatable({}, {__tostring = inner})
    local args = {} for i = 1, N do args[i] = o end
    local fmt = string.rep('%s', N)
    local cos = {} for i = 1, 64 do cos[i] = coroutine.create(function() while true do local s = string.format(fmt, unpack(args)) end end) end
    while true do pcall(table.sort, cos, coroutine.resume) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms, at most 10 hook calls (without the bios-only yield: more, F69).
  - `format_pcall` (D50's format poll, F70): `string.format` of 7,990 objects whose `__tostring` is `pcall` and whose `__call` loops:

    ```lua
    local mt = {}
    mt.__tostring = pcall
    mt.__call = function() t.gate() while true do end end
    local o = setmetatable({}, mt)
    local args = {} for i = 1, 7990 do args[i] = o end
    local fmt = string.rep('%s', 7990)
    while true do pcall(string.format, fmt, unpack(args)) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls for this bios. The hook throws in the first `__call`, `pcall` catches it, and the poll before the second conversion throws the abort error out of `format`. Without the poll, `format` makes all 7,990 `__tostring` calls, and each one throws at its first bytecode (F70).
  - `format_pcall_29k` (D50, F70): the same shape with 29,000 arguments, which a vararg function passes by tail calls (`unpack` stops at 7,999):

    ```lua
    local mt = {}
    mt.__tostring = pcall
    mt.__call = function() t.gate() while true do end end
    local o = setmetatable({}, mt)
    local N = 29000
    local fmt = string.rep('%s', N)
    local function f(n, ...) if n == 0 then return string.format(fmt, ...) end return f(n - 1, o, ...) end
    while true do pcall(f, N) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 30 hook calls (without the format poll: more, F70).
- **13r C work with no bytecode (D50, F67, F70, I21).** Four fast-function bios, each run with HARD, with CLOSE and with SOFT, 100 ms after the gate, and `fmt_maxn` and `fmt_soft_normal` (below):
  - `ffloop_tostring`:

    ```lua
    t.gate()
    local o = setmetatable({}, {__tostring = tostring})
    local ok, e = pcall(tostring, o)
    error(tostring(ok) .. "|" .. tostring(e), 0)
    ```

  - `ffloop_pairs` and `ffloop_ipairs`: the same four lines with `{__pairs = pairs}` and `pcall(pairs, o)`, and with `{__ipairs = ipairs}` and `pcall(ipairs, o)`.
  - `ffloop_call`:

    ```lua
    -- __call = tostring and __tostring = the object itself: tostring(o) tail-calls o, which calls tostring(o, o) ...
    t.gate()
    local mt = {}
    local o = setmetatable({}, mt)
    mt.__call = tostring
    mt.__tostring = o
    local ok, e = pcall(tostring, o)
    error(tostring(ok) .. "|" .. tostring(e), 0)
    ```

  HARD and CLOSE: ABORTED within 100 ms of the request, at most 10 hook calls. SOFT: ERROR, first line `false|bios.lua:3: Too long without yielding` (`ffloop_call`: `false|bios.lua:7: …`), then `stack traceback:`. This SOFT checks the planned deviation of §2.2 (F67). Without D50 every run hangs with 0 hook calls, and the case watchdog fails it.
  - `fmt_maxn` (D50's format poll, F70): `string.format` with N `%s` arguments whose `__tostring` is `table.maxn` over 4,194,304 slots (a slow call, no bytecode):

    ```lua
    local o = setmetatable({}, {__tostring = table.maxn})
    for i = 1, 4194304 do o[i] = true end
    for i = 2, 4194304 do o[i] = nil end
    local N = <N>
    local args = {}
    for i = 1, N do args[i] = o end
    local f = string.rep('%s', N)
    t.gate()
    local s = string.format(f, unpack(args))
    t.report(#s)
    while true do end
    ```

    N = 7990, HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls, no `t.report`. Without the format poll, `format` makes all 7,990 `table.maxn` calls first (F70), and the case watchdog fails the run. N = 100, SOFT 50 ms after the gate: ERROR, first line exactly `bios.lua:9: Too long without yielding`, then `stack traceback:` with `[C]: in field 'format'` and `bios.lua:9: in main chunk`. This checks the planned deviation of §2.2 for `string.format` (F70): this design without the format poll gives Cobalt's text.
  - `fmt_soft_normal` (I21): a hook run that returns normally inside the single pass of `string.format`:

    ```lua
    local N = 7990
    local args = {}
    for i = 1, N do args[i] = 1.7976931348623157e308 end
    local f = string.rep('%s,', N)
    local want = string.format(f, unpack(args))
    t.gate()
    local ok, e = pcall(string.format, f, unpack(args))
    local s = string.format(f, unpack(args))
    t.report((not ok and s == want) and 1 or 2)
    error("done", 0)
    ```

    SOFT 50 ms and 100 ms after the gate: ERROR, first line `done`, `t.report(1)`, 2 hook calls. The first SOFT leaves the first `format`; the second runs `cm_hook` with nothing to do inside the second `format`. With `cm_test_i21break(m, 1)` (§4.1), the same bios gives `t.report(2)`: the hook's push corrupts the output (F70).
- **13s the sweep's polls (D50; F68, F71–F77).** Each case runs on every Tier 0 platform. HARD and CLOSE: ABORTED within 100 ms of the request, marks 0, and at most 10 hook calls unless the case gives another bound. SOFT: ERROR with the first line given, 1 hook call. Without the poll that a case names, the case misses the 100 ms bound, or the case watchdog fails it (F68, F73). Where the bios is a file, it is one that commit 0 adds under `docs/port-1.21.1/artifacts/s6a/bios/` (§8.2), and `machine_test.c` uses its exact text, because the line numbers below follow from it. The case watchdog of `unpack_coll`, `soft_unpack` and `i21_break_unpack` is 60 s: their setup rehashes 65,536 colliding keys (F79).
  - `max_long` (`math.max`'s poll):

    ```lua
    local s = string.rep('1', 1000000)
    local gated = false
    local function f(n, ...)
      if n == 0 then
        if not gated then gated = true t.gate() end
        return math.max(...)
      end
      return f(n - 1, s, ...)
    end
    while true do pcall(f, 29000) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE: at most 30 hook calls, because the count hook also runs while the tail calls build the arguments. `min_long`: the same bios with `math.min`, HARD.
  - `char_long` (`string.char`'s poll):

    ```lua
    local s = '1' .. string.rep('0', 1000000) .. 'e-1000000'
    local args = {}
    for i = 1, 7990 do args[i] = s end
    t.gate()
    while true do pcall(string.char, unpack(args)) end
    ```

    HARD 100 ms after the gate, and in a second run CLOSE.
  - `concat_maxdbl` (`table.concat`'s poll, F68):

    ```lua
    local x = {} for i = 1, 2000000 do x[i] = 1.7976931348623157e308 end
    t.gate()
    local s = table.concat(x)
    error('done ' .. #s, 0)
    ```

    HARD 100 ms after the gate, and in a second run CLOSE.
  - `concat_jit` (`table.concat` is not compiled): the file `bios/jit_concat_100.lua`, a function of 100 `table.concat` calls that compiles before its table grows to 1,048,576 copies of `1/3`. HARD 100 ms after the gate. Without the recorder change, one run of the trace makes all 100 calls (F68).
  - `insert_sparse` (`table.insert`'s poll):

    ```lua
    local A, H, M = 4096, 2100, 17
    local parts = {}
    for i = 1, H do parts[i] = 'k' .. i .. '=true,' end
    local tab = load('return {' .. string.rep('true,', A) .. table.concat(parts) .. '}')()
    for i = 1, H do tab['k' .. i] = nil end
    local b = A + 1
    for j = 0, M do tab[b * 2^j] = true end
    t.report(#tab)
    t.gate()
    table.insert(tab, 1, true)
    while true do end
    ```

    `t.report(537001984)`, the border `#tab`. HARD 100 ms after the gate, and in a second run CLOSE.
  - `unpack_coll` (`unpack`'s poll): the file `bios/soft_unpack.lua`, `unpack(tt, 1, 7990)` over 65,536 number keys that share one hash chain. CLOSE 50 ms after the gate, and in a second run HARD.
  - `cat_unpack` (`lj_meta_cat`'s poll): the file `bios/cat_unpack_coll_4096.lua`, one concatenation of 198 operands whose `__concat` is `unpack`, over a table that holds a chain of 4,096 colliding number keys. HARD 1 ms after the gate, and in a second run CLOSE 100 ms after it.
  - `set_scan` (`max_expand`'s poll per char of a set): the file `bios/class_u29_hard.lua`. SOFT 50 ms after the first gate, which a `pcall` catches, then HARD 100 ms after the second gate; in a second run CLOSE in place of the HARD. ABORTED within 100 ms of the HARD or CLOSE, 2 hook calls.
  - `fmt_concat` (the poll of `table.concat` as `string.format`'s callee, F71):

    ```lua
    local o = setmetatable({}, {__tostring = table.concat})
    for i = 1, 2097152 do o[i] = 1e308 end
    t.gate()
    local ok, e = pcall(string.format, '%s%s', o, o)
    error(tostring(ok) .. '|' .. tostring(e and #e), 0)
    ```

    HARD 100 ms after the gate.
  - SOFT 50 ms after the gate (`soft_max` to `soft_unpack` check §2.2's planned deviation for a polled call, and `soft_cat_top` its planned deviation for a concatenation (F77); `soft_cat_fn` checks F76 and gives Cobalt's text):
    - `soft_max`:

      ```lua
      local s = string.rep('1', 100000)
      local args = {}
      for i = 1, 7990 do args[i] = s end
      t.gate()
      local ok, e = pcall(math.max, unpack(args))
      t.report(1)
      error('after pcall: ' .. tostring(ok) .. '|' .. tostring(e):sub(1, 60), 0)
      ```

      First line `after pcall: false|bios.lua:5: Too long without yielding`, and `t.report(1)`.
    - `soft_char`: the same bios with `local s = string.rep('0', 100000) .. '65'` on line 1 and `string.char` in place of `math.max`: `after pcall: false|bios.lua:5: …`.
    - `soft_concat`:

      ```lua
      local args = {}
      for i = 1, 40000 do args[i] = 1.7976931348623157e308 end
      local x = 0
      t.gate()
      local ok, e = pcall(table.concat, args, ',')
      t.report(1)
      error('after pcall: ' .. tostring(ok) .. '|' .. tostring(e):sub(1, 60), 0)
      ```

      `after pcall: false|bios.lua:5: …`.
    - `soft_insert`: the first seven lines of `insert_sparse` with `M = 12`, then `t.gate()`, then `local ok, e = pcall(table.insert, tab, 1, true)` on line 9, then `soft_max`'s last two lines: `after pcall: false|bios.lua:9: …`.
    - `soft_unpack` (the file `bios/soft_unpack.lua`): `after pcall: false|bios.lua:51: …`.
    - `soft_cat_top` (the file `bios/soft_cat_top.lua`: a concatenation of 198 operands on line 6, at the top level, with `__concat = table.maxn` over 4,194,304 slots): ERROR, first line `bios.lua:6: Too long without yielding`, then `stack traceback:`; no `t.report`. Cobalt gives `bios.lua:7:`. Without the saved PC of §4.12, the first line has no position (F76).
    - `soft_cat_fn` (the file `bios/soft_cat_fn.lua`: the concatenation of `soft_cat.lua`, 194 operands, in a function on line 6, and `pcall(f)` on line 9): `after pcall: false|bios.lua:6: …`, which is also Cobalt's text. Without the saved PC: `bios.lua:9:` (F76).
  - CLOSE 50 ms after the gate in the file `bios/soft_cat.lua` (a concatenation of 194 operands inside `pcall(function() … end)`), and HARD 50 ms after the gate in `soft_char`'s bios: ABORTED within 100 ms, 2 hook calls.
  - **I21 and the new buffer sites (F75).**
    - `concat_soft_normal` (I21 at `table.concat`'s poll):

      ```lua
      local N = 7990
      local args = {}
      for i = 1, N do args[i] = 1.7976931348623157e308 end
      local want = table.concat(args, ',')
      t.gate()
      local ok, e = pcall(table.concat, args, ',')
      local s = table.concat(args, ',')
      t.report((not ok and s == want) and 1 or 2)
      error("done", 0)
      ```

      SOFT 50 ms and 100 ms after the gate: ERROR, first line `done`, `t.report(1)`, 2 hook calls. With `cm_test_i21break(m, 1)`, the same bios gives `t.report(2)`, with no crash and no sanitizer report: the output is corrupted, memory-safely.
    - `i21_break_char`: `cm_test_i21break(m, 1)`, and this bios:

      ```lua
      local s = string.rep('0', 100000) .. '65'
      local N = 7990
      local args = {}
      for i = 1, N do args[i] = s end
      local want = string.rep('A', N)
      t.gate()
      local ok, e = pcall(string.char, unpack(args))
      local r = string.char(unpack(args))
      t.report((not ok and r == want) and 1 or 2)
      error("done", 0)
      ```

      SOFT 50 ms and 100 ms after the gate: ERROR, first line `done`, `t.report(1)`, no crash and no sanitizer report. `string.char` takes its buffer after its conversions (I22).
    - `i21_break_unpack`: `cm_test_i21break(m, 2)`, and the file `bios/i21_break_unpack.lua`: the 65,536 colliding number keys of `soft_unpack.lua` in `tt`, then these lines:

      ```lua
      local fmt = string.rep('%s,', 7990)
      local ok = pcall(function() t.req(1) while true do end end)
      t.gate()
      local s = string.format(fmt, unpack(tt, 1, 7990))
      t.report(ok and 2 or 1)
      error("done", 0)
      ```

      `t.req(1)` uses up the unit's soft abort inside the first `pcall`. From the gate on, a second thread calls `cm_request(m, CM_RQ_SOFT)` every 500 µs until `cm_resume` returns, so `cm_hook` runs at the next poll each time, with nothing to do, and runs a full GC before it returns. Expected: ERROR, first line `done`, `t.report(1)`, no crash and no sanitizer report. The case checks no hook count: the hook runs once for `t.req(1)`, then at most once per request. `unpack` runs long enough that the requests land in its polls, also when the first one comes up to 1 ms after the gate, so the re-check runs (I22, F75). The case cannot fail without the re-check, because a write past the stack stays silent in Tier 0 (below). The evidence for the re-check is `fpbuf`'s mode 2 (F75). The case does not check the output of `format`: the mode breaks I21.
    - **What Tier 0 sees at these sites.** Tier 0's sanitizers cover `machine.c` and `machine_test.c` only (`machine-test.sh:100-112`). The machine allocates through LuaJIT's own allocator (`luaL_newstate`), so ASan sees no block bounds inside the Lua heap, and a write past the Lua stack stays silent. A memory error inside LuaJIT therefore shows in Tier 0 only as a crash or as a wrong report value. The memory-safety evidence for I22 is F75 and review check A23.

**Item 14 (requests under load), new.**
- 2,000 soft-abort units against a compiled loop: `while true do local ok, e = pcall(function() t.gate() while true do end end) coroutine.yield(e) end`, each request 0–2 ms after the unit's gate, `cm_request(0)` between units. Every unit YIELDs; a lost request would hang. The gate sits inside the `pcall`: a SOFT sent at the start of the resume can reach the unit's first bytecode, outside the `pcall`, and end the unit with ERROR (F41).
- 300 machines, HARD 0–3 ms after a random start, some before `cm_resume`: every one ABORTED.
- **Racing requests, SOFT only.** One long-lived machine runs `while true do pcall(function() t.gate() while true do local x = 0 while x < 1e5 do x = x + 1 end coroutine.yield() end end) end`. The yield sits inside the `pcall`, so a SOFT is caught wherever it lands, also at a unit's first bytecode. After the first gate, a thread calls `cm_request` with random bits from {0, SOFT} in a tight loop while the owner runs the units. That races the compare-and-swap, the fence and `luaJIT_interrupt` against the hook. Every unit YIELDs; at least 1,000 YIELDs; any other result (INTERNAL included) fails.
- **Racing requests, all bits.** 300 units, each on a fresh machine with the same bios and a fresh requester thread that starts after the gate and sends random bits from 0 to 7 in a tight loop. After the unit, the requester stops and is joined, and only then does `cm_free` run: the contract forbids an overlap with `cm_free` (I15), so Tier 0 does not test one. Every result is YIELD or ABORTED; any other result fails.

**Item 15 (TSan), a separate harness** (`docs/port-1.21.1/artifacts/s6a/tsan_interrupt.c` and its script, as S1 did with `artifacts/s1-fixes/tsan_race.c` and `ubuntu-tsan2.sh`).
- `machine.c` under `-fsanitize=thread`, linked with the uninstrumented `libluajit.a`, because Tier 0 as a whole stops under TSan (`reports/s1-fixes.md:60`).
- The same two rules as item 14's racing requests: a long-lived machine with requests from {0, SOFT}, at least 2,000 YIELDs; then 300 units on fresh machines with all bits, the requester joined before each `cm_free`. Any INTERNAL fails.
- Pass: no data race report on a field of `cm_machine`. gcc prints `-Wtsan` for the two `__atomic_thread_fence` calls. TSan models neither them nor the VM's accesses to `intr` inside the uninstrumented library, so the harness checks races on `cm_machine`'s fields only, not F42's ordering (F64).

The new hooks are named `cm_test_*` and stand under `#ifdef CCLJ_TEST`; the lint keeps them out of release builds (`lint-natives.sh:267-290`).

### 6.2 Tier 1 (`BridgeProbe`; natives jobs, mod job, Windows job, local)

The S6a items continue S2's numbering (items 10–17).

18. **ABI.** `nAbi() == 4 == NativeMachine.ABI`; `ST_ABORTED == 6`. `ensureLoaded` linked `nInterrupt`.
19. **Hard abort from another thread.** `resume(null)` of `while true do end` on `bridge-worker`; `interrupt(RQ_HARD)` from `bridge-intr` 50 ms later: `ST_ABORTED`, message `Too long without yielding`, not `closedWhileRunning`, `live()` back. The measured time is printed.
20. **Soft abort.** `interrupt(RQ_SOFT)` on `while true do end`: `ST_ERROR`, first line `bios.lua:1: Too long without yielding`, second line `stack traceback:`.
21. **Clear.** On an idle machine, `interrupt(RQ_SOFT)` then `interrupt(0)`: the next resume of a bounded loop and a yield gives `ST_YIELD`.
22. **At entry.** On an idle machine, `interrupt(RQ_HARD)`: the next `resume` gives `ST_ABORTED`, and the host function `n` of the bios is not called.
23. **`close()` while a runaway loop runs.** `close()` from `bridge-closer` returns at once; the resume gives `ST_ABORTED` with `closedWhileRunning`; the worker frees it.
24. **After the end.** `interrupt` after `close()` of an idle machine, and after an outcome that freed it: no native call, no throw.
25. **Race.** 300 rounds: `resume` of `for i = 1, 200 do t.n() end coroutine.yield()` against `close()` after a seeded 0–150 µs, while two threads call `interrupt` with random bits. Every round ends one of these ways: `IllegalStateException` (closed before), `ST_YIELD` (after), `ST_ABORTED` without `closedWhileRunning` (a HARD from the interrupt threads, during the resume or pending at entry), `ST_ABORTED` with `closedWhileRunning`, `ST_YIELD` with `closedWhileRunning`, or `ST_ERROR` with a soft-abort first line. The count of each is printed. One free per round, `live()` unchanged.
26. **Changed checks.** `BridgeProbe.java:812-817` (`close()` inside an upcall) and `:853-857` (`close()` while the host blocks) now require `ST_ABORTED` with `closedWhileRunning`, in place of `ST_YIELD`; `:812-817` also requires that `t.n()` was not called. These are the only Java-tier proof that a `close()` during a host call stops Lua at the next bytecode. `:934-944` (`close()` racing `resume`) counts `ST_ABORTED` or `ST_YIELD` with `closedWhileRunning` as "during".
27. **A host-function `load` reader** (F56, I18). `BridgeProbe` gains a host function `ws` that returns `" "`. `resume(null)` of `local f, e = load(t.ws)\nt.n()\nwhile true do end` on `bridge-worker`; `interrupt(RQ_HARD)` from `bridge-intr` 50 ms later: `ST_ABORTED`, not `closedWhileRunning`, within 100 ms of the request, and `t.n()` not called. The same with `close()` from `bridge-closer`: `ST_ABORTED` with `closedWhileRunning`.

### 6.3 Tier 2 (`MachineSpecs`, Option A)

**Harness changes.**
- `SpecTimeout extends ManagedTimeoutState`: `shouldPause()` is false; `silentHard()` sets `softAbort` and `hardAbort` without calling the listeners (F18).
- `Env.event` calls `timeout.reset()` after each `handleEvent`, as `CT:792-793` does. The S1 and S2 scenarios do not change: the listener then sends `0`, which does nothing.
- `SpecAPI` gains `timeout` (set in `Env`), `gates` (an `AtomicInteger`), and `gate()`, `soft()` (`setRemainingTime(-1); refresh()`), `hard()` (`hardAbort()`), `silentHard()`.
- A trigger helper runs an action on `spec-trigger` a delay after the k-th `t.gate()` (50 ms unless the scenario gives another: 20 ms for scenarios 68 and 68b, whose parse ends soon after the gate (E-S6.3), and for scenario 72), and optionally a second action 50 ms after `marks` reaches k2. It can also run an action a fixed delay after the step starts (scenario 61m). Within 1.5 s of `startTimer`, `soft` sets SOFT only (F44).
- `Env` can run an action on its timeout before it constructs the machine (scenario 71).
- Every expectation below is the first line of the step, or terminal line 0 where the bios writes it. The sources of both columns are in the evidence file: E-S6.3, and the entries of the facts that the scenarios check.

`S` stands for `local s = string.rep("a", 1e4)\n`, and `P` for `".-.-.-.-b$"`.

| # | Name | Bios; trigger | Expected (LuaJIT) | vs Cobalt |
|---|---|---|---|---|
| 51 | `soft_loop` | `t.gate()\nwhile true do end`; SOFT | `error` `bios.lua:2: Too long without yielding`, line 2 `stack traceback:`; 1 WARN `Top level coroutine errored` | none |
| 52 | `soft_in_host_call` | `t.soft()\nlocal x = 1\nerror("not raised", 0)` | `error` `bios.lua:2: Too long without yielding` | none |
| 53 | `soft_once` | `local function spin() while true do end end\nt.gate()\nlocal ok, e = pcall(spin)\nterm.write(tostring(ok) .. "\|" .. e)\nt.mark()\npcall(spin)\nerror("not stopped", 0)`; SOFT, then HARD after `t.mark()` | `TIMEOUT`; line 0 `false\|bios.lua:1: Too long without yielding` | none |
| 54 | `soft_per_unit` | `local n = 0\nwhile true do\n  local ok, e = pcall(function() t.gate() while true do end end)\n  n = n + 1\n  term.setCursorPos(1, 1) term.write(n .. "\|" .. e)\n  coroutine.yield()\nend`; three steps, SOFT after gate 1, 2, 3 | `OK`, `OK`, `OK`; line 0 `3\|bios.lua:3: Too long without yielding` | none |
| 55a | `soft_find` (P2) | `S` `t.gate()\nlocal ok, e = pcall(string.find, s, P)\nerror(tostring(ok) .. "\|" .. e, 0)`; SOFT | `false\|bios.lua:3: Too long without yielding` | none (D38) |
| 55b | `soft_match` | as 55a with `string.match` | `false\|bios.lua:3: …` | none |
| 55c | `soft_gmatch` | `S` `t.gate()\nlocal ok, e = pcall(function()\n  for x in s:gmatch(P) do end\nend)\nerror(…)`; SOFT | `false\|bios.lua:4: …` | none |
| 55d | `soft_find_uncaught` | `S` `t.gate()\nstring.find(s, P)`; SOFT | `bios.lua:3: Too long without yielding`, line 2 `stack traceback:` | none |
| 55e | `soft_sort_comparator` | `t.gate()\nlocal ok, e = pcall(table.sort, {3, 2, 1}, function(a, b)\n  while true do end\nend)\nerror(…)`; SOFT | `false\|bios.lua:3: …` | none |
| 55f | `soft_builtin` | `local t2 = {} for i = 1, 3e5 do t2[i] = i end\nt.gate()\nlocal ok, e = pcall(function()\n  while true do table.remove(t2, 1) t2[#t2 + 1] = 0 end\nend)\nerror(…)`; SOFT | `false\|bios.lua:4: …` | none |
| 55g | `soft_coroutine` | `local co = coroutine.create(function()\n  while true do end\nend)\nt.gate()\nlocal ok, e = coroutine.resume(co)\nerror(tostring(ok) .. "\|" .. e .. "\|" .. coroutine.status(co), 0)`; SOFT | `false\|bios.lua:2: Too long without yielding\|dead` | none |
| 55h | `soft_format_tostring` | `t.gate()\nlocal o = setmetatable({}, {__tostring = function()\n  while true do end\nend})\nlocal ok, e = pcall(string.format, "%s", o)\nerror(tostring(ok) .. "\|" .. tostring(e), 0)`; SOFT | `false\|bios.lua:3: Too long without yielding` | none |
| 56 | `soft_xpcall` (LuaJIT only) | `t.gate()\nlocal ok, e = xpcall(function()\n  while true do end\nend, function(m) return "H:" .. m end)\nerror(tostring(ok) .. "\|" .. e, 0)`; SOFT | `false\|bios.lua:3: Too long without yielding` | planned deviation: `false\|H:bios.lua:3: …` |
| 57 | `soft_xpcall_handler_loops` (LuaJIT only) | `t.gate()\nlocal ok, e = xpcall(function() error("boom") end, function(m)\n  while true do end\nend)\nerror(tostring(ok) .. "\|" .. tostring(e), 0)`; SOFT | `false\|bios.lua:3: Too long without yielding` | planned deviation: `false\|error in error handling` |
| 58 | `soft_idle` | `coroutine.yield()\nt.mark()\nerror("ran", 0)`; step 1, then SOFT while idle, then step 2 | `OK`; `error` `bios.lua:2: Too long without yielding`; marks 0 | none |
| 59 | `soft_cleared` | as 58; SOFT, then `reset()`, then step 2 | `OK`; `error` `ran`; marks 1 | none |
| 60 | `soft_load_reader` (D39) | `t.gate()\nlocal f, e = load(function()\n  while true do end\nend)\nterm.write(tostring(f) .. "\|" .. tostring(e))\nt.mark()\nwhile true do end`; SOFT, then HARD after `t.mark()` | `TIMEOUT`; line 0 `nil\|bios.lua:3: Too long without yielding` | none |
| 61a–k | `hard_*` | Each after `t.gate()`, HARD: (a) `while true do end`; (b) `while true do pcall(function() while true do end end) end`; (c) a looping `xpcall` body and handler; (d) a handler looping after `error("x")`; (e) three nested coroutines; (f) `S` and `pcall(string.find, s, P)` in a loop; (g) a compiled parent calling a `wrap` function that yields 2·10⁵ times, then loops; (h) `pcall(string.gsub, ("a"):rep(3e6), "a", w)` with a looping `wrap` function; (i) `table.sort` of 2·10⁵ numbers with a looping `wrap` comparator; (j) `while true do load(function() while true do end end) end` (D39); (k) `local o = setmetatable({}, {__tostring = function() while true do end end})\nwhile true do pcall(string.format, "%s", o) end` | `TIMEOUT` each | none |
| 61l | `hard_load_labels` (D48) | the bios of 13n's `labels_multi` (8 functions of 65,000 labels, 9.3 MB, built in the bios; `t.gate()` before `load(s)`); HARD | `TIMEOUT`; marks 0. Without D48 the step trips the 10 s watchdog (F57). | none |
| 61m | `hard_stack_window` (D47; LuaJIT only) | `local K = 5\nlocal max, target = 0, math.huge\nlocal function g() while true do end end\nlocal function f(n)\n  max = n\n  if n >= target then\n    while true do pcall(g) end\n  end\n  f(n + 1)\nend\npcall(f, 1)\ntarget = max - K\nlocal ok, e = pcall(f, 1)\nt.mark()\nerror(tostring(e), 0)` (13m's window bios with K = 5, and `t.mark()` in place of `t.report(max)`): the loop at `max - 5` makes no host call; HARD 500 ms after the step starts | `TIMEOUT`; marks 0. Without D47 the step hangs and trips the watchdog, with I18 too. | not compared: the window is LuaJIT's stack layout, and Cobalt's stack limit differs |
| 62 | `hard_in_host_call` | `t.hard()\nt.mark()\nerror("not stopped", 0)` | `TIMEOUT`; marks 0 | none |
| 62b | `hard_sort_wrap_host` (I18) | `local w = coroutine.wrap(function()\n  while true do t.mark(t.hard()) end\nend)\nlocal x = {} for i = 1, 100 do x[i] = i end\npcall(table.sort, x, w)\nerror("not stopped", 0)` | `TIMEOUT`; marks 0. Without the bios-only yield and without I18: marks 1 (`sort` resumes `w`, and the re-run CALL reaches `t.mark`, F55). | none |
| 63 | `hard_at_entry` | `coroutine.yield("want")\nt.mark()\nerror("ran", 0)`; step 1; `hardAbort()` while idle; step `("want")` | `OK`; `TIMEOUT`; marks 0 | none |
| 64 | `hard_at_entry_filtered` | as 63; `hardAbort()`; step `("other")`; then (after `Env.event`'s `reset()`) step `("want")` | `OK`; `OK` (filtered, no native call); `error` `ran`; marks 1 | none |
| 65 | `hard_after_yield` (D40) | `t.silentHard()\ncoroutine.yield()\nt.mark()`; two steps | `TIMEOUT`; then `throws` `IllegalStateException: Machine has been closed` | none |
| 65b | `hard_after_return` (D40) | `t.silentHard()` (the chunk then returns); one step | `TIMEOUT` (without D40: `GENERIC_ERROR`) | none |
| 66 | `close_runaway` | `t.gate()\nwhile true do end`; `m.close()` on `spec-close` | `TIMEOUT`; `close()` returns at once, and the step returns within 100 ms of it; `live()` and `leaked()` unchanged | none |
| 67 | `print_state` (LuaJIT only, D41) | `t.block()`; from the test thread, `printExecutionState` while it blocks, then `hardAbort()`, then again; then release | before: `CCLuaJIT machine: running; no abort requested`; after: starts `CCLuaJIT machine: running; abort requested (soft, hard)`; then `TIMEOUT` | Cobalt prints nothing; not compared |
| 68 | `soft_load_string` (D48) | `local src = string.rep("x = 1 ", 2e6)\nt.gate()\nlocal ok, f = pcall(load, src)\nerror(tostring(ok) .. "\|" .. tostring(f), 0)`; SOFT 20 ms after the gate | `error` `false\|bios.lua:3: Too long without yielding`, line 2 `stack traceback:` | none |
| 68b | `soft_load_reader_one` (D48; LuaJIT only) | `local src = string.rep("x = 1 ", 2e6)\nlocal done = false\nlocal function rd()\n  if done then return nil end\n  done = true\n  return src\nend\nt.gate()\nlocal f, e = load(rd)\nerror(tostring(f) .. "\|" .. tostring(e), 0)`; SOFT 20 ms after the gate | `error` `nil\|bios.lua:9: Too long without yielding` | planned deviation: `nil\|bios.lua:4: …` |
| 69 | `soft_sort_default` (LuaJIT only) | `local t2 = {} for i = 1, 1e6 do t2[i] = (i * 7919) % 1e6 end\nt.gate()\nlocal ok, e = pcall(table.sort, t2)\nerror(tostring(ok) .. "\|" .. tostring(e), 0)`; SOFT | `error` `false\|bios.lua:3: Too long without yielding` | planned deviation: `bios.lua:4: Too long without yielding` |
| 70 | `soft_wrap_uncaught` (LuaJIT only) | `t.gate()\nlocal w = coroutine.wrap(function()\n  while true do end\nend)\nw()\n`; SOFT | `error` `bios.lua:5: bios.lua:3: Too long without yielding` | planned deviation: `bios.lua:3: …` |
| 71 | `hard_before_create` | `t.mark()\nerror("ran", 0)`; `hardAbort()` on `Env`'s timeout before the machine is constructed; one step | `TIMEOUT`; marks 0. The listener runs inside `addListener` and sends SOFT\|HARD (I17); the entry check gives ABORTED. | none |
| 72 | `soft_find_tail` (LuaJIT only) | `local s = string.rep("a", 3e4)\nlocal ok, f = pcall(function()\n  t.gate()\n  return string.find(s, ".-.-.-.-b$")\nend)\nerror(tostring(ok) .. "\|" .. tostring(f), 0)`; SOFT 20 ms after the gate | `error` `false\|bios.lua:2: Too long without yielding` | planned deviation: `false\|bios.lua:4: …` |

- Scenario 19 (`close()` while `t.block()` blocks) keeps its expectation, `TIMEOUT`. With S6a, LuaJIT now ends it through the hook at the first bytecode after the host call.
- No differential scenario has an allow-list entry. The S1 entries (scenarios 7, 10, 12c, 12d, 13) stay.
- Each scenario keeps the 10 s watchdog (`MachineSpecs.java:1178`, `:1189`); without D39, scenario 60 would trip it (61j sends only HARD, and D49's re-raise ends it, §4.11 "Dependencies"), without D48 scenario 61l, and without D47 scenario 61m.

**Option B: P4 (D43).** Both run before B3, which closes the context.
- The `Recorder` gains the thread name of every `close()` and whether `handleEvent` was running at that moment (a counter around the delegate call).
- **B5 `p4_runaway`.** A new `Computer`; bios `while true do pcall(function() while true do end end) end`. Drive until a `TIMEOUT` is recorded and terminal line 1 is not blank (at most 20 s per drive, `MachineSpecs.java:1422-1430`). CC:T writes the screen only after `handleEvent` returns (`CE:552-556`), and B2 waits for its lines the same way. Expect:
  - result `TIMEOUT`;
  - terminal line 0 `Error running computer`, line 1 `Too long without yielding` (a prompt abort, F47).
  - Printed, not required: whether a `close()` came from a `ComputerCraft-Computer-Monitor-*` thread, and whether it came during `handleEvent`. The worker's `shutdown()` may close the machine and null `ComputerExecutor.machine` before the Monitor's `abortWithTimeout` reads it (F63).
- **B6 `p4_close_during_event`.** A new `Computer` with an extra API `p4` (`Computer.addApi`, `Computer.java:184`) whose `waitClose()` returns once the recorder has seen a `close()`, or after 5 s. Bios `while true do pcall(function() while true do end end) p4.waitClose() end`. After the soft abort, the worker waits in `p4.waitClose()`; the Monitor's hard abort then calls `close()` while `handleEvent` runs. Drive as B5 does. Expect:
  - a `close()` from `ComputerCraft-Computer-Monitor-*` with `handleEvent` running;
  - result `TIMEOUT`; terminal line 1 `Too long without yielding`.
- **No worker-name check.** CC:T starts its second worker lazily, so a new name can appear with no abandonment (F63).
- **B3** becomes `ctx.close(2, SECONDS)` and must return `true`, which also shows that no worker was abandoned (F47).
- The Option B watchdog (`MachineSpecs.java:1273`) grows from 120 s to 180 s: seven drives of at most 20 s and 3 s in B3 (a 1 s shutdown loop and `ctx.close(2, SECONDS)`; 143 s), plus a margin. Its comment and the class doc (`:66-94`) say so. `common/build.gradle:330`'s comment says 180 s; the 5-minute task timeout (`:331`) stays.

### 6.4 Lines no test reaches (for the review)

- `cm_hook`'s `m == NULL` return, and `soft_raise`'s fallback when no Lua frame exists.
- `load_body` step 7b failing (`luaL_ref` without memory gives a load ERROR, as every step does), and `resume_body`'s `st == LUAJIT_ERRABORT` test with `aborting` 0 (every caller of `luaJIT_abort` sets `aborting` first).
- D49's `err_abortframe` branches for an FFI callback frame and for `FRAME_PCALLH` (FFI is off; CCLuaJIT installs no Lua hook), and its stop at the base of a lua_cpcall-type C frame (`ctop`): no C frame with a negative nres holds a pcall frame. Also a status-7 throw with a trace frame on the C stack (§4.11).
- `LuaJITMachine`'s constructor cleanup when `addListener` throws, and the listener's `catch (Throwable)`.
- `NativeLibrary`'s failure to link `nInterrupt` (it would need a library built without it).
- D50's format poll when `buffer:putf` calls `lj_strfmt_putarg` (`lib_buffer.c:155`): the curated state never loads `string.buffer` (§4.12 "Not covered").
- D50's poll in `lj_meta_cat` for a call from `lua_concat` (`fromc`): the curated state's `lua_concat` gets only strings and numbers (F71). The re-check of `unpack`'s stack room with `cm_hook` as the hook: only a hook that runs the GC needs it, and only 13s `i21_break_unpack` reaches it, through `cm_test_i21break`; no case fails without it (§6.1).
- D47: a request at the stack limit when no frame up to the bios top has room under an exhausted cap (ERROR `not enough memory`, F53). A request within 21 slots of the limit while the stack already has the headroom size, with no `pcall` below it (ERROR `stack overflow`, §4.9). The shrink after a normal hook return raising `not enough memory` (only when the system itself is out of memory). A resume after a hook yield in the window (CCLuaJIT never resumes after ABORTED).

### 6.5 The lock stress test (`LockStress`, D44)

A plain main program in the `headless` test package (it needs CC:T), run by a new JavaExec task `lockStress` through `configureHeadless` (`common/build.gradle:198-224`), so the JNI scan applies. `-PstressSeconds` sets the duration (default 60); the task timeout is that plus 120 s. The task sets `systemProperty('org.slf4j.simpleLogger.log.io.github.mindbound.cclj.computer.LuaJITMachine', 'error')`: most machines end with an uncaught soft abort, and each one would log a WARN with its traceback into the Gradle console and the uploaded scan log (`common/build.gradle:146-195`, `build.yml:483`, `:538`). The outcome counts come from the `handleEvent` results, not from the log.

**Threads** (one "computer": one `SpecTimeout` for every machine, as CC:T keeps one per computer):
- **`stress-worker`.** Loops until the end time:
  1. Creates a `LuaJITMachine` (its listener is registered) and publishes it in a volatile field.
  2. Repeats units: `startTimer(TIMEOUT)`, `setRemainingTime(TIMEOUT)`, `handleEvent(null, null)`; then, under a `ReentrantLock` that stands for `computerLock`, `reset()`. The bios alternates a bounded loop and a yield, and every third unit runs `while true do end`.
  3. Leaves the machine at the first result that is not `OK`, or at an `IllegalStateException` (closed), and closes it.
- **`stress-monitor`.** Every 1 ms: `setRemainingTime(-1); refresh()`; every 5th tick `reset()` (as `workerFinished` does); every 97th tick `hardAbort()`; every 50th tick `printExecutionState` on the current machine. It counts its ticks and the longest gap between two.
- **`stress-close-0` … `stress-close-3`.** Each waits a random 0–2 ms, then calls `close()` on the current machine, again and again.
- **`stress-watchdog`.** Every second, checks that the monitor's tick count and the worker's unit count grew in the last 5 s; if not, prints every thread's stack and halts with exit code 2.

**Pass:**
- no watchdog halt (no deadlock; the Monitor keeps ticking, DESIGN.md:106);
- every `handleEvent` result is `OK`, `TIMEOUT`, an `error` whose first line ends with `Too long without yielding`, or `IllegalStateException: Machine has been closed`; anything else fails;
- at least one of each of these four outcomes, and at least 100 machines;
- every stress thread runs inside a `catch (Throwable)` that records the throwable, and any recorded throwable fails the run;
- at the end, each `stress-close-*` thread has made at least one `close()` call per second of the run, and every stress thread was alive until it was stopped and joined (the watchdog sees only the monitor and the worker);
- at the end: `NativeMachine.live() == 0 && leaked() == 0`;
- zero JNI scan hits, exit 0.

It prints the counts, the machines, and the longest monitor gap.

---

## 7. Decisions (recommended default first)

D16–D21 may be reopened at the start of their slice (M1.md:1126). D17 is reopened by D44.

**Taken on 2026-12-14:** the recommended default in every row.

| # | Decision | Recommended default | Alternative |
|---|---|---|---|
| D36 | What a request means | **The listener mirrors the flags.** The listener sends SOFT and HARD as `TimeoutState` shows them now; they replace the previous bits, and `reset()` sends 0, which clears them. `close()` while running adds CLOSE, which nothing clears. This is Cobalt's live reading of the flags (F43, F48): a HARD that CC:T resets before the next unit does nothing. Scenarios 63, 64 and Tier 0 13c, 13h test it. | (a) **OR-only bits** (the row): a stale SOFT kills the next unit at once, and a HARD set while idle and then reset still aborts the next unit, where Cobalt runs it (scenario 64 would need an allow-list entry).<br>(b) OR-only, with C clearing SOFT at each `cm_resume`: HARD stays sticky, as in (a). |
| D37 | "Once per work unit" | A C latch `soft_done`, written only on the VM thread: the hook sets it when it raises, and `cm_resume` clears it. One `cm_resume` is one work unit (F32), so this matches Cobalt whenever CC:T calls `reset()` between units, which it always does (`CT:792-793`). | Cobalt's own rule: the latch clears when a request without SOFT arrives (`CLM:117`). Exact even without `reset()`, but the latch becomes shared: a bit in `intr_req` and a compare-and-swap in the hook. |
| D38 | The position in the soft-abort text | **The innermost Lua frame** (`soft_raise`, §4.2): `bios.lua:N:` also inside `string.find`/`match`/`gmatch`/`gsub`, a `sort` comparator, a builtin and a `load` reader. It equals Cobalt's text in every shape probed (F45), so those scenarios are differential with no allow-list entry. The other shapes are planned deviations (F58–F61, F70, F77; §2.2). `timeout_spec` passes with it (mcfly strips the position). PLAN.md:151 (P2) and DESIGN.md:112 change: "the message is Cobalt's; `timeout_spec` strips the position". | `luaL_where(L, 0)` (the row): `Too long without yielding` with no position inside a C function or a builtin. `timeout_spec` passes too. Scenarios 55a–55f become LuaJIT-only planned deviations. |
| D39 | A hook error in a `load` reader leaves hooks off (F40) | **Patch 02 gains a `lj_load.c` hunk:** `lua_loadx` restores the hook state after an error, as `lua_cpcall` does (§4.5). LuaJIT is rebuilt; the harnesses run again. The fix is probed (F40). | (a) A new patch file: needs a number and a change to `build-patched-luajit.sh`.<br>(b) Remove `load` with a function argument until S4's prebios drains readers in Lua: changes what programs see.<br>(c) Accept it until S4: `while true do load(function() while true do end end) end` then wedges a worker until CC:T abandons it, which is exactly what P4 forbids. |
| D40 | A hard abort that comes after the last hook run | **Check in Java, as Cobalt does (`CLM:137`):** after `ST_YIELD` or `ST_RETURNED`, `timeout.isHardAborted()` (volatile) gives `TIMEOUT`, and closes the machine. Scenarios 65 (YIELD) and 65b (RETURNED) test it. | No check: such a YIELD gives `OK`; CC:T's `abortWithTimeout` closes the machine anyway, and the computer stops. |
| D41 | `printExecutionState` | **Java only:** `CCLuaJIT machine: <idle\|running\|closed>; abort requested (<bits>) <n> ms ago` or `; no abort requested`. No native call, so the lock keeps its one exception. CC:T calls it only for a worker stuck 1.5 s after a hard abort, when the hook cannot run, and its log line already holds the worker's Java stack (`CT:653-684`). | (a) The row: the hook writes the last `chunk:line`, and Java reads it with a second native call under the lock (a seqlock). The position is stale in compiled code (F50) and costs `lua_getinfo` on every hook run.<br>(b) Nothing, as Cobalt. |
| D42 | The hook count | **10⁴** (the row, DESIGN.md:109). The count bounds only the regular hook runs; a request sets the count to 1. At 10⁴ the interpreted cost is that of any count, and large loop bodies still compile (F50). | 10⁵: the same cost; a lost `hookcount` hint (F35) waits up to 10⁵ bytecodes. 10³: large loop bodies stop compiling (F50). |
| D43 | P4's wording and tests | **Two Option B cases with CC:T's real 7 s budget** (§6.3): B5 (a loop that catches SOFT reaches HARD: `TIMEOUT` and the screen lines; whether a `close()` came from `ComputerCraft-Computer-Monitor-*` is printed, not required, F63) and B6 (a host call keeps the worker inside `handleEvent` until the Monitor's `close()`, which B6 requires). PLAN.md:153 becomes: "headless: a bios that catches the soft abort, `while true do pcall(function() while true do end end) end`, reaches the hard abort; `close()` comes from a `ComputerCraft-Computer-Monitor-*` thread while `handleEvent` is running (B6); the result is `TIMEOUT` and the screen shows `Too long without yielding`; the JVM survives, and `ctx.close(2, SECONDS)` returns true, so no worker was abandoned. Plus the lock stress test (DESIGN §3.1)." | (a) A scheduler that clamps the budget to 300 ms, wrapping the real `ComputerThread` (E-S7): the same Monitor code, shorter runs, but a timeline CC:T never uses.<br>(b) B5 only: "while `handleEvent` is running" is printed, not checked. |
| D44 | The lock stress test: where, and the 10-minute run | **A separate `lockStress` task (§6.5), 60 s in the `mod` and `headless-windows-x86_64` jobs** (`build.yml:465`, `:529`). The 10-minute run is an S6a gate item, once on Windows 11 and once on AlmaLinux 8. G2 (D17) then repeats the P4 test, the 60 s CI run included. | (a) D17 as written: the 10-minute run only before G2's sign-off.<br>(b) A `MachineSpecs` scenario: its 10 s watchdog (`MachineSpecs.java:1178`) and the 5-minute task timeout do not fit 10 minutes. |
| D45 | The LuaJIT crashes reachable from Lua: the trace-start OOM crash (F49) and the stack shrink under a live frame (F54) | **Fix both in S3**: F49 with P9 (the OOM slice); F54 with a margin in `lj_state_relimitstack` once the probe fix's side effects are checked (F54). Each as a LuaJIT patch hunk with a Tier 0 regression case. S6a's tests compile their loops before they exhaust the cap and stay clear of F54's recipe. Report both upstream. Nothing runs in game before S8. | (a) Fix both in S6a step 1, which rebuilds LuaJIT anyway (§8.2).<br>(b) Fix them now, before S6a, as their own commits. |
| D46 | Form of the S6a evidence and review | **As S2 (D33):** `reports/s6a-evidence.md` with the gate items, environments and library SHA-256 values, counts per tier, the stress and TSan results and the CI run; one `CCLJ_DEBUG=1` run of Tier 1 and Tier 2 on Windows and Alma 8. The review follows §8.4, whose lock-order and call-path text (§4.7, §4.8) stands in for a review guide. | A separate review guide with call tables, as S1 had (`reports/s1-review-guide.md`), because S6a is the concurrency review that the slice order was moved for (M1.md:1071). |
| D47 | A request at the Lua stack limit (F52) | **Patch 01 gives the count hook the error-handler headroom** (§4.9, F53). It serves every request at the stack limit (F53), and regular hooks raise no spurious `stack overflow`. Patch 07's poll gets the same fix (F52; §4.10 "Together"). No `machine.c` change, and the cap stays. Built in step 1 (§8.2). Cost: only inside the 21-slot window, and only on Windows (F53). | (a) **Re-arm only, no headroom** (E-S7): it allocates nothing and ends every HARD, but a SOFT in the window reaches the program as `stack overflow` and is raised after its `pcall`. Part of the scan and the stkov SOFT case then miss the D38 text (F52), and §2.2 needs a LuaJIT-only row and scenario for it. With D48, the parser's polls inherit the window (F52), and a request there makes `load(s)` of a valid chunk raise `stack overflow` (§4.10 "D48 needs D47").<br>(b) **Keep the headroom after a normal return** (no shrink): removes the Windows cost, but leaves the stack above the limit after every hook in the window, which is F54's precondition. Reconsider after F54 is fixed.<br>(c) **Let `cm_alloc` pass the headroom above the cap:** `cm_alloc` cannot tell a stack reallocation from other growth, and Lua code could use the overdraft meanwhile.<br>(d) **No LuaJIT change; rely on I18 and CC:T's re-sends:** I18 serves a request at the next host call, but the window cases that make no host call still hang with I18 (F53), and a SOFT is still lost. With D48, the consequence for `load(s)` is that of (a). |
| D48 | The lexer poll: in S6a or in M2 (F57) | **In S6a, as hunks of patch 07** (§4.10, F58). The prototype works, and it is cheap (F58). It lives in patch 07, not in a new file 11 (§4.10 "Where it lives"). It adds a planned deviation (§2.2, F58; scenario 68b). Needs D47 (§4.10 "D48 needs D47"). D49 extends the rethrow to the abort error. At close (step 7): DESIGN.md:67 (row 07: "interruptible C library loops: pattern matching, `table.sort`, the parser, the `tostring` and `pairs` fallbacks, `string.format`, `string.char`, `math.min`/`max`, `table.concat`, `table.insert`, `unpack` and `__concat` calls; linear-time plain `find`", D48, D50), :71 (row 11: "merged into 07 in S6a, D48"), :16 ("+09–11 planned" → "+09, 10 planned"), :115 (the parser polls too); PLAN.md:111 (P2: "Remaining: patch 11" goes, and the cap expectation is replaced by the measurement and D48), :15, :169, :194, :222 and :261 ("09–11" → "09, 10"). | (a) **Keep the poll in M2, as PLAN.md:111 says:** `labels_multi` keeps a worker so long after a hard abort that CC:T abandons it (F57), and §1.1's "no worker thread is lost" fails during an unpolled parse. §2.2 then needs the lexer row with F57's measurement and a LuaJIT-only scenario, and scenario 68 becomes LuaJIT-only, with F57's texts.<br>(b) **The review's minimal poll** (`lj_intr_poll` at the top of `lj_lex_next` only): `gola_fixup`'s loop stays unpolled, the old skip rule delays a HARD after a used-up SOFT, and without the rethrow a soft abort in `load(s)` becomes a failed load (`true\|nil`) (F58).<br>(c) **A new patch file 11:** `build-patched-luajit.sh` and `machine-test.sh` would skip it without a message, unless both change. |
| D49 | A hard abort on a stack that cannot yield (F65) | **An abort error in patch 01 that only the outermost `pcall` of each C frame catches** (§4.11, F66). In `machine.c`, the hook and `api_call`'s guard throw it (§4.2, I19). Each C frame that holds a `pcall` frame then costs at most two throws; a throw through C frames that hold none costs O(k²) in the search phase, with or without D49 (F66). The status is 7 (§4.11 "Why status 7"). Needs I18; its `load` lines extend D48's hunk; it does not need D39 or D47 (§4.11). Built in step 1 (§8.2). | (a) **Keep the raise** (`lua_error`, as the first revision of this spec had it): one raise per `pcall` frame. `cascadeS_120` (Tier 0 13q) and `cascadeM_120` then take longer than 1.5 s (F65). CC:T interrupts the worker at 1.5 s, so the computer shows `An internal error occurred`, and abandons it at 3 s; with the cap exhausted, the test machine already passes the 3 s abandonment (F65). §1.1 and §2.3 item 13 then say "after one raise per `pcall` frame on a stack that cannot yield" and cite F65. §2.2 gains a planned deviation: Cobalt stops at once (`HardAbortError`), and its limit on `pcall` nesting lets no differential scenario show the cost (F65). §9 gains a row, and 13q checks ABORTED and prints the time.<br>(b) **No Lua `pcall` frame catches it; only C frames do:** one throw per C frame, but the search phase of SEH and DWARF walks the frames again for each native frame, so the cost is quadratic in the C frames (E-S7). It also changes the personality routines (`lj_err_unwind_win`, `lj_err_unwind_dwarf`, and `lj_err_unwind_arm` for ARM EHABI).<br>(c) **Full Cobalt parity** (one throw passes coroutine boundaries too): needs the VM's `coroutine.resume` fast path (assembly) to re-throw. The re-armed hook already throws in the resumer at its next bytecode, one extra throw per coroutine.<br>(d) **The review's form** (status 6, in patch 02): 6 collides with `LUA_ERRFILE` and with `lj_err_mem`'s test. Patch 02 would depend on 01's header, and a second patch that edits `luajit_rolling.h` collides with 08's context.<br>(e) **An unpinned value** (`lua_pushliteral` in the hook) or an API that takes a C string: under an exhausted cap the push raises `not enough memory`, which every `pcall` frame catches in turn (F51). An interned string pushed with `lua_pushliteral` still runs `lj_gc_check` (F51).<br>(f) **No `coroutine.wrap` hunk:** `wrap` turns the abort into a Lua error with a position. The innermost `pcall` catches it, an `xpcall` handler runs Lua code during the abort, and `cascadeW_120` costs more throws (F66). |
| D50 | Loops that reach neither the count hook nor a poll (F67, F68, F70–F80) | **Polls in every C loop that the sweep found, and no skip, all in patch 07, in S6a (§4.12); the known gaps in S6b.** The sweep of every Lua-reachable C path lists the stretches (F73). §4.12's list puts a poll before each step of each C loop among them (F67, F70); `table.concat` is no longer compiled (F68), and the `__concat` poll passes the saved PC (F76). After a normal return of the hook no poll is skipped (I23, F72). Each shape then ends within one step, and the regressions show no other change (F67, F70, F74). The polls hold nothing that the hook moves (I22), and `string.format` and `table.concat` need I21 (F75). They add planned deviations (§2.2; F70, F77). Their cost is near zero, except for a call of `table.concat` that a trace compiled before (F78). Tier 0 13q, 13r and 13s test them. Built in step 1 (§8.2). **The known gaps of §1.1 go to S6b,** with these fix directions: the rehash (F79): reinsert without the lookup, or a per-state seed in `hashnum` and in the JIT's inline hash; the JIT traces (F80): an `intr` test after each IR call whose cost grows with its data, IR_ALEN included, or no recording of a string coercion; one C call in flight (F71, F73): the slowest single C call bounds it, so the rehash fix bounds its worst case; the throw through nested C frames (F66): S6b's C-stack guard. Step 7 adds them to M1.md's S6b row. | (a) **All in S6b:** until then, `tostring(o)` with `__tostring = tostring` spins a worker for good under CC:T, past the 3 s abandonment, and §1.1's "no worker thread is lost" fails for a two-line program (F67). §2.2 then needs a row for it, and §1.1's known gaps gain every C loop of F73.<br>(b) **Also the rehash fix in S6a** (reinsert without the lookup, F79): it closes the first known gap and bounds the third. It was prototyped alone, on Windows release only, so step 1 first needs it as a LuaJIT hunk, a full regression on every platform, and a Tier 0 case. The seeded hash, which would also shorten the lookups of F73, has no prototype.<br>(c) **No format poll** (text only): `string.format` with a C `__tostring` makes one unpolled C call per `%s` argument (F70). CC:T abandons the worker after 3 s, so §1.1 needs another known gap (F70): the `table.concat` poll does not close the `table.maxn` shape. Cobalt runs on as well (F70). A soft abort inside `format` keeps Cobalt's line, and §2.2's `string.format` row goes. I21 is then needed only for `table.concat`.<br>(d) **Cobalt's `stack overflow` for the fast-function loops:** raise `stack overflow` after a fixed number of self tail calls, as Cobalt's limit of 200 nested Java calls per coroutine does (`Cob/debug/DebugState.java:62`, `:129-130`; F67). The program then sees Cobalt's text at once, with no request, and §2.2's fast-function row keeps only `ipairs`, which Cobalt does not loop on (F67). It needs a counter in both fallbacks. Cobalt's limit is the constant `MAX_JAVA_SIZE` = 200, and it also counts the other Java frames on the coroutine. Not prototyped.<br>(e) **The narrower D50 of the fifth version:** only the fallback and format polls, D48's skip rule (a skip only when `g->intr` is set after a normal return, F58) and the `table.concat` fix in S6b. §1.1's known gaps then gain the C loops of F73 (the argument conversions, `table.concat` and its compiled form, `table.insert`, `unpack`, the set scan, the concatenation), several of which keep a worker past the 3 s abandonment, and the skip window of F72; §2.2 keeps a `table.concat` row until S6b, and the deviations of F77 go. |

---

## 8. Implementation steps, commits, gate and review

### 8.1 Your part of S6a

1. Take D36–D50.
2. Review the safety-critical diff line by line (§8.4), and skim the tests.
3. Run the gate locally: Windows 11 and AlmaLinux 8 in WSL (LuaJIT rebuild, lint, harnesses, Tier 0, Tier 1, Tier 2, `lockStress` for 10 minutes, and the `CCLJ_DEBUG=1` run of Tier 1 and Tier 2); Ubuntu 26.04 (Tier 0 under ASan and UBSan; the TSan harness; Tier 1 and Tier 2 with the library built in Alma 8).
4. Commit. Claude drafts each message, with no AI trailer, and never commits.

### 8.2 Claude's steps (each leaves the tree green)

| Step | Work | Green means |
|---|---|---|
| 1 | D39, D47, D48, D49, D50: the hunks of patches 02, 01 and 07 (§4.5, §4.9, §4.10, §4.11, §4.12), their README paragraphs, and the comment at `build-patched-luajit.sh:20` (D48, D49, D50), then one LuaJIT rebuild on both OSes. The regenerated patch 01 carries D47 and D49 (E-S4.11), and the sweep's regenerated patch 07 carries D48, D49 and D50, with the header and `intrpoll`'s doc comment of §4.12 (E-S4.12); the D39 hunk goes into 02, and 07 gains §4.10's rewording (§4.12 "Header") and the fourth line of the `lj_strfmt.c` poll comment (§4.12). Then the C side: header, `machine.c` (with `api_call`'s guard, I18, the abort error, D49, the bios-only hook yield, I20, and the test hooks), `jni_machine.c`, the lint (§4.1–§4.3, §4.6); Tier 0 items 13 and 14, with the case watchdog. In Java, only what keeps the ABI check green: `ABI = 4`, `ST_ABORTED`, the `nInterrupt` declaration and its link in `NativeLibrary`. | `run-harnesses.sh` ALL PASSED on both OSes, with the counts of §8.3 item 2; lint and release build on both; Tier 0 on Windows and Alma 8 (assert build) and on Ubuntu (ASan and UBSan); `bridgeProbe` and `machineSpecs` pass unchanged. |
| 2 | `NativeMachine.interrupt`, `close()` with CLOSE, `stateText`, the javadoc (L3); Tier 1 items 18–27. | Tier 1 scan-clean on Windows and Alma 8; `machineSpecs` passes unchanged. Scenario 19 still gives `TIMEOUT`. |
| 3 | `LuaJITMachine`: the listener, the constructor, `handleEvent`, `close`, `printExecutionState`, the javadoc. `SpecTimeout`, `Env.event`'s `reset()`, `Env`'s pre-construction action, `SpecAPI`, the triggers; scenarios 51–72; B5, B6, B3 at 2 s; the watchdog and its comments. | Tier 2 scan-clean on Windows and Alma 8, no allow-list note on an S6a scenario; B5 and B6 pass. |
| 4 | `LockStress`, the `lockStress` task, the two CI lines; the TSan harness and its script. | `lockStress` 60 s scan-clean on both OSes; the TSan harness on Ubuntu 26.04 reports no data race on a field of `cm_machine`; CI green. |
| 5 | Gate evidence (§8.3); "As built" notes in this spec; drafted commit messages. | CI green on the commit. |
| 6 | Fix rounds after your review. | The gate runs again on the fix commit. |
| 7 | Close S6a.<br>• M1.md: the §4 S6a row → a link to this spec; the §2 S6a row's "done when"; §3.8 (rows for `lua_sethook`, `luaJIT_interrupt`, `luaJIT_abort`, `lua_yield` (only in the bios coroutine, I20), `lua_isyieldable`, and a new `HOOK` row with exactly `lua_pushliteral`, `lua_pushfstring`, `lua_error` and `lua_rawgeti(L, LUA_REGISTRYINDEX, abort_ref)` (§4.8), each only on a path that raises or throws (I21), except that under `CCLJ_TEST`, in `cm_test_i21break`'s modes, `cm_hook` may also call `lua_pushfstring` with `lua_pop`, or `lua_gc(L, LUA_GCCOLLECT, 0)`, before a normal return (§4.8); the :458 row keeps `PROTECTED` and `api_call` phases 1 and 3 unchanged); §3.3 item 6 (the `HOOK` tag, and the both-tags sentence extended to `push_abort_text`: `HOOK` and `LUA_CFUNCTION`); I1, L2, L3, the Threads note (:737); §3.14 (:754, the lint: `lua_sethook` once in `machine.c`, `nm` three names in `machine.o`, §4.6); :588 (CLOSE, not HARD); :1056, :1082 and the D17 row :1148 (the 10-minute run moves to S6a, D44); the F8/F9/F21 labels and §3.5's ABI (§2.3 item 23); the S6b rows (:83, :1052): §1.1's known gaps with D50's fix directions (F71, F73, F79, F80; F66's C-stack guard is there already); the S4 row (:1055): C `bit32` polls before each argument conversion, as D50 does for `math.max`, and `bit32` and the `debug` subset get their own sweep of unpolled C paths (F73); a §7 pointer to D36–D50.<br>• DESIGN.md: §3.1 (listener and `close()` as built; :97; :99 and :110, the bits replace, not OR, D36; :102, CLOSE; :105, D41; :106, the stress test, §6.5 and D44); §3.2 (re-arm, the SOFT text, no wrappers in S6a, the host-call guard I18, the abort error D49, the hook yields only in the bios coroutine I20); §3.3 item 2 (:131): the deferral returns normally, so it keeps I21, and a skip that M2 adds keeps I23; :115 (the parser polls too, D48; the C loops of S6a.md §4.12's list poll before each step, and no poll is skipped after a normal hook return, D50); :211 (D50's polls keep every C loop of the curated state to one step; §1.1's known gaps break the 0.5 s rule until S6b: the rehash of colliding number keys, F79, and JIT traces, F80); :120 (`load` readers, D39); the patch rows 01 (:61, D47, D49), 02 (:62, D39), 07 (:67, D48, D49, D50) and 11 (:71) (D48); :16 (D48).<br>• PLAN.md: P2 (:111: D48; D50's polls in every long C loop, and no skip; a note on §1.1's known gaps, which S6b fixes, F79, F80; :151, D38); P3 (:112: patch 02 also restores the hook state after a hook error in a `load` reader, D39); P4 (:113, status: built in S6a; :153, D43); :15 (S6a built, no longer design-only; D48's patch numbers); :169, :194, :222 and :261 (D48); the M1 row (S6a done); D17's 10-minute run (D44).<br>• Your sign-off. | — |

**Commit split:**
0. Add this specification (`docs/port-1.21.1/S6a.md`) with your decisions, before any code, its evidence file `docs/port-1.21.1/artifacts/s6a/EVIDENCE.md`, and the bios files of Tier 0 13m and 13s (§6.1 names them) with their `README.md`. The code comments of later commits cite D36–D50, F35–F80 and I13–I23, which exist only in this file.
1. Patch LuaJIT for aborts: restore the hook state in `lua_loadx` (patch 02, D39), give the count hook the stack headroom (patch 01, D47), poll in the parser (patch 07, D48), add the abort error (patches 01 and 07, D49), poll in the C loops of §4.12 and skip no poll after a normal hook return (patch 07, D50), the README paragraphs, and the comment at `build-patched-luajit.sh:20` (D48, D49, D50).
2. Abort the native machine: hook, request, ABORTED (step 1, C side and the ABI).
3. Interrupt from `NativeMachine` (step 2).
4. Abort through `LuaJITMachine`: listener, P4 (step 3).
5. Add the lock stress test and the TSan harness (step 4).
6. Record the S6a evidence and the "As built" notes (step 5).
7. Fix rounds (step 6).
8. Close S6a (step 7).

### 8.3 The S6a gate (all on one commit)

1. **Tier 0** (items 13 and 14, under the case watchdog) passes on Windows 11 (MSYS2, assert build), AlmaLinux 8 (assert build) and Ubuntu 26.04 (ASan and UBSan), and in both natives CI jobs.
2. **Lint, release build and harnesses** pass on Windows and Alma 8, with the rebuilt LuaJIT: no `cm_test_` symbol, no writable statics, exactly one `lua_sethook` (in `machine.c`) and no reference to it in `jni_machine.o`; `run-harnesses.sh` ALL PASSED (preempt 33 OK of 35 with the two expected hangs, patterns 74/74 on Windows and 5/5 on Alma 8, cstack 31/31, compat 14 lines, syntax 45/45, fixcheck 6/6).
3. **Tier 1** passes with zero scan hits in six places: both natives jobs, the mod job, and locally on Windows 11, AlmaLinux 8 and Ubuntu 26.04.
4. **Tier 2** (`machineSpecs`, B5 and B6 included) passes with zero scan hits in the mod job and the `headless-windows-x86_64` job, and locally on Windows 11, Alma 8 and Ubuntu 26.04. No S6a differential scenario has an allow-list note. Each planned deviation in §2.2 has its LuaJIT-only scenario with an exact expectation, except the rows that §2.2 marks "No scenario". The Tier 0 cases that a "Check" of §2.2 names check those rows, in place of a scenario (§1.2 item 3).
5. **Lock stress:** 60 s scan-clean in both CI jobs; 10 minutes once on Windows 11 and once on AlmaLinux 8 (D44).
6. **TSan:** the item 15 harness on Ubuntu 26.04 reports no data race on a field of `cm_machine`.
7. **D46's extra:** one `CCLJ_DEBUG=1` run of Tier 1 and Tier 2 on Windows and Alma 8.
8. **CI:** one run on the commit is green, `nativeProbe`, `headlessSmoke` and `headlessSuite` included (no G0 regression).
9. **Sign-off:** you sign off the review in §8.4.

The evidence goes to `reports/s6a-evidence.md` (D46).

### 8.4 Your review of the safety-critical diff

**Read line by line:**
- `cclj_machine.h`.
- In `machine.c`: `cm_hook`, `soft_raise`, `frame_is_c`, `push_abort_text`, `cm_request`, `api_call`'s guard (I18, D49), `load_body` steps 7b and 8, `cm_resume`'s new branch and `soft_done`, `resume_body`'s `co_L` store and step 7, the struct (`co_L` among the fields), the rules comment, and the `CCLJ_TEST` switch of `cm_test_i21break`.
- `jni_machine.c`: `nInterrupt` and the file comment.
- Patch 02's `lj_load.c` hunk (D39).
- Patch 01's `callhook` hunks, `lj_state_hookgrowstack` and `lj_state_hookrelimitstack` (D47, §4.9).
- Patch 07's new hunks: the polls in `lex_scan`, `lex_more` and `gola_fixup`, the rethrow in `lib_base.c` (D48, §4.10).
- Patch 01's D49 hunks: `err_abortframe` and its call in `err_unwind`, `luaJIT_abort`, the `luajit_rolling.h` block, the `coroutine.wrap` re-raise; patch 07's two `load` lines (§4.11).
- Patch 07's D50 hunks: every poll of §4.12's list, `recff_table_concat`, the no-skip line and the saved PC in `lj_dispatch_intrpoll`, the header and `intrpoll`'s doc comment (§4.12).
- `NativeMachine`: `interrupt`, `close`, `stateText`, the lock javadoc. `NativeLibrary.ensureLoaded`.
- `LuaJITMachine`: the constructor, `onTimeout`, `handleEvent` from `closedWhileRunning` on, `close`, `printExecutionState`.

**Existing checks that apply:**

| Check | What it covers in S6a |
|---|---|
| C1 | Tags: `cm_hook` and `soft_raise` are `HOOK`; `push_abort_text` carries `HOOK` and `LUA_CFUNCTION`; `frame_is_c` is pure; `cm_request` is `UNPROTECTED`, any thread; the guard throws in `api_call` phase 1, where a raise is allowed. |
| C7 | The entry check goes through `machine_leave`; `cm_request` never touches `busy`. |
| C9 | DEAD after every ABORTED; only `co` can be hook-yielded (I20), and it is never resumed. |
| C10 | No statics; the new fields are per machine. |
| J1–J6 | `nInterrupt` makes no JNI call. |
| L1 | One free per handle: `close()` frees only when not running, as before. |
| L2 | Changed: native calls on `h` as the owner, after the take, or `nInterrupt` under the lock while `h != 0`. |
| L3 | Changed: the lock is never held across a native call, an upcall or a CC:T call, except `nInterrupt`. |
| L4, L5 | `ST_ABORTED` gives `TIMEOUT`, never null; the constructor frees `h` when `addListener` fails. |

**New checks:**

| Check | What to verify |
|---|---|
| A1 | `lua_sethook` occurs once in the machine bridge (I13); the lint enforces it, and `nm` keeps it out of `jni_machine.o`. |
| A2 | `cm_request` touches only `intr_req` and `luaJIT_interrupt`, reads only `L` and `magic` (I14). |
| A3 | Ordering: compare-and-swap, SEQ_CST fence, `luaJIT_interrupt`; the hook: fence, then load (F42). |
| A4 | The hook calls only the functions §4.2 lists; no Java, malloc, lock or wait. |
| A5 | `lua_yield` only when `L == m->co_L` and after `lua_isyieldable`; nothing after it relies on a return. |
| A6 | The hard-abort path re-arms with `luaJIT_interrupt` on every run (F37). |
| A7 | `aborting` is tested before any other branch after `lua_resume` (I16). |
| A8 | The entry check comes after the event checks and before any Lua call; it sets DEAD. |
| A9 | `soft_done` is set only by the hook and cleared only by `cm_resume`. |
| A10 | CLOSE is never cleared; a listener request keeps it (D36). |
| A11 | Every call of `nInterrupt` is one that I15 allows; nothing else native under the lock. |
| A12 | The listener: one stored instance; registered last; removed first; reads the flags under the `TimeoutState` monitor; and it keeps I17. |
| A13 | `ST_ABORTED` → `TIMEOUT`, no log; D40's checks; ABI 4 on both sides; `nInterrupt` linked at load. |
| A14 | Patch 02's hunk saves before the `cpcall` and restores only on an error, as `lua_cpcall` does. |
| A15 | `api_call`'s guard keeps I18 (D49): it comes in phase 1, after the `host_fn` check and before any upcall. |
| A16 | Patch 01 (D47): the new path runs only for a count event whose room test fails; `intr` is still cleared before the hook's fence; `intr` and `hookcount` are set before the growth and restored after it; the headroom is given only at the limit and only once; the shrink runs only after a normal return of a hook that got the headroom. |
| A17 | Patch 07 (D48): one poll per token, per reader call and per `gola_fixup` entry; no skip after a normal hook return (I23); the rethrow for `LUA_ERRRUN` in `load` of a string, and for `LUAJIT_ERRABORT` in both forms (D49); syntax and memory errors still return `nil` and the message. |
| A18 | Patch 01 (D49): `LUAJIT_ERRABORT` is 7; `luaJIT_abort` calls `lj_err_throw` and runs no message handler; `err_abortframe` only moves outward from the innermost `pcall` frame within the same C frame, and stops at the boundaries that `err_unwind` uses (a `lua_cpcall` base, `FRAME_C`, `FRAME_CP`, an FFI callback); the search phase is unchanged; `coroutine.wrap` re-raises status 7 as it is; the new lines stand under `LUAJIT_ENABLE_INTERRUPT` or are unconditional as §4.11 says; the declaration sits above `luaJIT_interrupt`'s, so patch 08 applies. |
| A19 | `machine.c` (D49): step 7b interns the abort text before step 8 installs the hook; `push_abort_text` calls only `lua_rawgeti`; `luaJIT_abort` is called only as §4.8's rule for it allows (the callers and the order); `resume_body` maps `aborting` or `LUAJIT_ERRABORT` to ABORTED (I19). |
| A20 | `machine.c`: `cm_hook` keeps I20; `resume_body` writes `co_L` after it fetches and checks `co`, before `lua_resume`, and nothing else writes it; the hook makes no call on `co_L`; `cm_request` never reads it. |
| A21 | Patch 07 (D50): `lj_intr_poll(L)` is the first statement of `ffh_pairs` and of `tostring`'s C fallback, before any stack pointer is taken; nothing else in the two functions changes. `lj_intr_poll(L)` is the first statement of the conversion branch of `lj_strfmt_putarg`, before `o = &L->base[arg++]`; `lj_strfmt.c` includes `lj_dispatch.h`; nothing else in the function changes. Patch 07's header and `intrpoll`'s doc comment are §4.12's texts. |
| A22 | `machine.c`: every `cm_hook` path that returns normally keeps I21; the pushes of `soft_raise` and `push_abort_text` lie only on paths that raise or throw; only the `CCLJ_TEST` switch of `cm_test_i21break` breaks I21. |
| A23 | Patch 07 (D50): each poll of §4.12's list sits where the list says and keeps I22: `string.char` takes `G->tmpbuf` after its conversions; `unpack` checks its stack room after a poll; `lj_meta_cat` sets `L->top` only for BC_CAT (`!fromc`) and restores `top` from its offset; `recff_table_concat` calls `recff_nyiu` under `LUAJIT_ENABLE_INTERRUPT` and keeps the recorder code otherwise; `lj_dispatch_intrpoll` passes the saved PC only when `curr_funcisL(L)`. Nothing else in these functions changes. |
| A24 | Patch 07 (D50): `lj_dispatch_intrpoll` sets `g->intrskip = 0` after a normal return, `LJ_INTR_CSKIP` is gone, and no code sets `intrskip` to another value (I23). |

**Try to break:**
- a soft abort inside `string.find` and inside a builtin;
- a hard abort in a `sort` whose comparator is a `wrap` function that calls host functions, and in a compiled parent loop;
- a hard abort inside a `load` reader, a reader that is a host function, and a soft one followed by a hard one;
- a hard abort and a soft abort at the Lua stack limit (the stkov bios), also with the cap exhausted;
- a hard abort during `load` of a crafted source (labels, an `or` chain) and of `load(math.random)`;
- a hard abort under thousands of nested `pcall` or `xpcall` frames in a `sort` comparator or a `gsub` callback, across coroutines and `coroutine.wrap`, and inside `load` (D49);
- a hard abort while nested `string.format`, `table.sort` or a concatenation resumes `coroutine.wrap` functions, and while `coroutine.resume` is a `sort` comparator (I20);
- `tostring(o)` with `__tostring = tostring`, and `pairs` with `__pairs = pairs`, with HARD, CLOSE and SOFT (D50);
- `math.max`, `string.char`, `table.concat`, `table.insert(t, pos, v)`, `unpack`, a `[set]*` pattern and a concatenation with C `__concat` calls over crafted inputs (long numeric strings, colliding number keys, a sparse border), interpreted and in hot loops, with HARD, CLOSE and SOFT (D50, F73);
- a request that lands while the hook runs from a poll inside `string.format` or `string.gsub` with C callees (I23, F72);
- a hook that breaks I21 while `string.format`, `table.concat`, `string.char` or `unpack` runs (`cm_test_i21break`; I21, I22);
- `string.format` with a C `__tostring` (`table.maxn`, `table.concat`, `pcall` with a C `__call`), with 29,000 arguments from a tail-calling vararg function, and inside `xpcall`, `coroutine.wrap` and a `sort` comparator; a concatenation of 198 operands with a C `__concat` (D50, F70, F71);
- `close()` inside an upcall, and `close()` 30 times from another thread;
- `hardAbort()` while idle, then a filtered event, then `reset()`, then a matching event;
- `reset()` racing a hard abort;
- `ComputerThread.stop()` while the machine is being constructed (the listener runs at once);
- an abort with the cap exhausted;
- `hardAbort()` every 100 ms while a host call blocks.

---

## 9. Risks specific to S6a

| Risk | Mitigation |
|---|---|
| A lost request leaves a compiled loop running for good (F42). | Fences on both sides; Tier 0 item 14 sends 2,000 soft aborts at random moments and races requests against the hook. A lost HARD or CLOSE is sent again on the next Monitor tick, because `close()` re-sends CLOSE on every call; a lost SOFT is sent again only when another flag changes (§2.3 item 9). arm64 is not shipped in M1 (§2.2). |
| A deadlock between CC:T's locks, the `TimeoutState` monitor and `machine.lock` stops every computer on the server. | One lock order (§4.8); `removeListener` with no lock of ours; no holder of `machine.lock` waits. The stress test runs it for 60 s in CI and 10 minutes per OS (§6.5). |
| A JIT shape that the re-armed hook still cannot stop. | The shapes of Tier 0 13d, 13e, 13k, 13m, 13n, 13q, 13r and 13s, the hard-abort scenarios 61a–61m of Tier 2, and the preemption harness (F64). Each shape found later becomes a Tier 0 case. A trace of many data-sized calls or string-to-number conversions is a known gap until S6b (F80). |
| A C library function, or a concatenation through `__concat` (BC_CAT), that resumes a hook-yielded coroutine re-runs the interrupted bytecode once per resume (`->cont_hook`), and that bytecode can be a host call (F55). | The hook yields only in the bios coroutine (I20, F69). I18 still refuses host calls (Tier 0 13d `sort_host_cmp`; 13d's wrap cases and scenario 62b pass with either I18 or I20). Nested `string.format` calls with `wrap` `__tostring` functions did not end without the bios-only yield (F55) and end with it (F69; Tier 0 13q `fmt_chain`). C loops whose callback is a catching C function still go on until their next poll (F69, D50; Tier 0 13q `format_pcall`). A concatenation polls before each `__concat` call (F71). |
| A hard abort on a stack that cannot yield is caught by every `pcall` frame in turn (F65). | D49: the abort error and its catch rule (I19, F66). Tier 0 13q runs the cascades with HARD and CLOSE, and `xpcall`, `coroutine.wrap` and `load` under deep `pcall` nests. What stays is the cost of a throw through C frames that hold no `pcall` frame, which the C stack bounds (F66). S6b's C-stack guard lowers that bound. |
| D49 changes LuaJIT's unwinder. | The search phase is untouched (§4.11 "Why the outermost `pcall` of each C frame"). The cleanup differs only for status 7, which only `luaJIT_abort` throws. The new lines stand under `LUAJIT_ENABLE_INTERRUPT` or are unconditional as §4.11 says. The unit check of §4.11 covers every caller, and no status changed in the regression (F66). UNVERIFIED: the list of §4.11 "Not covered (UNVERIFIED)". |
| Unpolled C work keeps the worker past the 1.5 s CC:T allows after a hard abort. | The sweep found every C stretch over 100 ms (F73), and D50 polls before each step of every C loop among them (§4.12; F74). What stays is §1.1's known gaps (F66, F71, F73, F79, F80); D50 places their fixes in S6b. A request that lands while the hook runs from a poll is served at the next poll (I23, F72). CC:T abandons such a worker after 3 s (`CT:534-540`), as on Cobalt for a blocked host call. The tests keep their watchdogs. The parser is polled (D48, F57, F58). A `load` reader that is a host function ends at the next host call (F56, I18; Tier 0 13p, Tier 1 item 27). A C-library reader such as `math.random` is bounded by the cap, and D48's `lex_more` poll ends it (F56, F58). |
| A loop that runs no bytecode and reaches no poll ignores every request: a fast function that tail-calls itself through its own metamethod (F67), `string.format` with a C `__tostring` (F70), or another C loop of the sweep (F73). | D50: the polls of §4.12 (F67, F70, F74; Tier 0 13q, 13r, 13s). The C callers of Lua and the C loops of the curated state are listed and timed (F69, F71, F73). Slow string-to-number conversions are polled per argument (F74), except on a trace (F80). |
| A Lua stack at its limit makes the count hook raise before `cm_hook` runs (F52). | D47 (§4.9): the hook gets the error-handler headroom. Tier 0 13m and 13o, scenario 61m. |
| D47's cost inside the 21-slot window, on Windows only (F53). | Only a program that keeps an interpreted loop inside the window pays; a compiled loop takes no regular hook. D47 (b) removes the cost once F54 is fixed. |
| The listener throws into CC:T (an old library, an `OutOfMemoryError`). | ABI 4 and the link at load; the listener catches `Throwable`. |
| Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes more than their hunks. | The hunks are small (§4.0). `run-harnesses.sh` and the compat check run again (step 1). The hunks were built together before step 1 (§4.10 "Built together", F66, F69, F70, F74); step 1 builds them all in the repository. |
| D50's polls run the hook inside `string.format` and `table.concat`, which keep their output in `G->tmpbuf` across the poll (F70, F75). | I21 (F70, F75). Review check A22; Tier 0 13r `fmt_soft_normal` and 13s `concat_soft_normal`. `string.char` and `unpack` stay memory-safe without I21 (I22, F75, A23). Tier 0 13s `i21_break_char` sees a failure only as a crash or a wrong report, and `i21_break_unpack` only runs `unpack`'s re-check. M2's pause path (D21) must keep the rule. |
| D50's polls change the code paths of library functions (`string.char`'s two loops, `unpack`'s re-check, `lj_meta_cat`'s `L->top`, `table.concat` off traces). | The regression shows no other change (F74). I22; review checks A23 and A24; Tier 0 13s. |
| No skip: a hook that re-arms and returns normally runs again at every poll. | S6a's hook never re-arms on a normal return (I21). M2's pause defers without re-arming, and a skip that M2 adds must not apply to a poll that precedes a callee call (I23). |
| A known gap loses a worker until S6b: a rehash of colliding number keys (F79), or a JIT trace of costly calls (F80). | CC:T abandons the worker after 3 s, as on Cobalt for a blocked host call; Cobalt's own hash has the same rehash stretch for keys crafted for it (F79). D50 places the fixes in S6b, and D50 (b) moves the rehash fix into S6a. Nothing runs in game before S8. |
| D48's cost on the parser. | It is cheap (F58). |
| The hook's cost on interpreted code (F50). | Accepted in PLAN (PLAN.md:69, :73); none in compiled code (F50). |
| The LuaJIT crashes (F49, F54) are reachable from Lua until they are fixed. | D45. Nothing runs in game before S8. |
| Hook yields and hook errors on Linux x64 unwind through DWARF tables (`lj_api.c:1258-1259`), and Tier 0 has not run them under ASan and UBSan. | The prototypes ran hook yields, hook errors and abort errors on Linux, also under ASan and UBSan, with no report caused by the changes, and the review ran hook errors there (E-S9, F66, F69, F70, F74). Tier 0 runs on Alma 8 and under ASan and UBSan in step 1; Lua errors already unwind through the same `lj_err_throw` in S1 and S2's Tier 0. What stays UNVERIFIED until then: §4.10 "Not yet run". |
| The S2 and S6a tests rely on wall-clock triggers (50 ms after a gate). | Deterministic triggers where possible (scenarios 52, 62, 62b, 65, 65b, 71; Tier 0 13g, 13o); a SOFT-only trigger has 1.5 s of slack (F44). Scenarios 68 and 68b trigger 20 ms after the gate, because their parse is short (§6.3 "Harness changes"); a faster machine shrinks that margin. Tier 0 13n's skip case needs the second parse to outlast the HARD at 2,600 ms (§6.1 13n, F58). |

---

## 10. Where this spec lives

This spec lives in `docs/port-1.21.1/S6a.md`, next to S2.md. M1.md §4's S6a row and §7 link to it from step 7 (§8.2). Its decisions D36–D50, its facts F35–F80 and its invariants I13–I23 belong next to S6a's own specification, as S2's do.
