# S6a: evidence

This file holds the evidence of the S6a specification (`docs/port-1.21.1/S6a.md`): every measured value with its platform and build, every log, probe and prototype file, and every Cobalt run that the specification relies on. The specification states each fact in its §3 (the F rows) and cites the entry here: fact F70 has the entry E-F70. Evidence that belongs to no fact stands under the entry of its section: E-S4.11 belongs to §4.11.

This file is not normative. Nothing in the specification depends on a value that is only here, except through a fact row.

The text of each item is the text of the fifth version of the specification ("v5", 2026-11-18), before its restructure; that version is not in the repository. Line numbers are lines of that version. Section numbers are the same in every version since. Items marked "(v6)", and the entries E-F72 to E-F80, come from the sixth version: the fifth review, the sweep of unpolled C paths and the sweep's prototype. Where the sixth version shortened or rewrote a fact row, the entry still holds the v5 text, and its v6 items say what changed. Items marked "(v7)" come from the seventh version: the sixth review, its verifiers' probes, the shared regression harness and the final check of the reworked 13s `i21_break_unpack`. Where the seventh version corrected an item of an earlier version, the corrected text stands in place and carries the mark "(v7)".

## Conventions

The specification's own conventions define the repository paths, `<repo>` and `<scratch>`, the abbreviations `cct-src/`, `CLM`, `CT`, `MTS`, `TS`, `CE` and `Cob/`, the tree that LuaJIT line numbers refer to, **NOW** and **PLAN**, and the marks **(checked)** and **UNVERIFIED**. This file uses them as the specification does.

The probe and prototype conventions follow. They stood at the top of v5 (lines 22–26); only this file uses them now.

- *Probes. `W/` is `<scratch>/s6a/probe-writer/`. "**probe: `W/<log>` `<case>`**" is a probe run for this draft: `t6a.c` drives the scratch prototype `machine_s6a.c` (`machine.c` at 9b5cb5f plus §4.2) through its C API, one case per process, on four builds (`rel`, `rel-loadfix`, `assert`, `assert-loadfix`; `loadfix` links the D39 fix of `lua_loadx` first). `CobaltS6a.java` runs the real `CobaltLuaMachine` on the bios of §6.3 (`W/cobalt-s6a.log`). "**reader probe: `<key>/<file>`**" is a probe of one of the five readers (`<scratch>/s6a/probe-<key>/`), whose log I read and did not re-run. Tier 0, 1 and 2 re-check every probe result that S6a's behaviour depends on.*
- *Probes of the revision. "**review probe: `r1-<key>/<file>`**" is a probe of the draft's review (`<scratch>/s6a/probe-r1-<key>/`; the verifiers' probes are `r1-verify-<key>/`). `PC/` is `<scratch>/s6a/proto-callhook/` (D47) and `PL/` is `<scratch>/s6a/proto-lexpoll/` (D48): the two LuaJIT prototypes, each with a `RESULT.md`. Each rebuilt LuaJIT from the repository's patches with one change, ran the writer's and the breaker's machine prototypes against it (with `lj_load_fix.c`, the D39 fix, linked first), and left the repository untouched. "**prototype: `PC/<file>`**" and "**prototype: `PL/<file>`**" cite them.*
- *Probes of the second revision. "**review probe: `r2-<key>/<file>`**" is a probe of the second review (`<scratch>/s6a/probe-r2-<key>/`; the verifiers' probes are `r2-verify-<key>/`). `PH/` is `<scratch>/s6a/proto-hardabort/` (D49), the third LuaJIT prototype, with a `RESULT.md`. It rebuilt LuaJIT from the vendor tree with the hunks of D39, D47 and D48 and its own hunk, regenerated patch files 01 and 07, ran the machine prototypes against the result, and left the repository untouched. "**prototype: `PH/<file>`**" cites it.*
- *Probes of the third revision. "**review probe: `r3-<key>/<file>`**" is a probe of the third review (`<scratch>/s6a/probe-r3-<key>/`; the verifiers' probes are `r3-verify-<key>/`). `YG/` is `<scratch>/s6a/proto-yieldgate/`, the prototype of the bios-only hook yield (§4.2), with a `RESULT.md`. It built `machine.c` with that change against `PH`'s LuaJIT libraries, and once more against copies of `PH`'s trees with the D50 hunk; it ran `PH`'s regression and the third review's shapes on Windows, AlmaLinux 8 and Ubuntu 26.04 (ASan and UBSan), and left the repository untouched. "**prototype: `YG/<file>`**" cites it.*
- *Probes of the fourth revision. "**review probe: `r4-<key>/<file>`**" is a probe of the fourth review (`<scratch>/s6a/probe-r4-<key>/`; the verifiers' probes are `r4-verify-<key>/`). `FP/` is `<scratch>/s6a/proto-fmtpoll/`, the prototype of `string.format`'s poll (D50), with a `RESULT.md`. It built `YG`'s machine against copies of `YG`'s LuaJIT trees with the poll added, ran `YG`'s regression, the fourth review's shapes, Tier 0 13q and 13r and its own safety and stretch probes on Windows, AlmaLinux 8 and Ubuntu 26.04 (ASan and UBSan), ran the same shapes on the real `CobaltLuaMachine`, and left the repository untouched. "**prototype: `FP/<file>`**" cites it.*
- *Probes of the fifth revision (v6). "**review probe: `r5-<key>/<file>`**" is a probe of the fifth review (`<scratch>/s6a/probe-r5-<key>/`; the verifiers' probes are `r5-verify-<key>/`). `S1/` to `S4/` are the four sweeps of unpolled C paths, all under `<scratch>/s6a/`: `S1/` is `sweep-base-math-bit/`, `S2/` is `sweep-string-fmt/`, `S3/` is `sweep-table-os-host/` and `S4/` is `sweep-vm-meta-gc/`. `C/` is `<scratch>/s6a/sweep-critic/`, the critic that merged the sweeps into one table (`C/TABLE.md`; "row 1" to "row 16" are its rows) and ran the worst rows again. `SP/` is `<scratch>/s6a/proto-sweep/`, the prototype of D50's polls and of the no-skip rule, with a `RESULT.md`: it built `FP`'s machine against copies of `FP`'s LuaJIT trees with the change, ran `FP`'s regression, the merged table's shapes and the fifth review's probes on Windows, AlmaLinux 8 and Ubuntu 26.04 (ASan and UBSan), ran its SOFT bios on the real `CobaltLuaMachine`, and left the repository untouched. In `SP`'s tables "fp" is `FP`'s build and "sp" the build with the change; sp2 to sp4 are its builds in turn, and the final build is sp4. A case written `2@100` is a request 100 ms after the gate (bits@ms: 1 SOFT, 2 HARD, 4 CLOSE). "**prototype: `SP/<file>`**" cites it.*
- *Probes of the sixth revision (v7). "**review probe: `r6-<key>/<file>`**" is a probe of the sixth review (`<scratch>/s6a/probe-r6-<key>/`); the verifiers' probes are `r6-verify/<group>/` (`<scratch>/s6a/probe-r6-verify/<group>/`). `H/` is `<scratch>/s6a/harness/`, the shared regression harness of the review rounds, with a `README.md`. It runs the regression sets of `YG`, `FP` and `SP` (`H/sets/`; the set names `reg`, `lreg`, `lr3`, `qr`, `sf`, `st` and `mt` are those of the prototypes' case lists) on a build tag, on nine platforms: `win-rel` and `win-assert` (Windows 11), `alma-rel` and `alma-assert` (AlmaLinux 8, `cm_resume` on the main thread), `alma1m-rel` and `alma1m-assert` (AlmaLinux 8, on a thread with a 1 MiB stack), `ubu-san` and `ubu1m-san` (Ubuntu 26.04, the assert build under ASan and UBSan, on the main thread and on a 1 MiB thread) and `cobalt` (the real `CobaltLuaMachine`). The tag `sp` is `SP`'s final build. `H/baseline/` holds every set on the tag `sp` on all nine platforms, and `H/results/<platform>-<tag>-<sets>-<n>/` holds each run, with its `table.tsv`. "**harness: `H/<file>`**" cites it.*
- *The final check (v7). `FC/` is `<scratch>/s6a/final-check/`, the run of the reworked 13s `i21_break_unpack` on the shared harness `H` after the sixth revision. It holds the bios that ran (`FC/bios/i21_break_unpack.lua`), the case lists `FC/i21u.win.txt` and `FC/i21u.lin.txt`, the log summary `FC/tools/runs.py`, and one result directory per platform and build, `FC/res-<platform>/` and `FC/res-<platform>-nochk/`, each with its log and `table.tsv`. "**final check: `FC/<file>`**" cites it.*
- *From "Test definitions" (v5 line 27): A `<scratch>` path in §6 cites evidence only.*

**How an entry is built.** An entry `E-Fnn` gives, in this order: the fact text of the v5 row, in full, with every measured value of the row; the sources, logs and probes of the v5 "Evidence" column; the v5 consequence, where the specification's row now words it shorter; and what the other sections of v5 say in support of the fact, each item with its section and v5 line. Where two places give different values for one measurement, both stand here, each with its line.

## E-F2

Fact F2 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 193). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

A request needs the count hook. The hook is installed in `cm_load`, before Java can register the listener. A request that arrives earlier is kept. It is served within one hook count (10⁴ bytecodes) or at the first trace entry, because `lua_sethook` resets the count (F41, F62). CC:T never does this.

## E-F3

Fact F3 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 194). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

The hook finds the machine through the allocator's `ud` (`machine_of`, `machine.c:253-257`), from any coroutine of the state. No light userdata.

## E-F4

Fact F4 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 195). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

`CM_ST_ABORTED` sets `CM_DEAD`, so the bios coroutine, the only coroutine that the hook yields (I20), is never resumed again.

## E-F5

Fact F5 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 196). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

The same mechanism as D38: `luaL_where(L, level)` gives a position only for a Lua frame.

## E-F10

Fact F10 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 197). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

Corrected by F44: `addListener` also runs the listener, and `refresh()` never clears a flag.

## E-F15

Fact F15 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 198). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

The constructor still throws only `IOException` and `MachineException`. `addListener` comes last, and a failure after `create` frees the machine.

## E-F18

Fact F18 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 199). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

`ManagedTimeoutState` is public, and a test subclass can set the protected flags without calling the listeners (scenario 65).

## E-F21

Fact F21 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 200). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

An uncaught soft abort is an `error` with Cobalt's first two lines. The frame lists differ only in the log.

## E-F32

Fact F32 is reused from M1.md and S2.md (§3.1 of the specification; v5 line 201). v5 gives no measured value, log or probe for it: its evidence is in M1.md and S2.md.

**How S6a uses it (the v5 row).**

One event per work unit: one `cm_resume` is one work unit (D37).

## E-F35

Fact F35 (§3.2 of the specification). v5 row: line 207.

**Fact text of the v5 row.**

**`luaJIT_interrupt` and the count hook.**

- `luaJIT_interrupt` makes two plain stores, `hookcount = 1` then `intr = 1`, with no fence. Any thread may call it while the state is alive.
- `lj_dispatch_ins` resets the count to `hookcstart` and then calls `callhook`.
- `callhook` clears `intr` and `intrskip` for a count event, then checks the stack, then calls the hook. So a `luaJIT_interrupt` made by the hook itself survives the hook.
- `lj_dispatch_intrpoll` (patch 07) sets `intrskip = 4096` after a hook that returned normally.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_dispatch.c:364-369`, `:537-538`, `:388-418` (`intr = 0` at `:397`, stack check at `:405`, the hook at `:411`), `:469-490` (`:488`); reader: `luajit-runtime` §1 (disassembly: `hookcount` stored before `intr`)

**Consequence in v5** (the specification's row now words it shorter).

The hook re-arms with `luaJIT_interrupt` (F37). `cm_request` with no bit set does not call it, so it never arms `intrskip`. D48 changes the skip rule: a poll skips the next 4,096 polls only when `g->intr` is set after a normal return of the hook. That happens after a re-arm (a deferral; S6a's hook never re-arms on a normal return), or after a request that arrived while the hook ran.

**Consequence in v6.** D50 removes the skip after a normal return (§4.12, I23); E-F72 gives why. The fifth review's verifiers confirmed that a re-sent request does not end the skip: `luaJIT_interrupt` sets only `hookcount` and `intr` (`FP/lj-fp-rel/src/lj_dispatch.c:364-369`), only `callhook` clears `intrskip` (`:400-401`), and `lj_intr_pollg` only decrements it while `intr` is set (`lj_dispatch.h:150-152`).

## E-F36

Fact F36 (§3.2 of the specification). v5 row: line 208.

**Fact text of the v5 row.**

**One hook per state.** `lua_sethook` writes the global state only, so one hook serves `co` and every coroutine Lua creates. It is not safe from another thread. A count-1 hook did not run during `cm_load`.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_dispatch.c:337-348`; reader probe: `c-side/hookprobe.log` `hook_during_load`; `reports/verify-preempt-patch.md:11` (per the reader `luajit-runtime`)

## E-F37

Fact F37 (§3.2 of the specification). v5 row: line 209.

**Fact text of the v5 row.**

**Count 1 is not a re-arm when the JIT is on; `luaJIT_interrupt` from the hook is.** Six JIT shapes hang with count 1 alone (§2.3 item 1). With `luaJIT_interrupt` in the hard-abort path, all 17 hard-abort cases end `ABORTED` (18 with D39), the slowest 0.05 ms after the request.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `vm_x64.dasc:2286-2298`, `:2387`; reader probe: `luajit-runtime/hard3.log`, `hotparent.log`, `hard4-reintr.log`; probe: `W/rel.log` `h_loop` … `h_tail_return` (also `assert.log`)

**Elsewhere in v5.**

- §2.3 item 1 (line 126): Six shapes then hang: a compiled parent that resumes a `coroutine.wrap` function or a coroutine, an interpreted inner function under a compiled parent, `gsub` and `sort` with a `wrap` function, and a `gsub` table replacement whose `__index` is a `wrap` function (reader probe: `luajit-runtime/hard3.log`, `hotparent.log`).
- §2.3 item 1 (line 127): Every shape then ends at most 0.05 ms after the request (probe: `W/rel.log`, all `h_*` cases).

See also: E-F63.

## E-F38

Fact F38 (§3.2 of the specification). v5 row: line 210.

**Fact text of the v5 row.**

**A hook yield.**

- `lua_yield` from a hook pushes a pseudo-frame and throws `LUA_YIELD`; it never returns. The resumer sees 0 values.
- In the bios coroutine, `lua_resume` returns `LUA_YIELD`.
- In a coroutine that Lua created, the hook throws the abort error (D49): the coroutine dies with status 7, `coroutine.resume` returns `false` and the value, and `coroutine.wrap` raises it again.
- Not yieldable (`lua_isyieldable` 0): a `gsub` callback, a `sort` comparator, `__lt` from `sort`, `format('%s')` → `__tostring`, a `load` reader, an `xpcall` handler, a patch 07 poll. An unchecked yield there raises `attempt to yield across C-call boundary`.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_api.c:1225-1269` (`:1259`, `:1267`); reader probe: `luajit-runtime/yield.log`; prototype: `YG/RESULT.md` §5.3 (a coroutine that died with status 7)

## E-F39

Fact F39 (§3.2 of the specification). v5 row: line 211.

**Fact text of the v5 row.**

**A hook error.**

- It skips `xpcall` handlers (patch 02).
- `luaL_error` from the hook prefixes the caller's position, not the interrupted line.
- In a patch 07 poll, frame 0 is the C function (`[C]:-1`).
- In a bytecode builtin, frame 0 is `[builtin:remove]` with line 0.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_err.c:891`, `:1158-1173`; reader probe: `luajit-runtime/yield.log` `where`, `soft2.log` `where2`; probe: `W/rel.log` `s_builtin`, `s_find_pcall` (the `[soft: level 0 is …]` lines)

- (v7, the sixth review, native-and-patches-6) The row adds `lj_meta_cat`'s poll, the one poll whose frame 0 is a Lua function: the Lua function of the concatenation (F76, E-F76; `SP/logs/softcat.log`: `[soft: level 0 is bios.lua:6 (Lua)]` or `(main)`, never `[C]`).

## E-F40

Fact F40 (§3.2 of the specification). v5 row: line 212.

**Fact text of the v5 row.**

**`lua_loadx` does not restore the hook state after an error.** A hook error inside a `load` reader leaves `HOOK_ACTIVE` set. Every later hook, poll and abort is ignored, and compiled code exits at every trace entry. `lua_pcall` and `lua_cpcall` restore it. The curated state keeps the native `load`.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_load.c:68-82` (no restore after `:78`) against `lj_api.c:1148`/`:1174` and `:1197`/`:1205`; `machine.c:776-790` (no removal of `load`); probe: `W/rel.log` `h_load_reader`, `soft_reader_then_hard` HANG; `W/rel-loadfix.log` the same cases `ABORTED`

**Elsewhere in v5.**

- §4.5 (line 723): Probe: the same lines, linked ahead of the library, end both hanging cases with `ABORTED`, and change no other case (`W/rel-loadfix.log`, `W/assert-loadfix.log`).
- §7 D39, default (line 1571): Probe: both hanging shapes then abort, and no other result changes.

## E-F41

Fact F41 (§3.2 of the specification). v5 row: line 213.

**Fact text of the v5 row.**

**Requests persist across calls.** A request made while no Lua runs is served at the first bytecode of the next resume, before any other Lua code: a SOFT raises there (`bios.lua:2` after a yield on line 1), as on Cobalt. A request made before `cm_load` is served within one hook count (10⁴ bytecodes) or at the first trace entry, because `lua_sethook` resets the count (F62). CC:T never does this.

**Sources, logs and probes** (the v5 "Evidence" column).

probe: `W/rel.log` `idle_soft`, `before_load`, `entry`, `entry_new`; `W/cobalt-s6a.log` `soft_idle`; review probe: `r1-break/misc-rel.log` `before_load_marks`

**Elsewhere in v5.**

- §6.1 13c (line 1136): SOFT requested while idle and not cleared: the next resume raises `bios.lua:2: …` before line 2's host call runs (probe `idle_soft`).
- §6.1 item 14 (line 1431): The gate sits inside the `pcall`: in the probe, a SOFT sent at the start of the resume sometimes reached the unit's first bytecode, outside the `pcall`, and ended the unit with ERROR (F41; `PC/logs/stress-soft-repeat.log`, `PL/logs/stress-soft-repeat.log`).

## E-F42

Fact F42 (§3.2 of the specification). v5 row: line 214.

**Fact text of the v5 row.**

**Memory ordering.** The VM's `intr = 0` (plain) and the hook's read of the request bits, against the requester's bit update and its `intr = 1` (plain), form the "R" litmus shape. Without a full fence on each side the request can be lost on x64 (store buffering) and on arm64. A lost request is served only by a later count in the interpreter, and never in a compiled loop. The design puts a SEQ_CST fence after the update and before the read. x64: 2,000 soft aborts at random delays from a second thread, 0 lost; 300 hard aborts, 0 lost. arm64: UNVERIFIED.

**Sources, logs and probes** (the v5 "Evidence" column).

reasoning; reader: `c-side` item 8, `luajit-runtime` §0 H; probe: `W/rel.log`, `W/assert.log` `stress_soft`, `stress_hard`

**Elsewhere in v5.**

- §6.1 item 14 (line 1431): Every unit YIELDs; a lost request would hang (probe `stress_soft`: 0 lost).
- §6.1 item 14 (line 1432): 300 machines, HARD 0–3 ms after a random start, some before `cm_resume`: every one ABORTED (probe `stress_hard`).
- §9, risk "A lost request leaves a compiled loop running for good …" (line 1710): Fences on both sides; Tier 0 item 14 sends 2,000 soft aborts at random moments (probe: 0 lost) and races requests against the hook.

## E-F43

Fact F43 (§3.2 of the specification). v5 row: line 215.

**Fact text of the v5 row.**

**Cobalt's abort contract.**

- The interrupt handler: hard or disposed → `HardAbortError`; else soft and not yet thrown → `LuaError(ABORT_MESSAGE)`; else pause or continue.
- The listener clears `thrownSoftAbort` when not soft-aborted, and interrupts when soft or paused.
- `handleEvent`: closed check, filter, run, then `isHardAborted()` → `TIMEOUT`, before PAUSE, filter and `GENERIC_ERROR`. `HardAbortError` → `close()` and `TIMEOUT`, with no log.
- `close()`: flag, interrupt, `removeListener`. `printExecutionState` prints nothing.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `CLM:65-73`, `:115-119`, `:122-157`, `:159-168`

## E-F44

Fact F44 (§3.2 of the specification). v5 row: line 216.

**Fact text of the v5 row.**

**`TimeoutState` listeners.**

- `addListener` adds the listener and runs it at once; `removeListener` uses `ArrayList.remove`, so the same instance is needed. Both are `synchronized`.
- `refresh()` only sets flags, and calls the listeners only when a flag changed. `hardAbort()` sets SOFT and HARD before it takes the monitor, and always calls them. `reset()` clears all three flags and always calls them. `startTimer` and `setRemainingTime` call none.
- `softAbort` and `paused` are plain fields, `hardAbort` is volatile.
- Callers and locks: `refresh()` and `hardAbort()` on the Monitor (no CC:T lock); `reset()` on the worker under `computerLock`, or on the Monitor from `workerFinished` (no lock; code reading, UNVERIFIED); `hardAbort()` from `stop()` under `threadLock`; `addListener` on the worker in the TURN_ON unit, under `ComputerExecutor.isOnLock` (`turnOn` → `createLuaMachine`). All hold the `TimeoutState` monitor. `abortWithTimeout()` → `close()` runs on the Monitor without it.
- `close()` also runs under `isOnLock` from `shutdown()`, and with no lock from `immediateFail` (Monitor: `abortWithTimeout`; worker: `abortWithError`) and from D40. No path takes `isOnLock` while it holds the `TimeoutState` monitor or `machine.lock` (`tick` uses `tryLock`).
- A listener that throws propagates out of `refresh()`/`hardAbort()` and skips the listeners after it.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `TS:63-68`, `:108-122`; `MTS:40-60`, `:87-99`, `:106-119`; `CT:243-253`, `:510-548`, `:640-645`, `:792-793`; `CE:244-263`, `:297`, `:386-415`, `:422-449`; reader probe: `java-side/timeout-probe.log` §1, `cct-contract/monitor-probe.log`, `monitor-probe2.log`

## E-F45

Fact F45 (§3.2 of the specification). v5 row: line 217.

**Fact text of the v5 row.**

**Cobalt's soft-abort text is `<short_src>:<line>: Too long without yielding`, with the line of the innermost Lua frame, also inside `string.find`/`match`/`gmatch`/`gsub`, a `sort` comparator, a builtin and a `load` reader.** The design's frame walk gives the same first line in every one of these shapes. Four shapes give a different text: the parse of a function reader's source (F58), a default-comparator `sort` (F59), a `wrap` function called from Lua code (F60), and a polling C function reached by a tail call (F61).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `Cob/LuaError.java:82-87`, `:151-166`; `Cob/debug/DebugHelpers.java:131-141`; probe: `W/cobalt-s6a.log` `soft_*` against `W/rel.log` `s_*` (§6.3 lists each text)

**Elsewhere in v5.**

- §6.1 13b (line 1122): **13b soft-abort texts** (each first line exactly, as `W/rel.log`):
- (v6) The row names F70 and F77 too. The fifth review (consistency-3) found that the `string.format` deviation (F70) is of the same kind as F59: LuaJIT gives `bios.lua:9:` inside `format`, Cobalt `bios.lua:10:` after it (`FP/RESULT.md` §6.3; review probe: `r4-break/logs/cobalt-r4.log:17`). The sweep's polls add F77.

## E-F46

Fact F46 (§3.2 of the specification). v5 row: line 218.

**Fact text of the v5 row.**

**`xpcall` and the soft abort.** Cobalt runs the message handler for a soft abort (`false|H:bios.lua:3: …`) and turns a soft abort inside a looping handler into `false, "error in error handling"`. Patched LuaJIT runs no handler and returns the soft-abort text in both.

**Sources, logs and probes** (the v5 "Evidence" column).

probe: `W/cobalt-s6a.log` `soft_xpcall`, `soft_xpcall_handler_loops`; `W/rel.log` `s_xpcall`, `s_xpcall_h_loops`

**Consequence in v5** (the specification's row now words it shorter).

Two planned deviations (§2.2).

**Elsewhere in v5.**

- §5, row "a soft abort under `xpcall`" (line 1102), Cobalt cell (restatement): the handler runs (planned deviation)
- §5, row "a soft abort inside a looping `xpcall` handler" (line 1103), Cobalt cell (restatement): `false, "error in error handling"` (planned deviation)

## E-F47

Fact F47 (§3.2 of the specification). v5 row: line 219.

**Fact text of the v5 row.**

**P4 as CC:T runs it.**

- A bare loop ends at SOFT (7.1–7.3 s); a loop that catches SOFT gets `TIMEOUT` at 8.6–8.7 s with a `close()` from the Monitor, in both Cobalt runs during `handleEvent`.
- Thread names are numbered per JVM.
- `ComputerThread.stop` waits the full timeout whenever a worker exists, then returns `workerCount == 0`; after any abandonment it returns false for good.
- A worker that returns 1.5–3 s after the hard abort has been interrupted and ends with `An internal error occurred`, not `Too long without yielding`.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `CT:59-63`, `:264-273`, `:446-472`, `:534-546`; reader probe: `cct-contract/e2e-probe.log`, `e2e-probe4.log`, `monitor-probe3.log`; `java-side/optionb-pcall.log`

**Elsewhere in v5.**

- §2.3 item 14 (line 147): A bare `while true do end` ends at the soft abort, so the Monitor never hard-aborts it and never calls `close()` (reader probe: `cct-contract/e2e-probe.log`; `java-side/optionb-plain.log`).
- §2.3 item 21 (line 162): A machine that stops at once gets one `close()` from the Monitor and one from its worker's `shutdown()` (reader probe: `cct-contract/e2e-probe.log`).

See also: E-F63.

## E-F48

Fact F48 (§3.2 of the specification). v5 row: line 220.

**Fact text of the v5 row.**

**A pending HARD and `reset()` on Cobalt.** HARD set while idle, then a matching event: `TIMEOUT`, no Lua runs. HARD set while idle, then a filtered event (`OK`, then `reset()`), then a matching event: the bios runs normally. A HARD set without the listener, then a normal yield: `TIMEOUT`. The same, then the chunk returns: `TIMEOUT`.

**Sources, logs and probes** (the v5 "Evidence" column).

The matching event: reader probe: `cct-contract/timeout-probe.log:125-127` ("hard pending at entry"), `java-side/timeout-probe.log` §9; review probe: `r1-parity/cobalt-r1-summary.log` `sc63_hard_at_entry`, `r1-verify-java-lifecycle/cobalt-v.log` `hard_at_entry_matching`. The filtered event: reader probe: `cct-contract/timeout-probe3.log`; probe: `W/cobalt-s6a.log` `hard_at_entry` (scenario 64's shape). The rest: probe: `W/cobalt-s6a.log` `hard_after_yield`; review probe: `r1-verify-java-lifecycle/cobalt-v.log` `hard_after_return`

**Elsewhere in v5.**

- §2.3 item 3 (line 131): A HARD set while idle and then reset by CC:T aborts the next unit, where Cobalt runs it normally (probe: `W/cobalt-s6a.log` `hard_at_entry`, scenario 64's shape).
- §6.3 scenario 63 `hard_at_entry` (line 1494): none (reader probe: `cct-contract/timeout-probe.log:125-127` "hard pending at entry"; review probe: `r1-parity/cobalt-r1-summary.log` `sc63_hard_at_entry`)
- §6.3 scenario 65b `hard_after_return` (D40) (line 1497): none (Cobalt: TIMEOUT; review probe: `r1-verify-java-lifecycle/cobalt-v.log`)

## E-F49

Fact F49 (§3.2 of the specification). v5 row: line 221.

**Fact text of the v5 row.**

**An OOM at the start of a trace segfaults, at 9b5cb5f already.** With the cap exhausted, the first hot loop of the state crashes in `trace_abort` → `penalty_pc` with a NULL start pc. A loop that compiled before the cap was reached runs on. The recorder raised before it set `J->cur.startpc` (`lj_trace.c:443-495`); which allocation failed is UNVERIFIED.

- In the same area: after traces start under an exhausted cap, the assert build fails at `lua_close` with `close_state: memory leak of -88 bytes` (5 of 5 runs). It does not fail when every loop compiles first. The cause is UNVERIFIED.

**Sources, logs and probes** (the v5 "Evidence" column).

probe: `W/oomjit.log` (the repository's `machine.c`, release and assert LuaJIT; gdb on a `-g` build of `lj_trace.c`: `lj_trace.c:401`, called from `:611`); prototype: `PC/logs/stkov-cap.log` (the leak), `PC/drv/bios-x/cap_spin.lua` (the crash again)

## E-F50

Fact F50 (§3.2 of the specification). v5 row: line 222.

**Fact text of the v5 row.**

**Cost and reach of the count hook.** Count 10⁴: +22–24 % geometric mean on interpreted code, the same at 10⁵, none in compiled code; at count 1,000 a 1,500-statement loop body no longer compiles. The hook never runs inside a compiled loop unless a request arrives.

**Sources, logs and probes** (the v5 "Evidence" column).

reader: `luajit-runtime` §2.2 (`reports/preempt-patch.md:245-275`; probe `cost.log`)

**Elsewhere in v5.**

- §2.3 item 10 (line 142): The hook does not run in compiled code, so the position would be stale there (reader probe: `luajit-runtime/cost.log`).
- §7 D42, default (line 1574): The count bounds only the regular hook runs; a request sets the count to 1. At 10⁴ the interpreted cost is that of any count (+22–24 %), and large loop bodies still compile (F50).
- §7 D42, alternative (line 1574): 10³: loops of about 1,500 statements stop compiling.
- §9, risk "The hook's cost on interpreted code (+22–24 %)." (line 1724): The hook's cost on interpreted code (+22–24 %).

## E-F51

Fact F51 (§3.2 of the specification). v5 row: line 223.

**Fact text of the v5 row.**

**Allocation inside the hook.** `lua_getstack`, `lua_getinfo(L, "Sl")`, `lua_isyieldable`, `luaJIT_interrupt` and a hook `lua_yield` allocate nothing. The soft-abort message allocates: under an exhausted cap, `pcall` sees `not enough memory` and the soft abort is used up. The hard abort then still ends the machine, through the yield path.

- The hard-abort value must not allocate. A `lua_pushliteral` in the hook, under an exhausted cap, raises `not enough memory` (`LUA_ERRMEM`) in place of the abort, and every `pcall` frame catches that in turn (`cascadeScap_120`: 1.95 s). `lua_rawgeti` of a string interned at load allocates nothing and runs no GC step (8.8–11.4 ms).

**Sources, logs and probes** (the v5 "Evidence" column).

reader probe: `luajit-runtime/cost.log` (`getinfo_allocs=0`), `hard.log` `h_oom_raise`; probe: `W/rel.log` `soft_oom_seen` (report 1), `soft_oom`; prototype: `PH/logs/cascade-cap-win.log`

**Elsewhere in v5.**

- §7 D49, alternative (e) (line 1581): (e) **An unpinned value** (`lua_pushliteral` in the hook) or an API that takes a C string: under an exhausted cap the push raises `not enough memory`, which every `pcall` frame catches in turn (1.95 s). An interned string pushed with `lua_pushliteral` still runs `lj_gc_check` (28–30 ms).

See also: E-F65, E-F66.

## E-F52

Fact F52 (§3.2 of the specification). v5 row: line 224.

**Fact text of the v5 row.**

**At the Lua stack limit, the count hook loses the request.** `lj_dispatch_ins` resets the count to 10⁴. `callhook` then clears `intr`, checks the stack for 1+LUA_MINSTACK (21) slots, and only then calls the hook. If the check raises (stack overflow, or no memory to grow the stack), the hook does not run.

- A program whose running frame stays within 21 slots of the stack limit (or of the allocated stack when the cap refuses growth) makes every count-hook call that a request triggers raise `stack overflow` before `cm_hook` runs. A compiled loop there is never stopped, and re-sent CLOSE requests meet the same check. The program reaches this on purpose: it recurses with large frames, then calls a vararg leaf with k pad values.
- A SOFT in that window reaches the program's `pcall` as `stack overflow`. It is not sent again (F44).
- One HARD from a host call at the boundary depth is lost; the next request is served.
- With no request, a regular count hook in the window raises a spurious `stack overflow`. This is new with S6a, which installs the hook.
- Patch 07's poll has the same window, 2 pad values wide, because it calls `callhook`. D48's parser polls inherit it, about 8 slots wide: `load` sets the top to 4, and the parser pushes slots (§7 D47 (a)).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_dispatch.c:395-411`, `:537`; `lj_state.c:90-95`; review probe: `r1-c-luajit/stkov.log` (`stkov_hard 145`: still running 3 s after the gate, 27 requests sent; `scan 125 160`: k = 135–154 give `bios.lua:5: stack overflow`), `r1-c-luajit/lx.log` (Ubuntu 26.04), `r1-verify-c-native/stkov-verify.log`, `r1-break/f52-k8.log` (one HARD lost, a second served), `r1-verify-break/f52-rerun.log`; prototype: `PC/logs/stkov-interp.log`, `PC/logs/scanfind.log`

**Elsewhere in v5.**

- §6.1 13m, Scan (line 1155): Without D47, k = 135–154 give `bios.lua:5: stack overflow` (`PC/logs/scan-125-160.log`).
- §6.1 13o (line 1223): **13o one request at the boundary depth (F52, breaker probe `f52_k8`).**
- §6.1 13o (line 1242): No `t.req` call: the call to the host function overflowed before `api_call` ran (K = 4–8 in the probe).
- §6.1 13o (line 1243): The hook serves the request at `sent = true`, with D47's headroom when needed (K = 9–12 in the probe).
- §6.1 13o (line 1245): The case then fails (review probe: `r2-verify-c-luajit/logs/v-rel-fix-*.txt`, `v-assert-fix-*.txt`; without D47: `nod47-base-rel-fix-9.txt`, ERROR `not reached` with the request word `0x2`). An earlier form of this bios set `sent` before the call and ended with `while true do end`: K = 4–8 then hung with no request (`r2-consistency/o13-combo.log`).
- §7 D47, alternative (a) (line 1579): Scan k = 135–154 and the stkov SOFT case then miss the D38 text, and §2.2 needs a LuaJIT-only row and scenario for it. […] The parser window is about 8 slots wide, not 2 (review probe: `r2-c-luajit/drv/r2bios/pn_K*_k*.lua`; `r2-verify-c-luajit/logs/pn-*.txt`).

See also: E-F53.

## E-F53

Fact F53 (§3.2 of the specification). v5 row: line 225.

**Fact text of the v5 row.**

**The headroom hunk (D47) serves every request at the stack limit.** For a count event with no room for 21 slots, `callhook` keeps the request armed (`intr = 1`, `hookcount = 1`) while the stack grows. At the stack limit the stack grows to LJ_STACK_MAX + LJ_STACK_ERREX, the size an error handler gets, instead of raising `stack overflow`. After a normal return of the hook, the stack shrinks back to LJ_STACK_MAX; after an error, the unwinder's `lj_state_relimitstack` shrinks it.

- The window cases end ABORTED 0.20–0.44 ms after the request on the release and assert builds (Windows), and with status 6 on AlmaLinux 8. A SOFT in the window reaches the program's `pcall` as `bios.lua:5: Too long without yielding`. The scan gives the soft-abort text for every k from 125 to 154.
- Of 199 regression cases per build, 51 or 52 go from a hang to ABORTED (the F52 windows); no case changes the other way.
- Under an exhausted cap, the growth raises `not enough memory` with the request still armed, and the hook runs at the first catching frame that has room. HARD then ends ABORTED in 60 of 60 runs (base: 20–40 % of the runs hang). If no frame up to the bios top has room, `cm_resume` returns ERROR `not enough memory` (base: a hang).
- Cost: none outside the window. Inside it, on Windows, 0.36 ms per hook call, because LuaJIT's allocator copies the 512 KiB stack for the growth and for the shrink; on Linux, none measurable.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `PC/RESULT.md` §5, `PC/logs/stkov-window.log`, `scan-125-160.log`, `f52-k8.log`, `errh-hard.log`, `errhb.log`, `regress-summary.txt`, `stkov-cap2-batch.log`, `cocap.log`, `bench-windows.log`, `linux.log`

**Elsewhere in v5.**

- §4.9, "When it runs" (line 882): With room, the hook costs one more `if (extra)`: 29–31 ms per 4,000 hook calls in base and new.
- §4.9, "The shrink after a normal return is needed" (line 886): Without it, a leaf with 20 pad values above the normal maximum still runs after hooks in the window (the control build in `PC/logs/stkov-interp.log`), and every hook in the window would create F54's precondition.
- §6.1 13m, No host call in the window (line 1156): For K = 3 to 9 (the breaker's `f52ng_k<K>.lua`):
- §6.1 13m, No host call in the window (line 1176): HARD 500 ms after the start, and in a second run CLOSE (`cm_request(HARD|CLOSE)` sets CLOSE only, §4.1): each ABORTED within 100 ms of the request, `hooks` 1. Without D47 every one of these hangs, with I18 too (prototype: 0.25–0.36 ms; `PC/logs/regress-new-rel-fix.log`; review probe: `r2-break/logs/f52ng-combined.log`).
- §6.1 13m, The cap (line 1178): For (off, slack) = (5, 0), (5, 200) and (10, 0): ABORTED in 10 of 10 runs each (without D47: 6–8 of 10; `PC/logs/stkov-cap2-batch.log`).
- §6.4 (line 1532): D47: a request at the stack limit when no frame up to the bios top has room under an exhausted cap (ERROR `not enough memory`, F53; only the prototype's `cocap` case reaches it).
- §7 D47, default (line 1579): Every window case then ends ABORTED within 0.5 ms; a SOFT in the window reaches the program's `pcall` as the soft-abort text; regular hooks raise no spurious `stack overflow`. […] Cost: only inside the 21-slot window, and only on Windows: 0.36 ms per hook call (an interpreted loop there runs about 6 times slower); none measurable on Linux.
- §7 D47, alternative (d) (line 1579): (d) **No LuaJIT change; rely on I18 and CC:T's re-sends:** I18 serves a request at the next host call, but 51 of the prototype's window cases make no host call and still hang with I18 (`PC/logs/regress-summary.txt`), and a SOFT is still lost.
- §9, risk "D47's cost inside the 21-slot window: 0.36 ms per hook call …" (line 1719): D47's cost inside the 21-slot window: 0.36 ms per hook call on Windows (F53). […] None measurable on Linux.

See also: E-F52.

## E-F54

Fact F54 (§3.2 of the specification). v5 row: line 226.

**Fact text of the v5 row.**

**`lj_state_relimitstack` can shrink the stack under a live frame: a segfault from pure Lua, at 9b5cb5f already.** It shrinks the stack to LJ_STACK_MAX when `top < LJ_STACK_MAX - 1 - LJ_STACK_ERREX`. A Lua frame entered while the stack has the headroom size can end up to 41 slots above LJ_STACK_MAX. If that frame catches an error, `top` is low, the stack shrinks, and the frame then writes its registers past the end of the block. Recipe: recurse to within 42 slots of the limit; catch a stack overflow there; return 13 frames; call a function with 200 registers whose first statement is `pcall(error, 'x')`. A probe fix (shrink only when `top - stack < LJ_STACK_MAX - LJ_MAX_SLOTS`) removes the crash in every probe; its side effects are UNVERIFIED.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `PC/drv/bios-x/relimit_b10.lua` (SIGSEGV through the writer's machine on the base and D47 builds, release and assert), `PC/logs/relimit-machine.log`, `relimit-stk.log` (Windows and Linux), `PC/relimitfix/`

## E-F55

Fact F55 (§3.2 of the specification). v5 row: line 227.

**Fact text of the v5 row.**

**A C resumer runs a bytecode after the hard abort.** A hook yield leaves a `->cont_hook` pseudo-frame, which re-dispatches the interrupted bytecode with no hook. So each time a C library function resumes a hook-yielded coroutine, that coroutine runs one more bytecode. `table.sort` makes up to 5 comparator calls before its first poll (3 median comparisons and one false comparison in each partition loop); `__lt` from `sort` behaves the same; `gsub` polls before every callback. A concatenation whose `__concat` is a `wrap` function does the same once per operand pair, with no poll (BC_CAT calls the metamethod through `->cont_cat`): 150 operands give 150 hook runs. If the re-run bytecode is a CALL of a host function, a CC:T API call runs after `aborting` is set: 1–2 per run with 8 calls per loop body. Cobalt runs none: `HardAbortError` extends `Error` (`CLM:326`), and Cobalt catches only `Exception` and `VirtualMachineError`. With the `api_call` guard (I18), 0 host calls run after `aborting`, and all other cases keep their results. `string.format` calls `__tostring` once per `%s` argument and, before D50's format poll, never polls (F70); when each `__tostring` is a `wrap` function whose body calls `string.format` again, the re-runs multiply per level: 7,103,111 hook runs and 7.2–9.5 s for 7,990 arguments and two levels (the build without D49 too), and no end within 30 s (Windows) or 90 s (AlmaLinux 8) for three levels.

- **Closed in S6a:** the hook yields only in the bios coroutine (§4.2, I20). Nested `string.format` calls with `wrap` `__tostring` functions took 7.2 s (N = 7,990, D = 2) and hours (D = 3) before that change, and 0.03 ms after it (review probe: `r3-break/logs/fmt-chain-*.log`, `r3-verify-break/logs/vfmt-*.log`). The concatenation drops from 150 hook runs to 2 (F69).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `vm_x64.dasc:2286-2298`, `lj_api.c:1245-1260`, `lib_table.c:200-242`; review probe: `r1-parity/r1-hostcalls.log` `r_hm_sort_dense`, `r1-break/e-rel.log` `e_sort_wrap_host`, `e_sort_lt_is_wrap`, `r1-plan/host-after-abort.log`, `r1-verify-c-native/after-hard-calls.log`, `after-hard-calls-apiguard.log`, `r1-verify-parity/guard.log`, `guard-regress.log`, `r1-break/fix-rel.log`, `t6a-fix.log`; Cobalt: `r1-break/cobalt/cobalt-break2.log`; review probe: `r2-break/logs/cat_wrap.log` (BC_CAT: 150 hook runs, 0 host calls after `aborting`); `r3-break/logs/fmt-chain-ha-rel.log`, `fmt-chain-alma.log`, `fmt-chain-base-rel.log`, `r3-verify-break/logs/vfmt-ha-rel.log`, `vcat-ha-rel.log` (nested `string.format`; BC_CAT does not multiply: 299, 448 and 597 hook runs for 2, 3 and 4 levels)

**Elsewhere in v5.**

- §2.3 item 27 (line 176): Nested `string.format` calls whose `__tostring` functions are `coroutine.wrap` functions multiply those re-runs: 7.2 s for two levels, hours for three.
- §4.2, "The bios-only yield (I20, F55, F69)" (line 439): Nested `string.format` calls with `coroutine.wrap` `__tostring` functions then end 0.03 ms after HARD or CLOSE, where they ran for hours.
- §4.2, "Probe" (line 466): With the guard, `e_sort_wrap_host`, `r_hm_sort_dense` and `after_hard_sortcalls` make 0 host calls after `aborting`. […] The writer's 53 cases and the 24 hard-abort shapes keep their results (review probe: `r1-break/fix-rel.log`, `t6a-fix.log`; `r1-verify-parity/guard.log`, `guard-regress.log`; `r1-verify-c-native/after-hard-calls-apiguard.log`).
- §4.7 path H, step 5 (line 788): 5. Without the bios-only yield, each wrap hook-yielded, and each `__tostring` call resumed it for one more bytecode (F55): 26 million hook runs in 30 s, and no end (F69).
- §6.1 13d, `r_hm_sort_dense` (line 1140): Without the bios-only yield and without I18: 1–2 such calls in every run.
- §6.1 13d, `e_sort_wrap_host` (line 1141): Without the bios-only yield, the hook yielded there; then, without I18, `sort` resumed `w`, and `t.mark` ran once.
- §6.1 13d, `sort_host_cmp` (line 1143): Expected: ABORTED, `t.req` called exactly once, marks 0. Without I18, `t.req` runs again before `sort`'s first poll: 5 times in all when it returns nothing, 3 when it returns a number (review probe: `r4-consistency/logs/sort-host-cmp-rep.log`, `r4-verify-consistency/logs/sort-host-cmp-retval.log`).
- §6.3 scenario 62b `hard_sort_wrap_host` (I18) (line 1493): none (review probe: `r1-break/cobalt/cobalt-break2.log` `e_sort_wrap_host`: marks after the abort 0)
- §9, risk "A C library function, or a concatenation through `__concat` …" (line 1713): Without the bios-only yield, nested `string.format` calls with `wrap` `__tostring` functions ran for hours; with it, 0.03 ms (Tier 0 13q `fmt_chain`).

See also: E-F69, E-F70.

## E-F56

Fact F56 (§3.2 of the specification). v5 row: line 228.

**Fact text of the v5 row.**

**A `load` reader that is a host function makes host calls with no bytecode between them.** The hook never runs there, so HARD and CLOSE are ignored. A reader that returns `" "` never grows the lexer buffer, so the cap never ends it: a hang, 89 million host calls after the request. A reader that returns `1` grows a number token until the cap (1.56 s); `math.random` as the reader, 0.65 s. Cobalt hangs in all three: its function reader does not poll (`Cob/lib/BaseLib.java:372-411`). CC:T reaches it after S4: `os.setComputerLabel(" ")`, then `load(os.getComputerLabel)`. With the `api_call` guard: ABORTED 0.026 ms after HARD and 0.029 ms after CLOSE.

**Sources, logs and probes** (the v5 "Evidence" column).

review probe: `r1-break/a-rel.log` `a_load_host_ws`, `a_load_host_num`, `a_load_random`, `r1-break/fix-rel.log`, `r1-verify-break/e-a-rerun.log`; Cobalt: `r1-break/cobalt/cobalt-break.log`

**Elsewhere in v5.**

- §4.2, "Probe" (line 466): `a_load_host_ws` ends ABORTED 0.026 ms after HARD. The writer's 53 cases and the 24 hard-abort shapes keep their results (review probe: `r1-break/fix-rel.log`, `t6a-fix.log`; `r1-verify-parity/guard.log`, `guard-regress.log`; `r1-verify-c-native/after-hard-calls-apiguard.log`). […] With the bios-only yield, `a_load_host_ws` still ends ABORTED through the guard, 0.024 ms after HARD with 0 hook runs and 0 host calls after `aborting` (prototype: `YG/logs/reg-yg-rel.log`).
- §6.1 13n, `random_hard` (line 1196): HARD 50 ms after the gate: ABORTED within 100 ms, marks 0. Without D48: 0.65 s.
- §6.1 13p (line 1246): Without I18 and D48: a hang (89 million host calls).
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): A C-library reader such as `math.random` is bounded by the cap (about 0.6 s), and D48's `lex_more` poll ends it in 0.12 ms (F56, F58).

See also: E-F58.

## E-F57

Fact F57 (§3.2 of the specification). v5 row: line 229.

**Fact text of the v5 row.**

**The parser is unpolled, and some sources make it quadratic.** The parser runs no bytecode, so the hook never runs during `load`.

- The label check scans the block's whole vstack for each new label (`gola_findlabel`, up to LJ_MAX_VSTACK entries). The vstack is reset per function, so sibling functions add up. 20k, 40k and 65k labels in one function parse in 145, 613 and 1,518 ms.
- At the end of a scope, `gola_fixup` scans every later entry for each label: O(n²), with no token read.
- An `or` chain walks its whole jump list for every term (`jmp_append`): `" or a"` × 100,000 (0.5 MB) parses for 8.8 s, then fails with `control structure too long`.
- `labels_multi` (8 functions of 65,000 labels, 9.3 MB) returns 11.5–12.9 s after a HARD made 50 ms into the parse (v7: 11.65 s `r1-break/labels-multi.log`, 11.50 s `r1-verify-break/labels-multi-rerun.log`, 12.27 s `PL/labels-multi-first-build.log`, 12.86 s `PL/m-labels.log`). CC:T abandons the worker after 3 s. Cobalt returns TIMEOUT 63 ms after `hardAbort()`: its string reader polls once per byte (`Cob/compiler/LuaC.java:203-205`).
- Cobalt's `load` of a string lets the soft abort out (`BaseLib.loadStream` catches only `CompileException`, `Cob/lib/BaseLib.java:362-370`), so `pcall(load, s)` returns `false, "bios.lua:3: …"`. Without a poll, LuaJIT raises it after the parse, outside that `pcall`: `bios.lua:4: …`, uncaught.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_parse.c:121`, `:1271-1279`, `:1608`; review probe: `r1-break/labels-multi.log`, `labels2.log`, `labels3.log`, `r1-verify-break/labels-multi-rerun.log`, `r1-parity/r1-loadstring.log`, `r1-verify-parity/trigger50.log`; prototype: `PL/lua/parsetime-base.log`, `PL/lua/orchain-base.log`, `PL/m-labels.log`, `PL/labels-multi-first-build.log` (v7); Cobalt: `r1-break/cobalt/cobalt-labels.log`, `r1-parity/cobalt-r1-summary.log` `soft_load_string`

**Elsewhere in v5.**

- §2.3 item 26 (line 175): A 9.3 MB source of labels keeps the worker 11.5 s after a hard abort; Cobalt stops in 63 ms.
- §6.3 scenario 61l `hard_load_labels` (D48) (line 1490): `TIMEOUT`; marks 0. Without D48 the step takes 11.5 s and trips the 10 s watchdog. none (Cobalt TIMEOUT 63 ms after `hardAbort()`; review probe: `r1-break/cobalt/cobalt-labels.log`)
- §6.3 scenario 68 `soft_load_string` (D48) (line 1500): none (prototype: `PL/cobalt/cobalt-lex.log`; review probe: `r1-parity/cobalt-r1-summary.log` `soft_load_string`)
- §7 D48, alternative (a) (line 1580): (a) **Keep the poll in M2, as PLAN.md:111 says:** `labels_multi` keeps a worker 11.5 s after a hard abort, so CC:T abandons it, and §1.1's "no worker thread is lost" fails during an unpolled parse.
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): The parser is polled (D48): the longest unpolled stretch measured is 34.9 ms (a 30 MB long comment, F58); without D48 a 9.3 MB source of labels runs 11.5 s after a hard abort (F57).
- (v7, the sixth review, evidence-12) The row gives the worst of the four runs, 12.9 s (`PL/m-labels.log`); v6 gave 11.5 s, the lowest. E-F58's "base: 11.5–12.9 s" is the same range.

See also: E-F58.

## E-F58

Fact F58 (§3.2 of the specification). v5 row: line 230.

**Fact text of the v5 row.**

**The parser poll (D48) serves every request within 0.14 ms and changes no parse result, except that a Lua stack overflow inside the parser now raises from `load(s)`.**

- `labels_multi`: ABORTED 0.031–0.061 ms after HARD or CLOSE (base: 11.5–12.9 s). HARD and CLOSE at 15 times over the whole parse (30 runs): at most 0.140 ms. `load(math.random)`: 0.120 ms (base: 654 ms). The same on the assert build and on AlmaLinux 8.
- Each part is needed. Without the `gola_fixup` poll, one unpolled stretch takes 564 ms. With patch 07's old skip rule (4,096 polls after every normal hook return), a HARD that follows a used-up SOFT waits 190 ms. Without the rethrow, a soft abort in `load(s)` becomes `load`'s second result.
- `load` of a string gives Cobalt's text and traceback: `false|bios.lua:3: Too long without yielding`, then `[C]: in function 'error'` and `bios.lua:4: in main chunk`. `load` with a function reader still returns `nil` and the message for a soft abort (scenario 60 and Tier 0 13k unchanged). A soft abort that lands in a parser poll gives the position of the `load` call for any reader: `nil|bios.lua:9: …` (one piece), `nil|bios.lua:7: …` (60 KB pieces, `PL/m-soft.log`). Cobalt raises it at the reader's next call, with the reader's line (`nil|bios.lua:4: …` in both).
- A Lua stack overflow inside the parser is also `LUA_ERRRUN`: the parser pushes one slot per nested function (`lj_parse.c:1636`) and one for the chunk name (`:2725`). Near the stack limit, `pcall(load, s)` then returns `false|stack overflow`, where the build without D48 returns `true|nil|stack overflow` (60 nested functions, 7 to 20 levels above the overflow depth). If the stack already has the headroom size, the overflow is `LUA_ERRERR`, and `load` still returns `nil`.
- 25 sources (18 syntax errors, 7 valid) give the same messages and bytecode with a hook call at almost every poll. The writer's 53 cases and the breaker's 43 runs keep their results. `run-harnesses.sh` reports ALL PASSED on Windows and AlmaLinux 8. A leak probe of 3,000 loads, most of them aborted inside the parse, leaves no growth of the heap.
- Cost: no measurable change on 12.1 MB of ordinary Lua; +2.5 % to +4.9 % on 12 MB of `x = 1 ` (6 million tokens); +3 % to +4 % on a label-only source.
- Unpolled stretches left: linear in the input, at most 34.9 ms (a 30 MB long comment). Under the 64 MiB cap a source is at most about 30 MB; this bound is an estimate.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `PL/RESULT.md`, `PL/m-labels.log`, `PL/labels-multi-sweep.log`, `PL/m-soft.log`, `PL/m-soft-extra.log`, `PL/m-skip.log`, `PL/gap/gap.log`, `PL/gap/cost-pinned.log`, `PL/gap/leak.log`, `PL/harness-win.log`, `PL/linux/linux.log`, `PL/linux/harness-linux.log`; Cobalt: `PL/cobalt/cobalt-lex.log`, `r2-java-parity/cobalt-r2.log` `pieces`; review probe: `r2-break/logs/winnest.log`, `r2-c-luajit/logs/loadstk.log`, `r2-verify-c-luajit/logs/ldk2.log` (the stack overflow)

**Elsewhere in v5.**

- §4.2, "Spurious calls" (line 449): Patch 07's old rule armed `intrskip` after every normal return (F35) and delayed a later request by up to 4,096 polls; in the parser that was 190 ms (F58).
- §4.10, "Why each part" (line 907): Without the `gola_fixup` poll, one stretch takes 564 ms. With the old skip rule, a HARD after a used-up SOFT waits 190 ms: `cm_hook` returns normally without re-arming on a second SOFT, and one parser poll can cost milliseconds.
- §5, row "a soft abort while `load` parses a function reader's source (not in the reader's code)" (line 1100), Cobalt cell (restatement): `nil` and the reader's line (planned deviation)
- §6.1 13n (line 1179): The prototype's bios (`PL/bios/`), given here in full:
- §6.1 13n, `labels_multi` (line 1195): HARD, and on a second machine CLOSE, 50 ms after the gate: ABORTED within 100 ms of the request, marks 0. Without D48: 11.5–12.9 s.
- §6.1 13n, `random_hard` (line 1196): HARD 50 ms after the gate: ABORTED within 100 ms, marks 0. Without D48: 0.65 s.
- §6.1 13n, `skip_soft_soft_hard` (line 1197): `t.report(2)` once (the first SOFT left the first `load`); marks 0 when the HARD is sent (the second parse ends 5.07–8.49 s after the gate); ABORTED within 100 ms of the HARD. With patch 07's old skip rule: 190 ms (187–189 ms with this chain; review probe: `r2-consistency/verify/skip1e5-win.log`, `alma-skip1e5.log`). The prototype's 60,000-term chain ended its second parse 1.82–1.83 s after the gate on the AlmaLinux 8 assert build, before the HARD (`r2-consistency/verify/alma-skip.log`).
- §6.1 13n, `winnest` (line 1200): `winnest`, a Lua stack overflow inside the parser, with no request (the review's `winnest_k8.lua`):
- §6.1 13n, `winnest` (line 1221): Without D48: `LEAF true|nil|stack overflow` (review probe: `r2-break/logs/winnest.log`: K = 6–20 on the combined build, K = 7–20 on the build without D48).
- §6.3 scenario 68 `soft_load_string` (D48) (line 1500): none (prototype: `PL/cobalt/cobalt-lex.log`; review probe: `r1-parity/cobalt-r1-summary.log` `soft_load_string`)
- §6.3 scenario 68b `soft_load_reader_one` (D48; LuaJIT only) (line 1501): planned deviation: `nil|bios.lua:4: …` (`PL/cobalt/cobalt-lex.log`)
- §7 D48, default (line 1580): The prototype works: every probe ends within 0.14 ms of the request (without it: up to 12.9 s), `load(s)` gives Cobalt's text, and no parse result changes, except that a Lua stack overflow inside the parser now raises from `load(s)` (F58). It is cheap: no measurable change on ordinary code, +2.5 % to +4.9 % on a token-dense source.
- §7 D48, alternative (b) (line 1580): (b) **The review's minimal poll** (`lj_intr_poll` at the top of `lj_lex_next` only): `gola_fixup`'s loop stays unpolled (564 ms per 65,000-label function), the old skip rule delays a HARD by up to 190 ms after a used-up SOFT, and without the rethrow a soft abort in `load(s)` becomes a failed load (`true|nil`).
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): The parser is polled (D48): the longest unpolled stretch measured is 34.9 ms (a 30 MB long comment, F58); without D48 a 9.3 MB source of labels runs 11.5 s after a hard abort (F57). […] A C-library reader such as `math.random` is bounded by the cap (about 0.6 s), and D48's `lex_more` poll ends it in 0.12 ms (F56, F58).
- §9, risk "D48's cost on the parser." (line 1723): No measurable change on ordinary code; +2.5 % to +4.9 % on a token-dense source (F58).
- §9, risk "The S2 and S6a tests rely on wall-clock triggers (50 ms …" (line 1727): Tier 0 13n's skip case needs the second parse to outlast the HARD at 2,600 ms: its 100,000-term chain ends 5.07–8.49 s after the gate, where the 60,000-term chain ended at 1.82 s on the AlmaLinux 8 assert build.

- (v6) The row says "the end of the old skip rule", where v5 said "the new skip rule": D50 removes the skip altogether (F72), which also ends the old rule. Tier 0 13n `skip_soft_soft_hard` keeps its result with no skip: ABORTED 0.094 ms (fp) and 0.158 ms (sp2) after the HARD, report 2, marks 0, 4 hook runs (prototype: `SP/logs/reg-fp-rel.log`, `reg-sp-rel.log`).

See also: E-F56, E-F57.

## E-F59

Fact F59 (§3.2 of the specification). v5 row: line 231.

**Fact text of the v5 row.**

**A soft abort during a default-comparator `table.sort` is raised inside `sort`.** Patch 07 polls `sort`'s partition loops, so the hook runs there with `sort` as frame 0, and an enclosing `pcall` catches the abort: `false|bios.lua:3: …`. Cobalt's heapsort never polls (`Cob/lib/TableLib.java:284-342`), so Cobalt raises the abort after `sort` returns, outside that `pcall`: `bios.lua:4: …`, uncaught.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) patch 07 (`lib_table.c` hunk, `lj_intr_poll` in `auxsort`); review probe: `r1-parity/r1-sort.log`, `r1-verify-parity/trigger50.log`; Cobalt: `r1-parity/cobalt-r1-summary.log` `soft_sort_default`

**Elsewhere in v5.**

- §5, row "a soft abort during a default-comparator `table.sort`" (line 1097), Cobalt cell (restatement): raised after `sort` returns (planned deviation)
- §6.3 scenario 69 `soft_sort_default` (LuaJIT only) (line 1502): planned deviation: `bios.lua:4: Too long without yielding` (review probe: `r1-parity/cobalt-r1-summary.log` `soft_sort_default`)

## E-F60

Fact F60 (§3.2 of the specification). v5 row: line 232.

**Fact text of the v5 row.**

**`coroutine.wrap` adds its caller's position to a string error.** LuaJIT's `wrap` re-raises a string error through `lj_err_callermsg`. So a soft abort in a `wrap` function called from Lua code shows two positions: `bios.lua:5: bios.lua:3: Too long without yielding`. Cobalt's `Wrapped` rethrows the error unchanged: `bios.lua:3: …`. `pcall(wrapfn)` (a C caller) gives the same text on both. S6b's F1 wrapper removes the difference (M1.md:1052).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lib_base.c:667-674`; `Cob/lib/CoroutineLib.java:132-145`; `machine_test.c:1488-1491` (the same prefix for ordinary errors); review probe: `r1-parity/r1-wrap-rel-loadfix.log`; Cobalt: `r1-parity/cobalt-r1-summary.log` `wrap_uncaught_soft`, `wrap_lua_soft_nt`, `wrap_for_soft`

**Elsewhere in v5.**

- §6.3 scenario 70 `soft_wrap_uncaught` (LuaJIT only) (line 1503): planned deviation: `bios.lua:3: …` (review probe: `r1-parity/cobalt-r1-summary.log` `wrap_uncaught_soft`)

## E-F61

Fact F61 (§3.2 of the specification). v5 row: line 233.

**Fact text of the v5 row.**

**A tail call removes the frame that D38's walk would find.** A soft abort inside a polling C function reached by `return string.find(…)` or `return load(src)` gets the position of the caller's caller: `false|bios.lua:2: …`. Cobalt gives the line of the `return`: `false|bios.lua:4: …`. LuaJIT without D48 gives the same text for `string.find`.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `PL/m-soft-extra.log` (`soft_find_tail.lua`, `soft_load_in_fn.lua`); Cobalt: `PL/cobalt/cobalt-lex.log`

**Elsewhere in v5.**

- §5, row "a soft abort inside a polling C function reached by a tail call" (line 1098), Cobalt cell (restatement): the line of the `return` (planned deviation)
- §6.3 scenario 72 `soft_find_tail` (LuaJIT only) (line 1505): planned deviation: `false|bios.lua:4: …` (`PL/cobalt/cobalt-lex.log`)

## E-F62

Fact F62 (§3.2 of the specification). v5 row: line 234.

**Fact text of the v5 row.**

**`lua_sethook` resets the count.** It sets `hookcount = hookcstart = count`, which replaces the `hookcount = 1` of an earlier `cm_request`. `intr` stays 1, so compiled code exits and serves the request, but the interpreter first runs up to 10⁴ bytecodes, host calls included.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_dispatch.c:343`; review probe: `r1-break/misc-rel.log`, `r1-verify-break/misc-rerun.log` `before_load_marks` (3 host calls, then `bios.lua:5: …` at the loop's trace entry)

## E-F63

Fact F63 (§3.2 of the specification). v5 row: line 235.

**Fact text of the v5 row.**

**Two Option B races.**

- The Monitor's `close()` can be missing. Its `refresh()` already sends HARD, and the hook serves it in about 0.05 ms. The Monitor then calls `hardAbort()` and `abortWithTimeout()`, whose `immediateFail` reads `ComputerExecutor.machine` and calls `close()` only if it is not null. The worker's `shutdown()` may close the machine and set that field to null first. The probes show margins of 0–1 ms, and HotSpot ignores thread priorities on Linux.
- CC:T starts its second worker lazily: a `queue()` with no idle worker and `workerCount < 2` adds `ComputerCraft-Computer-Worker-1`. After B5, B6's first tick can come while the first worker still runs `shutdown()` and the REPEAT unit: a new worker name with no abandonment (4–5 of 150–200 trials under CPU load).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `CT:59-63`, `:197-221`, `:296-302`, `:519`, `:531-532`; `CE:254-263`, `:431-434`; reader probe: `java-side/optionb-pcall.log`, `cct-contract/e2e-probe.log:32-34`; review probe: `r1-java-lifecycle/w-hard-sleep20-load.log`, `r1-verify-java-lifecycle/w-hard-load28.log`

See also: E-F37, E-F47.

## E-F64

Fact F64 (§3.2 of the specification). v5 row: line 236.

**Fact text of the v5 row.**

**What the test tools can see.**

- TSan models neither `__atomic_thread_fence` (gcc prints `-Wtsan` for it) nor the VM's accesses to `intr` inside the uninstrumented library. A clean TSan run covers races on `cm_machine`'s fields only, not F42's ordering.
- `lua_gethookmask` masks with HOOK_EVENTMASK (0x0f), so it cannot show HOOK_ACTIVE (0x10), the flag that F40 leaves set. `G(L)->hookmask & HOOK_ACTIVE` shows it.
- `machine_test.c` has no per-case watchdog. Only `machine-test.sh`'s `timeout` (900 s) bounds a run, and it names no case.
- `run-harnesses.sh` passes preempt with 33 OK of 35 and the two expected hangs (`X_finalizer_loop`, `X_lua_hook_loop`); "25/25" (PLAN.md:15) counts only the loop shapes.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_obj.h:679-680`; `natives/tests/machine-test.sh:58`, `:148-150`; `natives/tests/run-harnesses.sh:125-129`; `reports/s2-evidence.md:56`; review probe: `r1-c-luajit/build-lx.sh` output, `r1-verify-c-native/fence.c`

## E-F65

Fact F65 (§3.2 of the specification). v5 row: line 237.

**Fact text of the v5 row.**

**Without D49, a hard abort on a stack that cannot yield costs one raise per Lua `pcall` frame.** The hook's `lua_error` (and the guard's) is a Lua error. Each `pcall` or `xpcall` frame on a stack that cannot yield catches it, and the re-armed hook raises again at that frame's next bytecode. A pure-Lua program can hold 16,000 nested `pcall` frames per coroutine behind a `table.sort` comparator, and 120 such coroutines fit under the 64 MiB cap (`cascadeS_120`, §6.1 13q; `cascadeM_120` uses `gsub` callbacks).

- HARD or CLOSE then needs 1,936,122 raises: 1.74–1.84 s on Windows, 2.50–2.75 s on AlmaLinux 8, also on a 1 MiB thread. With the cap exhausted before the request: 1.95–2.08 s on Windows, 3.34–3.37 s on AlmaLinux 8.
- CC:T interrupts the worker 1.5 s after the hard abort (`CT:541-545`), so the computer ends with `An internal error occurred` (F47). It abandons the worker at 3 s (`CT:534-540`).
- One stack with 8,000 nested `pcall` frames in a `gsub` callback: 8,001 raises, 7.4–8.2 ms on Windows, 10.7–11.9 ms on AlmaLinux 8.
- Cobalt stops at once: `HardAbortError` passes every `pcall`, and Cobalt's `pcall` nesting stops at about 100 levels with `stack overflow`. 90 nested `pcall`s in a `gsub` callback: TIMEOUT 1.2 ms after `hardAbort()`, marks 0.
- SOFT is not affected: one raise.

**Sources, logs and probes** (the v5 "Evidence" column).

review probe: `r2-break/logs/cascade-win.log`, `cascadeS-alma8.log`, `cascadeM-alma8.log`, `cascade-alma8.log`, `cobalt-depth.log`; prototype: `PH/logs/shapes-base-rel.log`, `shapes-alma-base-rel.log`, `cascade-cap-win.log`

**Elsewhere in v5.**

- §1.1, "Hard abort" (line 38): A Lua error took up to 2.75 s, and 3.37 s with the cap exhausted (F65, F66).
- §2.3 item 13 (line 145): Without D49 it costs one raise per `pcall` frame: up to 2.75 s on AlmaLinux 8, and 3.34–3.37 s with the cap exhausted (item 29, F65).
- §2.3 item 29 (line 178): 120 coroutines of 16,000 nested `pcall` frames behind `table.sort` comparators need 1,936,122 raises: up to 2.66 s on AlmaLinux 8 (2.75 s for the `gsub` variant `cascadeM_120`), and 3.34–3.37 s with the cap exhausted.
- §6.1 13q, `cascadeS_120` (line 1270): Without D49: 1,936,122 hook calls, 1.74–1.81 s on Windows and 2.50–2.66 s on AlmaLinux 8.
- §7 D49, default (line 1581): Each C frame then costs at most two throws, 1.05–1.85 µs per C frame in all: `cascadeS_120` ends 9.7–11.8 ms after HARD or CLOSE (without D49: 1.74–2.66 s), no message handler runs, and no regression case changes its status.
- §7 D49, alternative (a) (line 1581): `cascadeS_120` and `cascadeM_120` take 1.74–1.84 s on Windows and 2.50–2.75 s on AlmaLinux 8. CC:T interrupts the worker at 1.5 s, so the computer shows `An internal error occurred`, and abandons it at 3 s; with the cap exhausted, the test machine already passes the 3 s abandonment (3.34–3.37 s on AlmaLinux 8, F65). §1.1 and §2.3 item 13 then say "after one raise per `pcall` frame on a stack that cannot yield: up to 2.75 s on AlmaLinux 8, and 3.37 s with the 64 MiB cap exhausted".

- (v6) The row names `cascadeM_120`, and D49 (a) cites it by that name.

See also: E-F51, E-F66.

## E-F66

Fact F66 (§3.2 of the specification). v5 row: line 238.

**Fact text of the v5 row.**

**The abort error (D49) ends the prototype's shapes within 14 ms on a 1 MiB thread and changes no other outcome.** `luaJIT_abort` throws status 7. Only the outermost `pcall` or `xpcall` frame of the C frame where it is thrown catches it, and no message handler runs. The hook re-arms, so each C frame costs at most two throws: one that its outermost `pcall` catches, and one that leaves it.

- `cascade1_8000`, `cascadeS_120` and `cascadeM_120` end ABORTED 0.097–11.9 ms after HARD or CLOSE on Windows (release and assert) and AlmaLinux 8 (release and assert, main thread; `cascade1_8000` and `cascadeS_120` also on a 1 MiB thread), and 0.28–20.5 ms under ASan and UBSan on Ubuntu 26.04. Hook calls: 2, 243 and 243 (without D49: 8,001; 1,936,122; 1,936,122).
- `cascadeM_120` cannot run on a 1 MiB thread on any build: its 120 nested `gsub` calls overflow the native stack during setup, before the request. It needs S6b's C-stack guard.
- The `xpcall`, `coroutine.wrap`, `load`, pattern and stack-window shapes under deep `pcall` nests end ABORTED within 12.0 ms on Windows and AlmaLinux 8. No message handler runs: 4,000 nested `xpcall`s give 5 hook calls (without D49: 4,004). `coroutine.wrap` re-raises the abort error as it is: `cascadeW_120` gives 123 hook calls (without the `wrap` hunk: 243).
- Under an exhausted cap, the interned value keeps the throw at 8.8–11.4 ms (F51).
- No status changes in 358 regression cases per Windows build, release and assert (the writer's 53 cases and the breaker's 43 runs included). The differences in output are run-to-run variation or a cut by the 30 s case timeout, as on the build without D49. On AlmaLinux 8, 148 bios cases differ only where a request races the end of the program (`winload3`), as on the build without D49. `run-harnesses.sh` reports ALL PASSED on Windows with the regenerated patch files. No new compiler warning.
- The third review's shapes held as well: `xpcall` handlers that raise, loop, nest or resume coroutines during the abort; chains of up to 140 boundaries of 14 kinds with 50–500 `pcall`s each; SOFT then HARD over such chains; the D47 window at the headroom size inside a `gsub` callback; 3,000 coroutines resumed through `pcall(coroutine.resume)`. Each ended ABORTED 0.02–2.5 ms after the request, with 0 host calls after `aborting`, `cm_free` 0 and no ASSERT on the assert build (review probe: `r3-break/logs/b1-ha-rel.log`, `b1-ha-assert.log`, `mix-ha-rel.log`, `softhard-ha-rel.log`, `softhard-ha-assert.log`, `window2-ha-rel.log`, `window2-ha-assert.log`, `co-chain-ha-rel.log`, `r3_unit-rel.log`).
- Cost: 1.05 µs (Windows) and 1.85 µs (AlmaLinux 8) per C frame. The C stack bounds the C frames: on a 1 MiB thread, 4,000 nested `sort` comparators fit and 5,000 overflow during setup. On an 8 MiB thread, 8,000 and 16,000 nested comparators take 14.6 ms and 29.4 ms on AlmaLinux 8 (`cascadeCC`). That holds when each C frame holds a `pcall` frame. A throw through C frames that hold no `pcall` frame costs O(k²) in the search phase, with or without D49: SEH and DWARF call the personality routine once per VM frame, and each call walks the Lua frames from `L->base` again (`err_unwind`, `lj_err.c:109-111`; the SEH and DWARF calls at `:279` and `:448`). 4,000 nested `sort` comparators without `pcall` end 98–101 ms after HARD on Windows, 103–110 ms on AlmaLinux 8 (also on a 1 MiB thread) and 171–175 ms under ASan and UBSan. With two plain Lua frames per level, the same depth takes 94–100 ms on Windows and AlmaLinux 8. A plain `error()` through the same frames takes 73 ms. Under ASan the cost per throw also grows with the depth of the native stack (4,000 comparators with a `pcall` each: 130–139 ms).

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `PH/RESULT.md` §4–§7; `PH/logs/shapes-ha-rel.log`, `shapes-ha-assert.log`, `shapes-alma-ha-rel.log`, `shapes-alma-ha-assert.log`, `shapes-ubu-ha-assert-san.log`, `shapes-table.txt`, `cascade-cap-win.log`, `cascadeCC-alma8.log`, `ha_unit-ha-rel.log`, `wrap-count-win.log`, `reg-diff-rel.txt`, `reg-diff-assert.txt`, `reg-diff-alma-rel.txt`, `reg-diff-alma-assert.txt`, `harness-win-regen5.log`; review probe: `r3-break/logs/nest-ha-rel.log`, `nest-ha-rel-rep.log`, `nest-ha-assert.log`, `nest-base-rel.log`, `nest-alma.log`, `nest-ubu.log`, `nest-err-ha-rel.log`, `r3-verify-break/logs/vnest-win.log`, `vnest-alma.log`, `r3-c-luajit/logs/cascadeNM-win.log`, `cascadeNM-alma8.log` (no `pcall`)

**Elsewhere in v5.**

- §1.1, "Hard abort" (line 38): On a 1 MiB thread, the prototype's shapes then end 0.1–14 ms after the request (16,000 nested comparators on an 8 MiB thread: 29 ms). […] One shape ends just above 100 ms until S6b's C-stack guard: one throw through 4,000 nested `table.sort` comparators with no `pcall` takes 98–110 ms, as any error does (F66).
- §2.3 item 13 (line 145): On a stack that cannot yield, it holds with D49: the abort costs at most two throws per C frame, and on a 1 MiB thread the prototype's shapes end 0.1–14 ms after the request (F66, F69). A throw through k C frames that hold no `pcall` frame costs O(k²), as for any error, so 4,000 nested comparators without `pcall` take 98–110 ms, slightly over the bound, until S6b's C-stack guard.
- §4.2, "Probe" (line 466): With D49, the guard under 4,000 nested `xpcall`s in a comparator (`ha_xpcall_guard`) ends ABORTED 0.06–0.33 ms after HARD, with 4 hook calls (without D49: 4,004; prototype: `PH/logs/shapes-ha-rel.log`, `shapes-alma-ha-rel.log`).
- §4.7 path G, step 1 (line 777): the `gsub` form is `cascade1_8000`, F65 and F66
- §4.10, "Built together" (line 919): The D49 prototype rebuilt that combination with its own hunk on Windows (release and assert), on AlmaLinux 8 (release and assert) and on Ubuntu 26.04 (assert, with ASan and UBSan for its bios shapes and its unit check). `run-harnesses.sh` reported ALL PASSED on Windows with its regenerated patch files (F66).
- §4.11 (line 982): **How each caller reports it** (the prototype's unit check `PH/m/ha_unit.c`, 19 chunks: release, assert, and the assert build under ASan and UBSan on Ubuntu 26.04, with identical output):
- §6.1 13q (line 1247): Under ASan and UBSan, the six `PH` shapes below (`cascadeS_120` to `load_reader_nest`) took at most 20.5 ms (`PH/logs/shapes-ubu-ha-assert-san.log`) and `fmt_chain` at most 0.21 ms. `FP` ran every 13q and 13r case under ASan and UBSan on Ubuntu 26.04, on the main thread and on a 1 MiB thread: the six `PH` shapes took at most 24.8 ms, `fmt_chain` 0.30 ms, `sort_resume_fmt` 0.53 ms, `format_pcall` 1.04 ms and `format_pcall_29k` 0.26 ms (`FP/logs/qrsum-ubu.txt`).
- §6.1 13q, `cascadeS_120` (line 1270): HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, marks 0. The hook calls are printed (prototype: 243).
- §6.1 13q, `cascadeW_120` (line 1271): HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 130 hook calls (prototype: 123; without the `wrap` re-raise: 243; without D49: 1,936,002).
- §6.1 13q, `xpcall_nest` (line 1287): HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (prototype: 5; without D49: 4,004).
- §6.1 13q, `xpcall_guard` (line 1288): HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (prototype: 4; without D49: 4,004).
- §6.1 13q, `load_string_nest` (line 1302): HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (prototype: 2; without D49: 8,001).
- §6.1 13q, `load_reader_nest` (line 1322): HARD 100 ms after the gate: ABORTED within 100 ms, marks 0, at most 10 hook calls (prototype: 2; without D49: 8,002).
- §6.1 13q (line 1323): The prototype ran these shapes with HARD and with CLOSE, release and assert, on Windows and AlmaLinux 8 (`PH/logs/shapes-ha-rel.log`, `shapes-ha-assert.log`, `shapes-alma-ha-rel.log`, `shapes-alma-ha-assert.log`) and under ASan and UBSan on Ubuntu 26.04 (`shapes-ubu-ha-assert-san.log`). Its bios have comments and `t.n()` in place of `t.nop()`; the shapes are the same.
- §7 D49, default (line 1581): Each C frame then costs at most two throws, 1.05–1.85 µs per C frame in all: `cascadeS_120` ends 9.7–11.8 ms after HARD or CLOSE (without D49: 1.74–2.66 s), no message handler runs, and no regression case changes its status. On a 1 MiB worker the C stack holds at most about 4,000–5,000 C frames. The cost of 1.05–1.85 µs per C frame holds when each C frame holds a `pcall` frame; 4,000–5,000 such C frames then cost at most about 7.5–9.2 ms on AlmaLinux 8. A throw through C frames that hold no `pcall` frame costs O(k²) in the search phase, with or without D49: 4,000 nested `sort` comparators without `pcall` end 98–101 ms after HARD on Windows, 103–110 ms on AlmaLinux 8 (also on a 1 MiB thread) and 171–175 ms under ASan and UBSan; a plain `error()` through the same frames takes 73 ms (F66).
- §7 D49, alternative (f) (line 1581): The innermost `pcall` catches it, an `xpcall` handler runs Lua code during the abort, and `cascadeW_120` costs 243 throws instead of 123.
- §9, risk "A hard abort on a stack that cannot yield is caught by …" (line 1714): The C stack bounds the C frames: about 4,000–5,000 on a 1 MiB worker. A throw through C frames that hold no `pcall` frame costs a search quadratic in them, with or without D49, as for any error: 4,000 nested `sort` comparators without `pcall` end 98–101 ms after HARD on Windows, 103–110 ms on AlmaLinux 8 and 171–175 ms under ASan and UBSan; a plain `error()` through the same frames takes 73 ms (F66).
- §9, risk "D49 changes LuaJIT's unwinder." (line 1715): The prototype's unit check covers every caller (`lua_pcall`, `lua_cpcall`, `lua_resume`, `coroutine.resume`, `coroutine.wrap`, `load`), and no status changed in 358 regression cases per Windows build (F66).
- §9, risk "Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes …" (line 1721): The round-2 review built D39, D47 and D48 together, the D49 prototype built all four, and the prototypes `YG` and `FP` added D50's polls on Windows, AlmaLinux 8 and Ubuntu 26.04 (§4.10, §4.11, §4.12); step 1 builds all five in the repository.
- §9, risk "Hook yields and hook errors on Linux x64 unwind through …" (line 1726): The D49 prototype ran hook yields, hook errors and abort errors on Ubuntu 26.04 under ASan and UBSan (its bios shapes and its unit check), with no report (F66).

See also: E-F51, E-F65, E-F69.

## E-F67

Fact F67 (§3.2 of the specification). v5 row: line 239.

**Fact text of the v5 row.**

**A fast function that tail-calls itself through its own metamethod ignores every request.** `tostring`'s C fallback finds `__tostring`, puts it in the callable slot and returns `FFH_TAILCALL`; `ffh_pairs` does the same for `__pairs` and `__ipairs` (LUA52COMPAT). When the metamethod is the function itself (`__tostring = tostring`), or `__call = tostring` with `__tostring = o`, the VM tail-calls it again, forever. No bytecode runs, so the count hook never runs, and no C function polls. These are the only two `FFH_TAILCALL` returns.

- HARD and CLOSE: no end 3 s after the request, 0 hook runs; SOFT: no end within 60 s. The same on every build probed, with and without the bios-only hook yield, in a Lua-created coroutine, in a `sort` comparator and as `coroutine.wrap(tostring)`. Plain `luajit` loops too. Under CC:T the worker spins for good.
- With a poll at the start of the two C fallbacks (D50): every shape ends ABORTED 0.023–0.040 ms after HARD or CLOSE on Windows (release and assert) and 0.037–0.043 ms on AlmaLinux 8 (0.085–0.333 ms on a 1 MiB thread), with 2 hook runs. SOFT gives the soft-abort error at the first Lua frame: `false|bios.lua:3: Too long without yielding` for `pcall(tostring, o)` on line 3, and `false|Too long without yielding` when the coroutine has no Lua frame (as F61). The full Windows regression shows no other change.
- Cobalt raises `stack overflow` at once, with no request: `false|bios.lua:3: stack overflow` for `pcall(tostring, o)` and `pcall(pairs, o)`, and `false|bios.lua:7: stack overflow` for the `__call` shape, 0.5–18.2 ms after the step starts. Cobalt reads no `__ipairs`, so `pcall(ipairs, o)` returns `true` and its iterator. Under CC:T, LuaJIT spins until the soft abort at 7 s, a planned deviation (§2.2).

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lib_base.c:87-102`, `:328-340` (`FFH_TAILCALL` at `:94`, `:335`); prototype: `YG/RESULT.md` §6, `YG/ffpoll.diff`, `YG/logs/atk-{ha,yg,ygff}-{rel,assert}.log` (`ffloop_*`), `YG/logs/ffloop-alma.log`, `YG/logs/cmp-{reg,r3,atk}-ff-{rel,assert}.txt`; Cobalt: review probe: `r4-javaparity/CobaltR4.java`, `ff_none.log`, `ff_soft.log`, `r4-verify-javaparity/ff_none.log` (`Cob/lib/BaseLib.java:203-206`, `:223-231`, `:234-237`)

**Elsewhere in v5.**

- §2.2, row "A fast function that tail-calls itself through its own …" (line 119): **Planned deviation:** Cobalt raises `false|bios.lua:3: stack overflow` at once, with no request (review probe: `r4-javaparity/ff_none.log`).
- §4.12, "Why these three" (line 1066) (restatement): `ffh_pairs` and `tostring`'s fallback hold the only `FFH_TAILCALL` returns of LuaJIT's C fallbacks (`lib_base.c:94`, `:335`). Each puts the metamethod in the callable slot and returns. When the metamethod is the function itself, the VM calls it again with no bytecode between the calls (F67).
- §4.12, "Results" (line 1072): Every probed fast-function shape ends ABORTED 0.023–0.043 ms after HARD or CLOSE, and 0.085–0.333 ms on a 1 MiB thread (F67). Every probed `format` shape ends ABORTED at its next conversion: 0.2–8.9 ms for 7,990 `table.maxn` calls, where it took 23.6–38.2 s without the poll (F70). The regressions of `YG` and `FP` change nothing but these shapes and the SOFT line inside `format` (F67, F70).
- §5, row "a request while `tostring`, `pairs` or `ipairs` calls …" (line 1108), Cobalt cell, first sentence (restatement; the entry holds the second sentence already): Cobalt raises `stack overflow` at once, with no request: `false\|bios.lua:3: stack overflow` for `pcall(tostring, o)` and `pcall(pairs, o)`, and `false\|bios.lua:7: stack overflow` for the `__call` shape.
- §5, row "a request while `tostring`, `pairs` or `ipairs` calls …" (line 1108): Cobalt reads no `__ipairs`, so `pcall(ipairs, o)` returns `true` and its iterator (planned deviation; review probe: `r4-javaparity/ff_none.log`, `ff_soft.log`)
- §6.1 13r, `ffloop_call` (line 1411): HARD and CLOSE: ABORTED within 100 ms of the request, at most 10 hook calls (prototype: 2). […] Without D50 every run hangs with 0 hook calls, and the case watchdog fails it (prototype: `YG/logs/atk-ygff-rel.log`, `atk-ygff-assert.log`; without D50: `atk-yg-rel.log`, `atk-yg-assert.log`; `FP/logs/qrtable.md` on every platform).
- §7 D50, default (line 1582): The fallback poll ends every probed fast-function loop 0.023–0.043 ms after HARD or CLOSE (0.085–0.333 ms on a 1 MiB thread), and SOFT then gives the soft-abort error (F67). […] The regressions of `YG` and `FP` show no other change.
- (v6) Cobalt's limit (fifth review, java-parity-2). Cobalt raises `stack overflow` from a counter: every `Dispatch` call runs `DebugState.pushJavaInfo`, which throws `LuaError("stack overflow")` when the count reaches `MAX_JAVA_SIZE` = 200 (`Cob/debug/DebugState.java:62`, `:129-130`; `Cob/function/Dispatch.java:69`, `:92`, `:115`, `:138`, `:161`). On a 1 MiB thread `ffloop_tostring` gives `false|bios.lua:3: stack overflow`; a Lua `__tostring` chain stops at depth 98 and nested `pcall` at depth 99, on 1 MiB and on 256 KiB; only a 256 KiB stack gives `vm error: java.lang.StackOverflowError`. CC:T's workers use the default thread stack (`cct-src/.../util/ThreadUtils.java:78`) (review probe: `r5-javaparity/CobaltR5.java`, `cobalt-r5-xss.log`, `cobalt-r5.log`; `r5-verify-javaparity/v-1m.log`, `v-256k.log`). D50 (d) cites it.
- (v6) The row is shorter; the text above holds v5's. The sweeps measured the fast-function loops again on `FP`'s build: 0.022–0.045 ms after HARD (`S1` to `S4`; `C/TABLE.md` §2).

## E-F68

Fact F68 (§3.2 of the specification). v5 row: line 240.

**Fact text of the v5 row.**

**`table.concat` of numbers with a large exponent runs up to 49 s with no poll.** `table.concat` formats each number with `lj_strfmt_putfnum(sb, STRFMT_G14, …)`. Patch 05 makes that a round trip: format `%.15g`, scan it back with `lj_strscan_scan`, and use `%.17g` if the value differs. The scan of a 15-digit text with an exponent near ±300 takes 20–29 µs, against 0.09 µs for `0.333333333333333`.

- One call over 2,000,000 copies of `1.7976931348623157e308` runs 46.4 s, then fails with `not enough memory` at the final copy. HARD and CLOSE are served 41.9–49.2 s after the request on Windows and AlmaLinux 8 (main thread and 1 MiB thread), with and without the bios-only hook yield.
- The other C-only calls measured take less than 0.3 s: `table.concat` of 1,048,576 copies of `1/3` (HARD to return 188–294 ms), a 30 MB `string.rep` (66–69 ms). One exception: a concatenation with C `__concat` calls, up to 1.85 s (BC_CAT, 197 calls, F71). `table.sort` with the default comparator, `string.gsub` and `string.format` poll (patch 07, D50): 0.02–0.14 ms after HARD for the first two, and at the next conversion for `string.format` (F70).
- CC:T interrupts the worker 1.5 s after the hard abort and abandons it at 3 s (`CT:534-545`). Cobalt does not poll in `table.concat` either, but the same call takes 0.97 s, and HARD returns 0.93–0.99 s after the request (review probe: `r4-javaparity/concat_none.log`, `concat_hard.log`). **Planned deviation until S6b.**

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `YG/RESULT.md` §5.2 and §7, `YG/bios-atk/numcause.lua`, `numcost.lua`, `cwork.lua.in`, `clat_*.lua`; `YG/logs/numcause-yg-rel.log`, `cwork-first-yg-rel.log`, `clat-maxdbl-win.log`, `clat-alma.log`; Cobalt: review probe: `r4-javaparity/concat_none.log`, `concat_hard.log`, `r4-verify-javaparity/concat_hard.log` (`Cob/lib/TableLib.java:160-174`)

**Elsewhere in v5.**

- §1.1, "Known gaps" (line 41): `table.concat` of numbers with a large exponent runs up to 49 s in one call with no poll, so CC:T abandons the worker after 3 s.
- §2.2, row "`table.concat` of numbers with a large exponent (F68)" (line 118): One call formats each number with patch 05's round trip, 20–29 µs per number, and never polls. 2,000,000 copies of `1.7976931348623157e308` run 42–49 s; HARD and CLOSE wait for the call, and CC:T abandons the worker after 3 s. Cobalt does not poll in `table.concat` either, but the same call takes 0.97 s, and HARD returns 0.93–0.99 s after the request (review probe: `r4-javaparity/concat_none.log`, `concat_hard.log`).
- §2.3 item 30 (line 181): `table.concat` of numbers with a large exponent runs 42–49 s in one call. DESIGN.md:211 ("any single linear C operation stays well under 0.5 s") does not hold for it, and PLAN.md:111's inventory rule (anything worse than O(bytes touched) must poll) misses it: the call is linear, at 20–29 µs per number.
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): The 64 MiB cap bounds C library work, but not always below 3 s: `table.concat` of 2,000,000 numbers with a large exponent runs 42–49 s, because patch 05's round trip costs 20–29 µs per number (F68). […] The other C-only calls measured take less than 0.3 s (F68), except one concatenation with C `__concat` calls: up to 1.85 s (BC_CAT, 197 calls, F71), below the 3 s abandonment in every run; D50's S6b `table.concat` poll cuts its slowest shape.
- §9, risk "A loop that runs no bytecode and reaches no poll ignores …" (line 1717): The prototype `YG` listed every C caller of Lua in the curated state and timed the C-only calls (F69, F68); the prototype `FP` listed every C loop that calls a callable per iteration and timed what stays unpolled (F71).
- (v6, the title) v5's title "runs up to 49 s" gave the time from the request to the return (41.9–49.2 s) as the run time of the call, which is 46.4 s. The v6 title names the time after HARD, and its worst value is the sweep's larger shape below.
- (v6, the fifth review: java-parity-1 and consistency-4) v5's "One exception" missed a second one, `table.sort` with a C comparator, up to 0.56 s between two polls (`FP/logs/stsum-win.txt`, `sort_pcall_frac.lua 2@6700`, fp-assert, 557.059 ms; `stsum-alma.txt` 303.940 ms). After the sweep's polls both stretches end within one step (F74), so v6 drops the list of exceptions.
- (v6, the sweep, row 5) 4,194,304 copies of `1e308` (25.4 µs each): about 2.8 million conversions, then `not enough memory` when the buffer must grow past 16 MiB. 88,435 ms Windows assert, 83,050 ms Windows rel, 82,726 ms AlmaLinux 8 rel (`S3`); 82,008, 81,910 and 74,118 ms (`S2`); again 82,075 ms Windows rel (`C/logs/rr-win-rel.log`). F68's own shape (2,000,000 copies of the largest double): 41.6–48.9 s (`S1`, `S3`, `S4`). Cobalt: 0.93–1.41 s (review 4, `S2`, `S3`).
- (v6, the sweep, row 9) A trace that makes many `table.concat` calls: a function trace of 100 calls over 1,048,576 copies of `1/3`, 28,641 ms Windows rel, 28,463 ms Windows assert, 21,250 ms AlmaLinux 8 rel (`S4`); the F68 shape compiled, 81,448 ms (`S3`). (v7) Cobalt (no JIT) ends the shape after the call in flight: 501 ms (`S4/logs/cobalt.log`).
- (v6, the sweep's prototype) Request → return of `cm_resume`, fp against sp (`SP/RESULT.md` §5; `SP/logs/mt-{fp,sp}-{rel,assert}.log`, `lmt-*.log`, `flmt-*.log`): `C/rr_f68_concat_1e308_4m.lua` HARD fp 87.11 s (rel) and 82.29 s (assert), sp 0.056 and 0.058 ms, CLOSE fp 84.90 and 81.75 s, sp 0.044 and 0.033 ms; `S4/k_f68_concat_2m.lua` fp ERROR `not enough memory` 46.16 and 44.51 s, sp ABORTED 0.045 and 0.034 ms; AlmaLinux 8 fp ERROR 39.26–39.88 s, sp 0.033–0.066 ms; Ubuntu ASan fp ERROR 42.31–42.98 s, sp 0.108–0.264 ms; `YG/bios-atk/clat_concat_maxdbl.lua` fp 47.16 and 44.50 s, sp 0.058 and 0.050 ms; compiled: `S3/jit_concat_1e308.lua` fp 86.07 and 81.82 s, sp 0.043 and 0.039 ms, `S4/jit_concat_100.lua` fp 20.92–28.93 s, sp 0.027–0.53 ms on every platform. The worst value of the v6 row is 88 s (`S3`, 88,435 ms).
- (v6) Regression: `h_concat_big` (`table.concat` of 2,000,000 `'ab'` under `pcall`, HARD at 50 ms) fp 1 hook run, 9.2–13.4 ms after the request; sp 2 hook runs, 0.019–0.037 ms (`SP/RESULT.md` §4.3).

See also: E-F70, E-F71.

## E-F69

Fact F69 (§3.2 of the specification). v5 row: line 241.

**Fact text of the v5 row.**

**The bios-only hook yield closes F55 and changes no other status.** `cm_hook` yields only when `L` is the bios coroutine (§4.2); in every other coroutine it throws the abort error.

- `fmt_chain` with 7,990 arguments and three levels: without the change, a hang (25.9–26.3 million hook runs in 30 s on Windows; killed at 90 s on AlmaLinux 8); with it, ABORTED with 2 hook runs, 0.030–0.036 ms after HARD or CLOSE on Windows, 0.029–0.039 ms on AlmaLinux 8 (0.066–0.079 ms on a 1 MiB thread), release and assert, and 0.12–0.21 ms under ASan and UBSan.
- Hook runs drop where a C function or a Lua caller resumed a hook-yielded coroutine: `cat_wrap` 150 → 2, `h_sort_wrap_chain` 367 → 62, `a_sort_resume_fmt` 7,995 → 5. They rise where a Lua-created coroutine loops under `pcall`, because two throws replace one hook yield: 120 coroutines of 16,000 `pcall` frames, 122 → 242, in 8.8–9.3 ms on Windows and 9.4–14.0 ms on AlmaLinux 8 beside other load, also on a 1 MiB thread (before: 9.2–10.3 ms and 9.5–12.3 ms). `cascadeS_120` (243) and `cascadeW_120` (123) keep their counts.
- Regression, release and assert: 358 + 220 cases per Windows build and 148 + 174 per AlmaLinux 8 build (main thread and 1 MiB thread); the same Linux cases under ASan and UBSan on Ubuntu 26.04 (assert build). The only status change that reruns confirm is the fixed hang; every other difference is run-to-run variation or a race with the end of the program, with the same outcome sets in serial reruns. No sanitizer report, except a native stack overflow during the setup of the same 8 runs on a 1 MiB thread with and without the change (S6b's C-stack guard). 0 host calls after `aborting` in every Windows run. `cm_free` returned 0 in all 7,925 runs that printed it.
- No C function in the curated state catches the abort error and keeps resuming a coroutine. Three C loops call Lua and go on when the callback is a catching C function (`pcall`, `xpcall`, `coroutine.resume`): `table.sort` and `string.gsub` until their next poll, and, in this prototype, `string.format` until its last argument (`a_format_pcall`: 7,991 hook runs, 7.9–10.6 ms on Windows). D50's format poll stops `string.format` at its next conversion (3 hook runs, F70).
- The fourth review's shapes held on this design as well: SOFT, HARD and CLOSE in close succession over 8 bios and 6 request lists (96 runs; at most 0.059 ms after the request, except `load` of a 24 MB string, 0.10–4.43 ms); a C-only `table.sort` tree, which `sort`'s polls cut 0.10–0.25 ms after the request; mixed chains of `format`, `wrap`, `load` readers, `sort` and `gsub`; requests that race the start of `cm_resume` (1,000 fresh machines per bit set, 18–77 µs) or `cm_load`. Each ended ABORTED with 0 host calls after `aborting` and `cm_free` 0; a SOFT was never lost.
- Lua code cannot resume the bios coroutine: whenever Lua code runs, it is running, or normal when it has resumed another coroutine, and `coroutine.resume` refuses both (`ffh_resume`, `lib_base.c:619-623`).
- The soft abort is unchanged: the change sits inside the hard-abort branch.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `YG/RESULT.md` §1–§5 and §8, `YG/machine_yg-vs-ha.diff`, `YG/machine_yg2-vs-yg.diff`, `YG/logs/keytable-r3.txt`, `keytable-atk.txt`, `cmp-*.txt`, `rerun-flaky.log`, `alma-rerun-rel.log`, `lr3-lxha1m-alma-yg-assert.log`, `lr3-lxha-alma-yg-rel.log`; review probe: `r3-break/m/machine_r3.c`, `r3-break/logs/fmt-chain-r3-rel.log`, `cases-r3-rel.log`, `cases-r3-assert.log`, `shapes-r3-rel.log`, `r3-verify-break/logs/vfmt-vfix-rel.log`, `vco.log`; `r4-break/logs/s3-v4-rel.log`, `s3-v4-assert.log`, `sorttree-v4.log`, `mix-v4.log`, `race-v4.log`, `race-load-v4.log`

**Elsewhere in v5.**

- §1.1, "Hard abort" (line 38): On a 1 MiB thread, the prototype's shapes then end 0.1–14 ms after the request (16,000 nested comparators on an 8 MiB thread: 29 ms).
- §2.3 item 13 (line 145): On a stack that cannot yield, it holds with D49: the abort costs at most two throws per C frame, and on a 1 MiB thread the prototype's shapes end 0.1–14 ms after the request (F66, F69).
- §4.2, "The bios-only yield (I20, F55, F69)" (line 439): Nested `string.format` calls with `coroutine.wrap` `__tostring` functions then end 0.03 ms after HARD or CLOSE, where they ran for hours.
- §4.2, "Where `co_L` is written" (line 441): A store in `load_body` step 7 behaves the same before S4 (prototype: `YG/machine_yg2-vs-yg.diff`; the Windows regression gives the same results for both stores, `YG/logs/cmp-reg-yg2-rel.txt`, `cmp-r3-yg2-rel.txt`, `cmp-reg-yg2-assert.txt`, `cmp-r3-yg2-assert.txt`).
- §4.2, "Probe" (line 466): With the bios-only yield, `a_load_host_ws` still ends ABORTED through the guard, 0.024 ms after HARD with 0 hook runs and 0 host calls after `aborting` (prototype: `YG/logs/reg-yg-rel.log`).
- §4.7 path H, step 4 (line 787): `resume_body` maps the YIELD to ABORTED: 2 hook runs in all.
- §4.7 path H, step 5 (line 788): 5. Without the bios-only yield, each wrap hook-yielded, and each `__tostring` call resumed it for one more bytecode (F55): 26 million hook runs in 30 s, and no end (F69).
- §6.1 13q (line 1247): Under ASan and UBSan, the six `PH` shapes below (`cascadeS_120` to `load_reader_nest`) took at most 20.5 ms (`PH/logs/shapes-ubu-ha-assert-san.log`) and `fmt_chain` at most 0.21 ms. `FP` ran every 13q and 13r case under ASan and UBSan on Ubuntu 26.04, on the main thread and on a 1 MiB thread: the six `PH` shapes took at most 24.8 ms, `fmt_chain` 0.30 ms, `sort_resume_fmt` 0.53 ms, `format_pcall` 1.04 ms and `format_pcall_29k` 0.26 ms (`FP/logs/qrsum-ubu.txt`).
- §6.1 13q, `fmt_chain` (line 1324): `fmt_chain` (F55, I20): nested `string.format` calls whose `__tostring` functions are `coroutine.wrap` functions, 7,990 arguments per call and three levels (the third review's `fmt_chain.lua` with N = 7,990 and D = 3):
- §6.1 13q, `fmt_chain` (line 1346): HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls (prototype: 2), and no host call after the gate. […] Without the bios-only yield, neither request ends the run (25.9–26.3 million hook runs in 30 s on Windows), and the case watchdog fails it (prototype: `YG/logs/keytable-r3.txt`; review probe: `r3-break/logs/fmt-chain-*.log`).
- §6.1 13q, `sort_resume_fmt` (line 1347): `sort_resume_fmt` (I20): `coroutine.resume` as a `sort` comparator, over coroutines that run `string.format` with a `wrap` `__tostring` (`YG/bios-atk/a_sort_resume_fmt.lua` without its two comment lines):
- §6.1 13q, `sort_resume_fmt` (line 1359): HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms, at most 10 hook calls (prototype: 5; without the bios-only yield: 7,995).
- §6.1 13q, `format_pcall` (line 1360): `format_pcall` (D50's format poll, F70): `string.format` of 7,990 objects whose `__tostring` is `pcall` and whose `__call` loops (`YG/bios-atk/a_format_pcall.lua` without its two comment lines):
- §6.1 13q, `format_pcall` (line 1372): Without the poll, `format` makes all 7,990 `__tostring` calls, and each one throws at its first bytecode: 7,991 hook runs, 7.6–15.2 ms on Windows and AlmaLinux 8, 201–224 ms under ASan (`FP/logs/qrtable.md`).
- §9, risk "A C library function, or a concatenation through `__concat` …" (line 1713): Without the bios-only yield, nested `string.format` calls with `wrap` `__tostring` functions ran for hours; with it, 0.03 ms (Tier 0 13q `fmt_chain`).
- §9, risk "A loop that runs no bytecode and reaches no poll ignores …" (line 1717): The prototype `YG` listed every C caller of Lua in the curated state and timed the C-only calls (F69, F68); the prototype `FP` listed every C loop that calls a callable per iteration and timed what stays unpolled (F71).
- §9, risk "Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes …" (line 1721): The round-2 review built D39, D47 and D48 together, the D49 prototype built all four, and the prototypes `YG` and `FP` added D50's polls on Windows, AlmaLinux 8 and Ubuntu 26.04 (§4.10, §4.11, §4.12); step 1 builds all five in the repository.
- §9, risk "Hook yields and hook errors on Linux x64 unwind through …" (line 1726): The prototype `YG` ran its Linux regression with the bios-only yield on AlmaLinux 8 and under ASan and UBSan on Ubuntu 26.04, with no report but a native stack overflow during the setup of 8 runs on a 1 MiB thread (F69).

See also: E-F55, E-F66, E-F70.

## E-F70

Fact F70 (§3.2 of the specification). v5 row: line 242.

**Fact text of the v5 row.**

**`string.format` with a C `__tostring` makes one unpolled C call per `%s` argument; D50's format poll ends it at the next conversion.** `lj_strfmt_putarg` calls `__tostring` with `lua_call`, once per `%s` argument, and does not poll. When `__tostring` is a C function (`table.maxn` or `table.concat` over a large table, or `pcall` with a C `__call`), the callee runs no bytecode, so neither the count hook nor a poll runs until `format` returns. A slow number conversion runs no bytecode either. One call takes up to about 29,000 arguments: `unpack` stops at 7,999, and a vararg function that tail-calls itself passes 29,161–30,249 in the probes, depending on stack use.

- Without the poll (the design of the third revision), with the request 100 ms after the gate: 7,990 `table.maxn` calls over 4,194,304 slots (2.9–3.6 ms each) end 23.6–38.2 s after HARD or CLOSE on Windows and AlmaLinux 8, and 54.1–55.2 s under ASan; 29,000 such calls, 89.8–90.3 s; 7,990 `table.concat` calls over 4,194,304 empty strings, 63.5–71.8 s; 7,990 `table.concat` calls over 1,048,576 copies of `1/3` (0.22–0.25 s each), no return 120 s after the request (about 29 min projected); `__tostring = pcall` with `__call = pcall`, 1.08–1.48 s; 29,000 copies of `1.7976931348623157e308` with no metamethod, 0.87–0.93 s. Each run ends with 1 hook run: the hook never ran inside `format`. CC:T abandons the worker after 3 s.
- Cobalt runs on as well. It polls only in the interpreter, in the parser's string reader and in `StringMatch`. After `hardAbort()`: 7,990 `table.maxn` calls 17.9–21.2 s, 29,000 calls 77.4 s, 7,990 `table.concat` calls over 4,194,304 empty strings 107.9–109.4 s.
- With `lj_intr_poll(L)` before each conversion (D50), every shape ends ABORTED at the next conversion, on Windows, AlmaLinux 8 (main thread and 1 MiB thread) and Ubuntu 26.04 under ASan and UBSan: `table.maxn` 0.2–8.9 ms; 29,000 arguments 0.3–3.4 ms; `table.concat` over empty strings 1.2–8.2 ms; `1/3` 0.17–0.18 s (the call in flight); `__call = pcall` 0.21–0.37 ms; 29,000 large numbers 0.034–0.053 ms. Hook runs for the whole run: `a_format_pcall` (Tier 0 13q `format_pcall`) 7,991 → 3, `format_pcall_29k` 29,018 → 20. HARD and CLOSE inside `format` under `pcall`, `xpcall` (the handler never runs), `coroutine.wrap`, `coroutine.resume` and a `sort` comparator end ABORTED 0.25–5.2 ms after the request (without the poll: 29.5–45.1 s), with 0 host calls and 0 marks after `aborting`.
- A soft abort that arrives while `format` makes C calls is raised inside `format`. The message names the line of the `format` call, and a `pcall` around that call catches it: `bios.lua:9:` for a `format` call on line 9. Without the poll, and on Cobalt, `format` finishes first, and the next interpreted instruction raises the abort: `bios.lua:10:`, outside that `pcall`.
- A trace never calls `__tostring` from `format`: `%s` of anything but a string is NYI, so the trace stitches, and `format` runs from the interpreter, where the poll runs. For numbers, a trace calls the `lj_strfmt_putf*` functions directly, with no poll, for one loop iteration at most: the trace tests `intr` at its loop (patch 01). `lj_dispatch_intrpoll` also refuses to run on a trace.
- The poll can reallocate the Lua stack (D47's headroom), so `o` is taken after it. With the poll placed after `o = &L->base[arg++]`, ASan reports `heap-use-after-free` at the first read of `o`. `format` keeps its output in `G->tmpbuf` across the poll, also in its second pass, which LuaJIT's retry does not protect. A hook run that returns normally and calls `lua_pushfstring` or `lua_gc` corrupts the output. A hook run that makes no Lua API call, as `cm_hook`'s normal return does, or that only re-arms, keeps it correct (I21). At the C-stack edge (a 1 MiB thread), the poll's throw path needs as much C stack as a Lua `__tostring` at the same place: one `sort` nesting level (about 225 bytes) more than a hook at a bytecode.
- Regression, release and assert: 358 + 220 + 44 + 95 cases per Windows build, 148 + 174 per AlmaLinux 8 build (main thread and 1 MiB thread), the Linux cases under ASan and UBSan on Ubuntu 26.04, and Tier 0 13q and 13r everywhere. The only differences that serial reruns confirm are the `format` shapes and the SOFT line above. The change causes no sanitizer report and no ASSERT line. `cm_free` returned 0 in every run that printed it.
- Cost: 0–0.2 ns per conversion with no request pending (interpreter, Windows).
- `buffer:putf`, the other caller of `lj_strfmt_putarg`, is unreachable: only `require` loads `string.buffer`, and the curated state does not open the package library. It writes its own buffer, not `G->tmpbuf`.

**Sources, logs and probes** (the v5 "Evidence" column).

(checked) `lj_strfmt.c:368`, `:382`, `:434`, `lib_string.c:710`, `lib_buffer.c:155`, `lj_dispatch.h:150-155`; `Cob/function/LuaInterpreter.java:177`, `Cob/compiler/LuaC.java:205`, `Cob/lib/StringMatch.java:513`, `:528`; prototype: `FP/RESULT.md` §1–§6, `FP/fmtpoll-patch07.diff`, `FP/logs/qrtable.md`, `qrsum-win.txt`, `qrsum-alma.txt`, `qrsum-ubu.txt`, `keytable-pr.txt`, `sfsum-win.txt`, `sfsum-alma.txt`, `cmp-*.txt`, `rerun-win-summary.txt`, `alma-rerun-summary.txt`, `fpbuf-win.log`, `fpbuf-alma-rel.log`, `fpbuf-alma-assert.log`, `fpbuf-ubu-assert-san.log`, `jit-traces.log`, `jit-traces2.log`, `edge-alma-rel.log`, `edge-fine-alma-rel.log`, `edge-ubu-assert-san.log`, `cost-win.log`, `FP/linux/lj_strfmt_bad.c` (the negative control); Cobalt: `FP/logs/cobalt-stretch.log`, `cobalt-soft.log`; review probe: `r4-break/logs/fmt-full-fmt_maxn-v4-rel.log`, `fmt-maxn-29k.log`, `fmt-soft.log`, `cobalt-r4.log`, `fmtpoll2.log`, `r4-verify-break/logs/v_maxn_7990-rel.log`, `v_args.log`, `v_29k.log`

**Elsewhere in v5.**

- §2.2, row "A soft abort while `string.format` makes C calls (a C …" (line 120): **Planned deviation:** Cobalt finishes the `format` call and raises the abort at the next interpreted instruction, outside that `pcall`: `bios.lua:10: …` (prototype: `FP/logs/cobalt-soft.log`; review probe: `r4-break/logs/cobalt-r4.log`).
- §2.3 item 30 (line 182): 7,990 `table.maxn` calls end 23.6–38.2 s after HARD, 29,000 end 89.8–90.3 s after it, and 7,990 `table.concat` calls over 1,048,576 copies of `1/3` do not end within 120 s (about 29 min projected).
- §4.7 path I, step 4 (line 794): 4. **[W]** No `pcall` lies around this `format` call, so `lua_resume` returns `LUAJIT_ERRABORT`, and `resume_body` maps it to ABORTED: 1 hook run, at most one `table.maxn` call after the request.
- §4.7 path I, step 6 (line 796): 6. Without the format poll, `format` made all 7,990 calls first: 23.6–38.2 s after the request (F70).
- §4.12, "Why these three" (line 1066) (restatement): `lj_strfmt_putarg` runs once per conversion of one `string.format` call, which takes up to about 29,000 arguments. With a C `__tostring` (`table.concat`, `table.maxn`, `pcall`) or a slow number conversion, no bytecode runs between the conversions (F70).
- §4.12, "The first statement" (line 1067) (evidence): In `lj_strfmt_putarg` the poll comes before `o` is taken; with the poll after `o = &L->base[arg++]`, ASan reports `heap-use-after-free` when the poll grows the stack (F70).
- §4.12, "Cost" (line 1071): For `string.format`: 0–0.2 ns per conversion in the interpreter, on Windows (F70).
- §4.12, "Results" (line 1072): Every probed fast-function shape ends ABORTED 0.023–0.043 ms after HARD or CLOSE, and 0.085–0.333 ms on a 1 MiB thread (F67). Every probed `format` shape ends ABORTED at its next conversion: 0.2–8.9 ms for 7,990 `table.maxn` calls, where it took 23.6–38.2 s without the poll (F70). The regressions of `YG` and `FP` change nothing but these shapes and the SOFT line inside `format` (F67, F70).
- §5, row "a soft abort while `string.format` makes C calls (a C `__tostring`, or slow number conversions)" (line 1107), Cobalt cell (restatement): raised at the next interpreted instruction after `format` returns, outside that `pcall` (planned deviation)
- §6.1 13q (line 1247): `FP` ran every 13q and 13r case under ASan and UBSan on Ubuntu 26.04, on the main thread and on a 1 MiB thread: the six `PH` shapes took at most 24.8 ms, `fmt_chain` 0.30 ms, `sort_resume_fmt` 0.53 ms, `format_pcall` 1.04 ms and `format_pcall_29k` 0.26 ms (`FP/logs/qrsum-ubu.txt`). Without the format poll, `format_pcall` took 201–224 ms there (review probe: `r4-c-luajit/linux/ubu-y2ff-san.log`; `FP/logs/qr-lxha-ubu-v4-assert-san.log`).
- §6.1 13q, `format_pcall` (line 1360): `format_pcall` (D50's format poll, F70): `string.format` of 7,990 objects whose `__tostring` is `pcall` and whose `__call` loops (`YG/bios-atk/a_format_pcall.lua` without its two comment lines):
- §6.1 13q, `format_pcall` (line 1372): HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls for this bios (prototype: 3 on every build). […] Without the poll, `format` makes all 7,990 `__tostring` calls, and each one throws at its first bytecode: 7,991 hook runs, 7.6–15.2 ms on Windows and AlmaLinux 8, 201–224 ms under ASan (`FP/logs/qrtable.md`).
- §6.1 13q, `format_pcall_29k` (line 1386): HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 30 hook calls (prototype: 20 for the whole run on every build; the count hook also runs while the 29,000 tail calls build the arguments, before the gate). Without the format poll: 29,018 hook runs, 27–51 ms on Windows and AlmaLinux 8 (`FP/logs/qrtable.md`; review probe: `r4-break/logs/format-29k.log`).
- §6.1 13r, `fmt_maxn` (line 1412): `fmt_maxn` (D50's format poll, F70): `string.format` with N `%s` arguments whose `__tostring` is `table.maxn` over 4,194,304 slots (about 3 ms a call, no bytecode):
- §6.1 13r, `fmt_maxn` (line 1428): N = 7990, HARD 100 ms after the gate, and in a second run CLOSE: each ABORTED within 100 ms of the request, at most 10 hook calls (prototype: 1), no `t.report`. Without the format poll, `format` makes all 7,990 `table.maxn` calls first: 23.6–38.2 s after the request on Windows and AlmaLinux 8, and the case watchdog fails the run. […] This checks the planned deviation of §2.2 for `string.format`: Cobalt, and this design without the format poll, give `bios.lua:10: Too long without yielding` (prototype: `FP/logs/qrtable.md`, `qr-fp-rel.log`; review probe: `r4-break/bios/fmt_maxn.lua`, `fmt_maxn_100.lua`, `r4-break/logs/fmt-soft.log`; Cobalt: `r4-break/logs/cobalt-r4.log` `c_fmt_maxn_100.lua`).
- §7 D50, default (line 1582): The format poll ends `string.format` with a C `__tostring` at its next conversion: 7,990 `table.maxn` calls end 0.2–8.9 ms after HARD or CLOSE, where they took 23.6–38.2 s, and 7,990 `table.concat` calls over 1,048,576 copies of `1/3` end with the call in flight (0.17–0.18 s), where they ran for about 29 min (F70). It costs 0–0.2 ns per conversion. […] The regressions of `YG` and `FP` show no other change.
- §7 D50, alternative (c) (line 1582): (c) **No format poll** (text only): `string.format` with a C `__tostring` makes one unpolled C call per `%s` argument, up to about 29,000: 23.6–38.2 s after HARD for 7,990 `table.maxn` calls, 89.8–90.3 s for 29,000, and about 29 min projected for `table.concat` over 1,048,576 copies of `1/3` (F70). […] Cobalt runs on as well (17.9–21.2 s, 77.4 s).
- §9, risk "A C library function, or a concatenation through `__concat` …" (line 1713): C loops whose callback is a catching C function still go on until their next poll: `gsub`, `sort`, and `string.format`, which polls before each conversion (D50; Tier 0 13q `format_pcall`: 3 hook runs, where it made 7,991).
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): `string.format` polls before each conversion (D50): without that poll, 7,990 C `__tostring` calls ran 23.6–38.2 s after HARD (F70).
- §9, risk "Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes …" (line 1721): The round-2 review built D39, D47 and D48 together, the D49 prototype built all four, and the prototypes `YG` and `FP` added D50's polls on Windows, AlmaLinux 8 and Ubuntu 26.04 (§4.10, §4.11, §4.12); step 1 builds all five in the repository.
- §9, risk "D50's format poll runs the hook inside `string.format` …" (line 1722): A probe hook that calls `lua_pushfstring` or `lua_gc` before it returns corrupts the output; `cm_hook`'s normal return and a hook that only re-arms keep it correct (`FP/logs/fpbuf-*.log`).
- §9, risk "Hook yields and hook errors on Linux x64 unwind through …" (line 1726): The prototype `FP` ran it again with the format poll and four more sanitized objects (`lj_strfmt.o` among them): no report caused by the change, a native stack overflow during the setup of 12 runs on a 1 MiB thread, and a vendor UBSan report (`memcpy` of 0 bytes, `lj_buf.h:170`) in one bios with and without the change (F70).
- (v6, the fifth review, consistency-6) Of the six shapes in the third bullet of the fact text above, only `table.maxn` ran on Windows, AlmaLinux 8 (main thread and 1 MiB thread) and Ubuntu 26.04 under ASan and UBSan. 29,000 arguments 0.3–3.4 ms, `table.concat` over empty strings 1.2–8.2 ms, `1/3` 0.17–0.18 s (the call in flight), `__call = pcall` 0.21–0.37 ms and 29,000 large numbers 0.034–0.053 ms ran on Windows only (`FP/RESULT.md:13-17`, `:94`; `FP/reg/linux-qrcases.txt`).
- (v6, the fifth review, consistency-5) D50's "ran for about 29 min" (v5 line 1582, above) is a projection, not a run: the shape did not return within 120 s, and about 29 min is projected from N = 20 (`FP/RESULT.md:15`; the fourth review's finding breaker-4-1: N = 20, 4,460–4,463 ms).
- (v6, the fifth review, native-and-patches-3) `%s` of a non-string calls `recff_nyiu` (`lj_ffrecord.c:1064`). `recff_nyi` (`:162-188`) aborts a trace shorter than `minstitch` (`:165`, `LJ_TRERR_TRACEUV`), stitches only from a Lua call that is not CALLM, CALLMT, RETM or TSETM (`:170-182`), and stops the trace otherwise (`:186`, `LJ_TRLINK_RETURN`). The 13q and 13r shapes call `string.format(f, unpack(args))`, a CALLM, so the recorder stops there; `FP/logs/jit-traces.log` covered only shapes that stitch. Also: `lj_strfmt_putarg` runs once per pass (twice with the retry, `lib_string.c:708-711`), and its loop makes one conversion per iteration (`FP/lj-fp-rel/src/lj_strfmt.c:376`, the poll at `:388`; v7: the build tree has no poll, and its loop is at `lj_strfmt.c:375`).
- (v6) The cost moved to its own fact (F78): this entry keeps FP's measurement (0–0.2 ns per conversion), and E-F78 points here. `buffer:putf` is now in §4.12 "Not covered" only.
- (v6, the fifth review, consistency-2: I21's Tier 0 case) `fmt_i21` (13r `fmt_soft_normal`): 7,990 copies of `1.7976931348623157e308`; SOFT at 50 ms and again at 100 ms (or 150 ms) after the gate. With the design's hook: ERROR `done`, report 1, hooks=2, release and assert. With a hook that calls `lua_pushfstring` and `lua_pop` before its normal return (`m/machine_bad.c`, `PROBE_BAD`): report 2 in every run. A `%s` bios with a C `__tostring` does not detect the violation, because LuaJIT's retry protects pass 1 (review probe: `r5-consistency/skip/bios/fmt_i21.lua`, `logs/fmt-i21-rel.log`, `logs/fmt-i21-100-and-skip-assert.log`, `logs/fmt-soft2-err-rel.log`; `r5-verify-consistency/logs/i21.log`). The same on the sweep's build: report 1 with the design's hook, report 2 with the violating hook, on fp and sp (`SP/RESULT.md` §6; `SP/logs/r5-*.log`, `fr5-sp-*.log`).
- (v6, the fifth review, refuted finding breaker-5-4: shapes that held) On `FP`'s build with the design's machine: `format` inside chains (`pcall` loop, `gsub` callback, `load` reader, `xpcall` handler during an ordinary error, a Lua `__tostring` that runs a 7,990-conversion `format`, `sort` comparator, `wrap` `__tostring`), each with `__tostring = table.maxn` over 4,194,304 slots, with HARD, CLOSE, SOFT+HARD+CLOSE at once at 0, 0.5 and 1 ms spacing, and SOFT first then HARD+CLOSE: every one of 70 runs ABORTED, request → return at most 3.9 ms, 0 host calls and 0 marks after `aborting`, `cm_free` 0, no ASSERT (review probe: `r5-break/logs/chains-rel.log`, `chains-assert.log`, `chains-soft-first.log`). No corrupted output when the hook runs in `format`'s polls and returns normally: 29–37 million repeated SOFT requests, 836 to 22 million hook runs, 0 wrong outputs (`chk-1pass-rel.log`, `chk-2pass-rel.log`, `chk-stack-gc.log`). JIT: a hot loop of compiled formats, then a stitched `pcall(string.format)` with a C `__tostring`: HARD or CLOSE at 100–333 ms, ABORTED 0.025–3.5 ms (`jit-mix.log`). The Lua stack limit: N = 29,150–29,165 vararg arguments to a format with N `%s`: HARD and CLOSE ABORTED within 4.1 ms; SOFT gives `bios.lua:7:`, F61's tail-call position; N ≥ 29,166 overflows in setup (`edge-stk-fine.log`). `cm_free` after ABORTED with 1,048,400 strings 67.5–69.3 ms, with 917,036 tables 14.6–15.1 ms (`free-time.log`).
- (v7, the sixth review, evidence-11) The row states the C-stack edge result again (the poll's throw path needs one `sort` nesting level more than a hook at a bytecode, above), because §4.12 "Not covered" relies on it.

See also: E-F69, E-F71.

## E-F71

Fact F71 (§3.2 of the specification). v5 row: line 243.

**Fact text of the v5 row.**

**After D50, one C loop still makes many unpolled calls: a concatenation with C `__concat` calls.** The C loops in the curated state that call a callable per iteration are `table.sort` (comparator, `__lt`), `string.gsub` (function and table replacement, `__index`), `string.format` (`__tostring`), the `load` reader, an `xpcall` handler, `lj_meta_cat` (BC_CAT) and finalizers. The other call sites are removed (`dofile`, `print`), not opened (`string.buffer`, `package`, `debug`, `jit`) or have no curated caller (`luaL_callmeta`), and `lua_concat` gets only strings and numbers. Finalizers are unreachable: only userdata and cdata have `__gc`, FFI is off, `newproxy` is removed and `io` is not opened. `table.foreach`, `table.foreachi`, `table.remove` and `table.move` are Lua functions, so the hook runs between their calls.

- BC_CAT with a C `__concat`: one instruction makes every metamethod call of the concatenation, up to 197 (198 operands is the parser's limit; 199 give `chunk has too many syntax levels`). `__concat = table.concat` over 4,194,304 empty strings, HARD 1–100 ms after the gate: 1.28–1.42 s after the request on Windows (release and assert), 1.35–1.44 s on the AlmaLinux 8 release build and 1.71–1.85 s on its assert build. `__concat = table.maxn` over 4,194,304 slots: 0.68–1.09 s. Every run ended below CC:T's 3 s abandonment; only the AlmaLinux 8 assert build passed the 1.5 s interrupt. Cobalt took 2.93 s and 0.46 s. The fourth review's alternating layout (`o .. '' .. o .. ''`, 190 operands) makes 95 calls: 0.50–0.65 s.
- `table.sort` with a C comparator or a C `__lt` (v7, the sixth review, native-and-patches-1, in place of v5's reading of at most 8 comparisons, 3 of them costly): by reading `SP/lj-sp-rel/src/lib_table.c:203-266` (polls at `:240`, `:246`, `:248`), at most 11 comparisons fall between two polls. Two 3-element parts make 3 each, then the parent's median of three and its first two partition comparisons make 5. With `string.find` as the comparator over 77 strings (H = 28 MB of 'a', N = 'aaaaaaaaaaab'), 7 of the 11 are plain scans of H, about 0.1 s each (one `find` 98–104 ms on Windows rel, 92–98 ms on AlmaLinux 8, once 103 ms). HARD returns 679.4 ms (Windows rel, `2@4500`), 706.2 ms (Windows assert) and 621.8 ms (AlmaLinux 8 assert) after the request; later request times fall about linearly (679, 550, 468, 341, 278 ms), as one window of about 0.7 s with no poll gives (review probe: `r6-c-luajit/bios/sort_find7.lua`, `res-sf7-*/table.tsv`). The review's model of `auxsort` (`r6-c-luajit/sortwin.lua`, `sortsim_find.lua`) makes the same 176 comparisons as the real `table.sort` (`sc2-real.txt` against `sc2-model.txt`); the verifier's own model (`r6-verify/native-and-patches-1/sortmodel.py`, `winmax.py`) gives the same window, at most 7 costly comparisons in at most 11 over sizes 4–89, and at most 11 comparisons with consistent integer comparators. `sort_pcall_frac` (comparator `pcall`, `T`'s `__call = table.concat` over 1,048,576 copies of `1/3`, 0.25 s per costly comparison) ends at most 0.56 s after HARD on Windows and 0.30 s on AlmaLinux 8, over 112 request times. Cobalt's `sort` never polls: 38.8 s.
- `string.format`, `string.gsub` and a `load` reader poll before each callee call, so their stretch is the call in flight: at most 0.25 s measured (`table.concat` over 1,048,576 copies of `1/3`). An `xpcall` handler makes one call per ordinary error and none for the abort error (D49). A `__call = pcall` recursion is one call of about 32,000 `pcall` frames (32,743 results), about 0.12 ms; inside `format` it ends 0.21–0.37 ms after HARD (Cobalt: 1.5 ms).
- The fast functions that call (`pcall`, `xpcall`, `coroutine.resume`, the `wrap` function, and `tostring` and `pairs`/`ipairs` through D50's tail call) make one call each. The single `table.concat` call of F68 (42–49 s) is unchanged.

**Sources, logs and probes** (the v5 "Evidence" column).

prototype: `FP/RESULT.md` §7, `FP/bios/st/`, `FP/reg/stcases.txt`, `FP/logs/st-fp-rel.log`, `st-fp-assert.log`, `st-lxha-alma-fp-rel.log`, `st-lxha-alma-fp-assert.log`, `stsum-win.txt`, `stsum-alma.txt`, `pr-fp-rel.log`, `FP/work/catmax.lua`; Cobalt: `FP/cobalt/CobaltFP.java`, `FP/logs/cobalt-stretch.log`; review probe: `r4-break/bios/cat_concat_190.lua`, `r4-break/logs/cat-concat-190.log`

**Elsewhere in v5.**

- §1.1, "Known gaps" (line 42): One concatenation whose `__concat` is a C function makes up to 197 C calls in one instruction (198 operands is the parser's limit).
- §1.1, "Known gaps" (line 42): With `table.concat` over 4,194,304 empty strings it ended 1.28–1.44 s after HARD on the release builds and up to 1.85 s on the AlmaLinux 8 assert build, over CC:T's 1.5 s interrupt; with `table.maxn`, 0.68–1.09 s. Every run ended below the 3 s abandonment. Cobalt took 2.9 s and 0.46 s for the same shapes.
- §1.1, "Known gaps" (line 43): `table.sort` with a C comparator runs at most 3 costly comparisons between two polls: 0.56 s measured. `string.format`, `string.gsub` and a `load` reader poll before each callee call, so they stop after the call in flight: at most 0.25 s measured. A `__call = pcall` recursion is one call of about 32,000 `pcall` frames, about 0.12 ms (F71).
- §2.3 item 30 (line 183): One concatenation whose `__concat` is a C function makes up to 197 calls in one instruction (F71).
- §2.3 item 30 (line 183): It also breaks DESIGN.md:211's 0.5 s: up to 1.85 s measured.
- §4.12, "Why these three" (line 1066) (restatement; it disagreed with the F71 row on `sort`, and v6 rewrote it): The other C loops that call Lua poll before each callee call (`sort`, `gsub`, the `load` reader) or make one call; one concatenation with C `__concat` calls stays unpolled (F71).
- §9, risk "Unpolled C work (a long `string.rep`, `table.concat` of …" (line 1716): The other C-only calls measured take less than 0.3 s (F68), except one concatenation with C `__concat` calls: up to 1.85 s (BC_CAT, 197 calls, F71), below the 3 s abandonment in every run; D50's S6b `table.concat` poll cuts its slowest shape.
- §9, risk "A loop that runs no bytecode and reaches no poll ignores …" (line 1717): The prototype `YG` listed every C caller of Lua in the curated state and timed the C-only calls (F69, F68); the prototype `FP` listed every C loop that calls a callable per iteration and timed what stays unpolled (F71).
- (v6, the fifth review, native-and-patches-3 and breaker-5-3) `auxsort` polls only after a true comparison inside the partition loops (`FP/lj-fp-rel/src/lib_table.c:234`, `:240`) and after both loops (`:242`); the median-of-three `sort_comp` calls (`:204`, `:212`, `:217`, v7) and the first comparison of each partition loop have no poll in front of them. `gsub` polls in every match before `add_value` (`ms_poll`, `lib_string.c:391`), and the `load` reader polls in `lex_more`.
- (v6, the sweep, row 4) BC_CAT with a C `__concat`, worse callees than v5's: `__concat = unpack` over a table whose hash part holds one chain of colliding number keys (each call `unpack(o, 203)` looks up 7,983 absent keys): 97,339 ms Windows rel with a 131,072-node chain; 46,826–49,107 ms Windows rel and assert and 45,130–46,557 ms AlmaLinux 8 rel and assert with 65,536 nodes; 2,490–2,627 ms with 4,096 nodes (Windows rel and assert, AlmaLinux 8 rel; HARD and CLOSE) (`C/logs/batchB2-win.log`, `alma1.log`; one instruction with no request 2,535 ms and 45,937 ms, `cu1.log`, `batchB-win.log`); `__concat = select` over a 29 MB numeric string 3.6–6.6 s (`S4`). Cobalt: 51.5 ms for the 4,096 shape (the keys do not collide there), `select` callee 10.9 s, `table.concat` callee 2.0–2.9 s (`C/logs/cobalt-critic.log`, `S4`, `S2`, `S3`, `FP`). Plain luajit builds no trace that holds the metamethod calls (`select`: a 26-IR stub with no call; `table.concat`: no trace; `C/logs/jit-traces-plain-win.log`).
- (v6, the sweep's prototype) With the poll in `lj_meta_cat`: `C/cat_unpack_coll_4096.lua` HARD at gate+1 ms fp 3.00 s (rel) and 2.69 s (assert), sp 0.022 and 0.010 ms; CLOSE at 100 ms fp 2.92 and 2.50 s, sp 0.024 ms; 65,536 nodes fp 52.22 and 49.68 s, sp 0.075 and 0.032 ms; 131,072 nodes fp 107.07 and 99.31 s, sp 0.060 and 0.033 ms; AlmaLinux 8 (4,096) fp 2.57–2.59 s, sp 0.025–0.073 ms; Ubuntu ASan fp 2.68–2.88 s, sp 0.034–0.257 ms; `S2/bccat_concat198.lua` fp 1.22–1.26 s, sp 0.027–0.031 ms; `S4/cat_select_scan_29m.lua` fp 4.88–6.52 s, sp 0.835–31.4 ms (one conversion of the 29 MB string); FP's `st` shapes: `cat198_concat` 0.85–1.40 s → 0.026–0.042 ms, `cat198_maxn` 0.11–0.82 s → 0.56–3.6 ms (one `table.maxn` call in flight) (`SP/RESULT.md` §4.3, §5; `SP/logs/mt-*.log`, `st-*.log`, `lmt-*.log`, `flmt-*.log`).
- (v6) `table.sort` with a C comparator: `S2/sort_pcall_frac.lua` (comparator `pcall`, `__call = table.concat` over 1,048,576 copies of `1/3`): fp 129.0–216.4 ms Windows, 124.5–127.5 ms AlmaLinux 8, 171.1–179.2 ms Ubuntu ASan; sp 0.022–0.262 ms, because the `table.concat` callee is polled now; 3 hook runs (4 once) where fp had 2 (`SP/RESULT.md` §4.3 item 3, §5). Row 13's bound with other callees is 3 × the slowest single C call (`C/TABLE.md`, by reading; v7: up to 7 costly comparisons in 11, by the reading above).
- (v6) The slowest single unpolled C calls that stay (`C/TABLE.md` §1 notes; `SP/RESULT.md` §9): a rehash (F79) if the callee causes one (for example `__concat = table.insert` on a table with colliding keys; by reading, not run); else `string.gsub`'s `add_s` 233–243 ms (10,000,000 position captures in one match; `S2`: one call 224–233 ms, HARD at gate+250 ms 198 ms; `SP`: `S2/gsub_pos_repl.lua` 9–243 ms on both builds; Cobalt 109 ms), plain `string.find` 100–111 ms (`S2/find_plain_28m.lua`, 104.0 ms in `S2`; Cobalt 57 ms), `string.rep` 65 ms, one conversion of a 29 MB numeric string 23–33 ms. The worst value of the v6 row, about 0.25 s, is `add_s`.
- (v6, the fifth review, consistency-7) v5 called D50's S6b fix a "`table.concat` poll" in three places while D50 left the direction open; in v6 the poll is part of D50's default, in S6a.
- (v7, the sixth review, java-parity-1 and native-and-patches-1) The row's worst value is now 0.71 s: `sort_find7` on the Windows assert build, 706.2 ms (above). The single unpolled calls (`add_s`, plain `find`) are F73's, and §1.1's third known gap now names them.

See also: E-F68, E-F70.

## E-F72

Fact F72 (§3.2 of the specification). New in v6.

**The skip window (the fifth review: native-and-patches-2, breaker-5-1, consistency-1).**

- The mechanism, in `FP`'s tree: `callhook` clears `g->intr` before the hook (`FP/lj-fp-rel/src/lj_dispatch.c:400`); `luaJIT_interrupt` is a plain `intr = 1` from any thread (`:368`); after the hook returns, `g->intrskip = g->intr ? LJ_INTR_CSKIP : 0` (`:518`); `lj_intr_pollg` decrements the skip only while `intr` is set (`lj_dispatch.h:150-152`); only `callhook` clears `intrskip` (`:401`). In a C loop with a C callee no bytecode runs, so no count hook clears the skip, and a re-sent CLOSE or HARD only sets `intr`, which is already 1.
- Under CC:T: `ManagedTimeoutState` calls the listeners when only `paused` changes (`MTS:46-59`), and `onTimeout` (§4.4) then sends the current SOFT bit again; `cm_request` calls `luaJIT_interrupt` because the bits are not 0 (§4.2). With `soft_done` set, the hook returns normally. A HARD from `stop()` (`CT:249`) or a CLOSE (`CE:254-256`) that lands during that hook run arms the skip; CC:T's later `hardAbort()` and `close()` calls (`CT:531-532`) only set `intr` again. In S6a the only SOFT-only send after the soft abort is that `paused` flip, at most once per unit (the verifier of breaker-5-1).
- `skip.c` models a request that lands after the hook's load: the first hook run from a poll calls `luaJIT_interrupt` and returns normally. Bios: `string.format` of 7,990 `%s` with `__tostring = table.maxn` over 4,194,304 slots. 4,097 C `__tostring` calls and 13,333 ms between that hook run and the next (review probe: `r5-verify-native/skip.c`, `skip-fp-rel.log`).
- The hammer: SOFT at gate+50 ms, `cm_request(SOFT)` repeated in a tight loop from gate+200 to gate+1000 ms, then SOFT|HARD once; `intrskip` read just before the HARD. `ham_fmt_maxn_4194304` (the bios above in `while true do pcall(…) end`): release `intrskip` 3,864 and 3,878, HARD → return 12,439.9 and 13,058.3 ms; assert 12,630.3 and 12,680.6 ms. `ham_gsub_index` (`gsub` with `__index = table.maxn`): 12,015.3 ms, `intrskip` 3,882. A table of 262,144 slots: 54.9–212.7 ms. Control without the repeated SOFT: 0.963 ms. A copy of `FP`'s release tree with `g->intrskip = 0;` after a normal return (`lj-noskip-rel/`, which changes only `lj_dispatch.o`): 1.35–3.94 ms for `format` and 0.94 ms for `gsub`, with 0 wrong outputs at the same throughput (review probe: `r5-break/m/r5.c`, `logs/hammer-4194304-rel.log`, `hammer-4194304-assert.log`, `hammer-gsub-rel.log`, `hammer-262144-rel.log`, `hammer-4194304-control-rel.log`, `hammer-noskip-rel.log`). The verifier's rerun: 12,638.8 ms with `intrskip` 3,883; the no-skip build 3.43 ms (review probe: `r5-verify-break/hammer-gsub-rel-rerun.log`, `hammer-gsub-noskip-rerun.log`).
- A widened window: a probe machine whose hook sleeps 50 ms on its first normal return with SOFT set (`PROBE_SPIN_MS`); `fmt_skip`: `while true do local ok, e = pcall(string.format, f, unpack(args)) end`, 7,990 `%s`, `__tostring = table.maxn` over 4,194,304 slots; SOFT at +50 ms, SOFT at +200 ms, SOFT|HARD at +220 ms. HARD → return 13,570.5 ms (release) and 13,210.6 ms (assert), hooks=4, ABORTED; control without the sleep 3.304 ms (review probe: `r5-consistency/skip/m/machine_skip.c`, `logs/fmt-skip-rel.log`, `logs/fmt-i21-100-and-skip-assert.log`). The verifier's rerun: 13,751 ms, hooks=4 (review probe: `r5-verify-consistency/logs/skip-rel.log`). The worst value of the row, 13.8 s, is this rerun.
- Before D50, review 2 confirmed the same race and costed it in parser polls (190 ms, E-F58). D50's format poll made each skipped poll able to follow a whole callee call.
- With no skip (`SP`, fp against sp; `SP/RESULT.md` §6; `SP/logs/r5-{fp,sp}-{rel,assert}.log`, `fr5-sp-*.log`): the hammer `ham_fmt_maxn_4194304`: fp `intrskip` 3,906–3,919 at the HARD, HARD → return 11.58–11.72 s, 4 hook runs; sp `intrskip` 0, 1.7–4.5 ms, 183–236 hook runs (each repeated SOFT runs the hook once at the next poll). Control: fp 1.4–3.8 ms, sp 2.6 ms. `ham_gsub_index`: fp `intrskip` 3,924–3,936, 12.35–12.49 s; sp 1.5–1.7 ms. `ham_fmt_maxn_262144`: fp 80–177 ms; sp 0.078–0.086 ms, 20,010–22,108 hook runs. The hammer with output checks (`chk_fmt_1pass`, `chk_fmt_2pass`, `chk_fmt_stack_gc`, SOFT repeated for 2.8 s): 0 wrong outputs on both builds, at the same throughput (sp: 518,697–577,848, 610,538–680,161 and 20.9–21.2 million hook runs). `fmt_skip` with the 50 ms sleep: fp 13.62–13.68 s, sp 38.6–49.8 ms (the rest of the sleep, then the next poll), 4 hook runs on both; control fp 2.0–2.7 ms, sp 3.7–4.4 ms.
- A hook that re-arms: `FP`'s `fpbuf` mode 3 is the only probe that re-arms; on sp its output stays correct, and its hook runs at every poll (T3: 15,968–15,974 hook runs inside one `format`, against 4 on fp; T1: 10 against 2) (`SP/logs/fpbuf-*.log`).
- What else uses `intrskip` (`SP/RESULT.md` §2.6): the field (`lj_obj.h:655`), read and decremented by `lj_intr_pollg` (`lj_dispatch.h:150-152`), cleared by `callhook` for a count event (`lj_dispatch.c:397-398`, v7), set by `lj_dispatch_intrpoll`. Nothing in `natives/src` or `natives/tests` uses it. After the change nothing sets it to a value other than 0. `LJ_INTR_CSKIP` is defined only in `lj_dispatch.c`; in the repository it also appears in the two copies of patch 07 and in `docs/port-1.21.1/reports/proto-patterns-cstack.md:43`, `:47`, `:86` (the S2-era prototype: a re-arming pause hook was rate-limited by the skip). DESIGN.md:131 chose a deferral that does not re-arm; its ticker (`:134`) re-pokes every 250 µs, and without the skip each poke costs at most one hook call at the next poll. The variant that removes the field, its decrement and its clear was not built.
- The first `SP` build, without the saved PC (E-F76), produced a release `lj_dispatch.o` that was byte-identical to the review probe's `r5-break/lj-noskip-rel/src/lj_dispatch.o` (`SP/RESULT.md` §2.1).
- (v7, the sixth review, consistency-3) With no skip, a hook that re-arms and returns normally runs at every poll: a probe hook in a pause mode that re-arms and returns ran 535,151,696 times in 15,882 ms over `f_find` on `SP`'s build, against 130,683 times in 2,123 ms on `FP`'s (review probe: `r6-consistency/pharness/pause-sp-b.log`, `pause-fp.log`). I21 now forbids the re-arm on a normal return.

## E-F73

Fact F73 (§3.2 of the specification). New in v6.

**The sweep and the merged table** (`C/TABLE.md`). The four sweeps (`S1` to `S4`) read every Lua-reachable C path of the curated state, by library; the critic (`C/`) merged their rows, ran the worst again and added shapes. "Measured" is the C side: from `cm_request` to the return of `cm_resume`, HARD (or CLOSE) at gate+100 ms unless a row says otherwise. Builds: `FP`'s `lj-fp-rel` and `lj-fp-assert` (D39, D47, D48, D49, D50 with the format poll) with a byte copy of `FP`'s machine; Windows `C/bin/t6s-fp-{rel,assert}.exe` (WinLibs gcc 16.2.0), AlmaLinux 8.10 `C/linux/lxg-alma-{rel,assert}` (gcc 8.5.0, main thread); Cobalt through `FP`'s `CobaltFP` harness (CC:T 1.121.0, Cobalt 0.9.9), one run per shape. Every run with a request ended ABORTED, `cm_free` 0, no ASSERT line. The times are samples, not bounds: up to 10 other processes ran beside them.

The stretches over 100 ms after HARD, by row of the merged table (worst first):
- Row 1, `math.min`/`math.max` (`lib_math.c:91-97`, `lj_strscan.c:375-533`, O(length) per string; up to about 29,000 arguments through a vararg function that tail-calls itself): 29,000 copies of 30 MB of `'1'`: 690,893 ms AlmaLinux 8 rel (the critic's rerun; `S1`: 689,406 ms), 426,823 and 398,282 ms Windows rel and assert (`S1`), 391,835 ms Windows rel (rerun; `C/logs/rr-win-rel.log`, `alma1.log`); 29,000 copies of a 29 MB `'1.'` and zeros string: 569,456 ms Windows rel (`C/logs/long29-win.log`); 29,000 × 1 MB: 13.6–34.2 s on all builds (`S1` to `S4`). Cobalt runs on: 39.4 s (29,000 × 1 MB, `S1`), 50.8–73.4 s (`S2`, `S3`) after `hardAbort()`. The worst value of the row, 691 s, is the AlmaLinux 8 rerun.
- Row 2, `string.char` (`lib_string.c:66-78`): 569,665 ms Windows rel with the 29 MB string (`C/logs/long29-win.log`); 29,000 × 1 MB 20.5–32.8 s; 7,990 × 1 MB 6.7–8.9 s (`S1`, `S2`, `S3`). Cobalt 62.6–73.9 s, 15.3 s.
- Row 3, the rehash: E-F79.
- Row 4, one concatenation with a C `__concat`: E-F71.
- Row 5, `table.concat` (F68): E-F68.
- Row 6, `[set]*` in `max_expand` (`lib_string.c:319-332`; `ms_poll_scan` once per 4,096 subject bytes, each char scans the whole set): a set of 14,500,000 `'%u'` items (29 MB): 68,155 ms Windows assert, 67,534 ms (HARD) and 67,719 ms (CLOSE) Windows rel, 46,654 ms AlmaLinux 8 rel (`C/logs/batchA-win.log`, `alma1.log`); `S2`'s 16 MB set of `'b'`: 18.9–20.7 s. Cobalt polls per char in `StringMatch` (`Cob/lib/StringMatch.java:512-513`): 11.6 ms (`S2`), 24.3 ms (`C/logs/cobalt-critic.log`).
- Row 7, `string.format`'s callee (F70): with `__tostring = table.concat` over 2,097,152 × `1e308` (row 5 as the callee): 62,133 ms Windows assert, 62,101 ms Windows rel, 56,557 ms AlmaLinux 8 rel (`S2`); with `1/3`: 132–178 ms; with `table.maxn`: 0.036–5.3 ms. Cobalt 972 ms with row 5's callee.
- Row 8, `table.insert(t, pos, v)` (`lib_table.c:80-107`; `#t` follows `tab_len_slow`'s doubling chain to about 5.4e8 while the table holds few keys; each slot creates a key, and every rehash runs `countarray`): 55,120 ms AlmaLinux 8 rel, 51,375 ms Windows assert, 45,480 and 45,542 ms Windows rel HARD and CLOSE (`S3`, `ins_sparse_17`); with a 65,536-slot array part, about 4 h projected (`S3`). Cobalt: no return 150 s after the request (`S3`).
- Row 9, a trace of many `table.concat` calls: E-F68.
- Rows 10 and 11, JIT traces: E-F80.
- Row 12, `unpack(t, i, j)` over number keys that share one hash chain (`lib_base.c:227-250`, v7; an absent integer key walks the chain to its end, about 1.1 ns per node): 2,126 ms Windows rel (524,288 keys, HARD at gate+1 ms; `C/logs/unp19-win.log`); 1,091 ms Windows assert, 1,010 ms Windows rel (gate+1 ms), 917 ms (gate+100 ms), 999–1,015 ms AlmaLinux 8 rel and assert (262,144 keys). One call: 2,304 ms (524,288), 1,010 ms (262,144), 500 ms (131,072), 223 ms (65,536), no request (`C/logs/batchA-win.log`, `unp1.log`, `alma1.log`). Cobalt: 2.9 ms (the keys do not collide there).
- Row 13, `table.sort` with a C comparator: E-F71.
- Row 14, `string.gsub`'s `add_s` and row 16, plain `string.find`: E-F71.
- Row 15, the throw through nested C frames: E-F66.
- Judged short (`C/TABLE.md` §2): every other path of the base, string, table and math libraries, the VM and the host side stays below 100 ms, measured (for example one conversion of a 29–30 MB numeric string at most about 33 ms, `string.rep` about 65 ms at the largest result, a GC step gap 4.56 ms) or bounded by reading (`sort`'s 8 comparisons between polls (v7: at most 11, E-F71), `lj_debug_slotname`'s restarts, `tab_len_slow`'s linear fallback, FNEW and upvalue close, one lookup and 100-hop `__index` chains over a colliding chain per bytecode, compiled HREF over a 2^19-node chain, TDUP plus TSETM repeating row 3). Unreachable: `os`, `io`, `package`, `debug`, `jit`, `bit` (the global is removed), `ffi`, `string.buffer`. Slice S4's C `bit32` and its `debug` subset need their own sweep (v7).
- Not run (`C/TABLE.md` §3): no new shape ran under ASan and UBSan, on macOS or on Linux arm64 in the sweep itself (`SP` ran the cut shapes there, E-F74), and only `S4`'s `cat_select_scan_29m` and `jit_strto_400` ran on a 1 MiB thread (AlmaLinux 8 rel, fp; `S4/logs/more-alma.log`; v7); rows 3 (b), 4, 10, 11 and 12 had no prototype in the sweep; the prototypes of rows 1, 2, 3 (a), 5, 6, 8 and 9 (`S1`, `S2`, `S3`) ran on Windows release only, with their own shapes, and not with the no-skip rule.
- (v7, the sixth review, consistency-2) Slice S4's C `bit32` converts each argument with `luaL_checknumber`, which uses the scanner of `math.max`'s `lj_lib_checknum` (`lj_api.c:387`, `SP/linux/src-sp/src/lj_lib.c:231`, both `lj_strscan_num`); `lj_api.c` has no poll. A PUC 5.2-style `band` (one `luaL_checknumber` per argument), linked to the harness's Windows release `libluajit.a`, over 100 copies of a 30 MB `'1'` string: a `luaJIT_interrupt` at 0.30 s ran no hook, and the call returned normally 2.07 s after the request, 23 ms per conversion (review probe: `r6-verify/consistency-2/bandprobe1.c`, `run1-100x30.txt`). Scaled to row 1's 29,000 arguments that is about 690 s. §8.2 step 7 carries the per-argument poll and the sweep to M1.md's S4 row.

## E-F74

Fact F74 (§3.2 of the specification). New in v6.

**The change** (`SP/RESULT.md` §1, §2): patch 07 gains four file sections (`lib_math.c`, `lj_buf.c`, `lj_ffrecord.c`, `lj_meta.c`) and new hunks in `lib_base.c`, `lib_string.c`, `lib_table.c` and `lj_dispatch.c`; the code against `FP`'s patched tree is `SP/sweep.diff` (8 files), and `SP/tools/apply-sweep.py` applies it. On Windows exactly the eight changed objects differ from `FP`'s, release and assert. Four builds: sp1 lacked the saved PC (E-F76; its runs are in `SP/aborted-run1/`, not used); sp2 ran every set on every platform; sp3 made `string.char` convert first, and sp4, the final build, added `unpack`'s re-check (E-F75). sp3 and sp4 differ from sp2 only there; no bios of the Linux sets calls `string.char`, and the new `unpack` line does nothing unless a hook runs the GC.

**The merged table's shapes, fp against sp** (request → return of `cm_resume`; Windows `SP/logs/mt-{fp,sp}-{rel,assert}.log`, table `SP/logs/mttable-win.md`; AlmaLinux 8 and Ubuntu `SP/logs/lmt-*.log`, `flmt-*.log`, table `mttable-linux.md`; fp cut at 120 s on Windows, 200 s on AlmaLinux 8, 400 s on Ubuntu):
- Rows 1 and 2: sp ends within one conversion: 0.02–1.7 ms with 1 MB strings, 7.2–26.1 ms with the 29–30 MB strings (one conversion of a 29 MB string costs 23–33 ms). fp: 0.53–31.0 s, and no return 120 s after the request for the 29–30 MB shapes. For example `r5-verify-break/mathmax_long_29k.lua` fp 13.56 and 13.83 s Windows, 22.49–22.88 s AlmaLinux 8, 21.17–23.42 s Ubuntu ASan; sp 0.077–0.871 ms everywhere; `strchar_long_7990.lua` fp 7.05–8.56 s, sp 0.161–1.536 ms.
- Row 4: sp ends at the next `__concat` call, with the call in flight: 0.008–0.26 ms with `unpack` and `table.concat` callees, 0.8–31.4 ms with `select` over a 29 MB numeric string (one conversion), 0.56–3.6 ms with `table.maxn`. fp 1.2–107 s (E-F71).
- Rows 5 and 9: sp 0.027–0.53 ms, also for the shapes that ran on a trace; fp 20.9–87.1 s (E-F68).
- Row 6: sp ends within one set scan: 0.45–14.9 ms with the 29 MB `'%u'` set (`C/class_u29_hard.lua`; the critic's estimate for one char is about 18 ms); fp 19.2–131.8 s.
- Row 7 (`string.format`'s `table.concat` callee, `S2/f70_fmt_tostring_concat1e308.lua`): sp 0.031–0.63 ms; fp 54.0–63.4 s.
- Row 8 (`S3/ins_sparse_17.lua`, `ins_sparse_8.lua`): sp 0.028–0.56 ms; fp 2.8–48.8 s.
- Row 12 (`C/unpack_coll_262144.lua`, `unpack_coll_524288.lua`): sp 0.033–0.27 ms; fp 0.93–2.1 s.
- Row 13: sp 0.025–0.26 ms (the callee is polled); fp 124–216 ms.
- Row 11 on `math.max` and `string.char` (`S3/jit_mathmax_200.lua`, `S2/jit_max_trace.lua`, `jit_char_trace.lua`): sp 2.7–15.7 ms, fp 164–2,628 ms; the long part ran in the interpreter, not on a trace.
- Unchanged: row 3 (E-F79), rows 10 and `jit_strto_400` (E-F80), row 14 (`gsub_pos_repl` 9–243 ms), row 16 (`find_plain_28m` 104–111 ms).
- The worst value of the row, 31 ms, is `S4/cat_select_scan_29m.lua` on AlmaLinux 8 (sp 2.775–31.4 ms), one conversion of a 29 MB numeric string.
- `unpack` and `string.char` on the final build (`SP/logs/funpack-sp-*.log`, `fchar-sp-*.log`): `unpack` and `cat_unpack_coll_*` 0.008–0.20 ms, `cat_select_scan_29m` 16.7–19.3 ms, `string.char` with 1 MB strings 0.075–0.88 ms, with 29 MB strings 17.8–18.9 ms, `jit_char_trace` 13.4–15.7 ms.

**Regression** (`SP/RESULT.md` §4): `FP`'s full sets on Windows (reg 358, r3 220, atk 44, pr 95, qr 35, sf 23, st 53), release and assert, on fp, sp2 and the final build; on AlmaLinux 8 (lreg 148, lr3 174, qr 35 on the main thread and a 1 MiB thread, sf 23 and st 53 on the main thread, release and assert) and on Ubuntu 26.04 under ASan and UBSan (lreg, lr3, qr on both threads, sf), fp and sp; the comparisons are `SP/logs/cmp-*.txt` (the final build's `cmp-*-final-*.txt`). Every difference is either the change itself (`h_concat_big`, `fmt_pcall_concat`, `sort_pcall_frac` and the st shapes end at the next step) or run-to-run variation: the families of `FP`'s comparison (`winload_k*`, `winload3_k4`–`k12`, the piece counts of `soft_load_reader_pieces`, `rd_pieces_co`, `winscan_load_120`, `errhb_hard 25`, `stkov_cap2_hard`, `rand_units`, hook counts of the cap shapes and of a few others) and one race of `s_oom_loop` under load, each confirmed by reruns on both builds (`SP/logs/rerun-win.log`, `rerun-win-summary.txt`, `rerun-final.log`, `rerun-alma-rel.log`, `rerun-ubu-assert-san.log`, `winload90-*.log`). The only ASSERT lines are F49's `close_state: memory leak` after ABORTED in the 4 cap runs, on fp and sp. `cm_free` returned 0 in every run that printed it, and no run counted a host call or a mark after `aborting`. No HANG on sp. On AlmaLinux 8 the 1 MiB-thread SIGSEGV exits are the 8 lr3 setups that overflow the native stack before the request, on fp and sp; on Ubuntu the same 12 `AddressSanitizer: stack-overflow` setups and the vendor report `lj_buf.h:170` (a `memcpy` of 0 bytes) in `mix_2000_28_1`, on fp and sp. No other sanitizer report. The Linux lreg, lr3 and st sets ran on sp2 only; qr, sf, the merged-table shapes and `fpbuf` ran on the final build.
- `lj_buf.o` under UBSan: with it sanitized, every run of fp and sp stopped at state creation with `lj_buf.c:298:28: runtime error: left shift of 15 by 28 places` (vendor `lj_buf_ruleb128`); `SP` compiled `lj_buf.o` with `-fno-sanitize=shift-base` added, for fp and sp (`SP/aborted-run1/logs/`). `cat198_concat` has no Ubuntu time: the vendor report `lj_buf.h:170` ends that run on fp and sp alike.
- Builds (`SP/RESULT.md` §3): Windows 11, WinLibs gcc 16.2.0, no warnings (`SP/logs/build-win*.log`); AlmaLinux 8.10, gcc 8.5.0, and Ubuntu 26.04.1, gcc 15.2.0, 99 vendor `-Wswitch` warnings in `lj_opt_fold.c` on fp and sp alike (`SP/linux/build-lj-alma-*.log`). All runs overlapped on one machine at a CPU load of 99 %.
- (v7, the sixth review, consistency-10) v6's row said "the full regression on every platform, release and assert". The prototype's coverage is the paragraph above: on Ubuntu only the assert build under ASan and UBSan, with no `st` set, and on both Linux systems `lreg`, `lr3` and `st` only on sp2.
- (v7) **The shared harness** (`H/README.md`, section "Baseline") then ran `--set all` on the tag `sp` on all nine platforms, once, on 2026-11-18, three or four platforms at a time on one machine of 24 hardware threads, fully loaded as in `SP`'s runs. On Windows the tag links `SP/lj-sp-rel/src/libluajit.a` and `SP/lj-sp-assert/src/libluajit.a` as they are; on Linux it builds `SP/linux/src-sp`, and the 71 LuaJIT objects of the AlmaLinux 8 builds are byte-identical to `SP`'s final Linux build. Sets: `win-rel` and `win-assert` `reg r3 atk pr qr sf st mt r5 soft i21 fpbuf` (927 cases, 1,104 rows each); `alma-rel` and `alma-assert` `lreg lr3 qr sf st mt soft fpbuf` (506 cases, 555 rows each); `alma1m-rel` and `alma1m-assert` the same sets without `fpbuf` (502 cases, 537 rows each); `ubu-san` and `ubu1m-san` the sets of `alma-rel` and `alma1m-rel`, on the assert build under ASan and UBSan only (506 and 502 cases); `cobalt` `soft sf st` (37 cases). No release build ran on Ubuntu. Tables: `H/baseline/<platform>-sp.tsv` and `<platform>-sp-summary.md`; comparisons with `SP`'s logs: `H/baseline/cmp-<platform>.txt`.
- (v7) Every row of `SP`'s logs has its row in the baseline, with 0 real differences and only the known run-to-run families of `H/known-variation.txt`. Rows that `SP` did not run there are new: on Linux 41 of the 55 `mt` shapes and 6 `soft` cases, `st` on Ubuntu and on the 1 MiB thread, `sf` on the 1 MiB thread; on Cobalt the `sf` and `st` sets. `lreg`, `lr3` and `st` ran on the final build on all six Linux platforms, with `SP`'s outcomes where `SP` ran them (`lreg` and `lr3` everywhere, `st` on AlmaLinux 8 on the main thread). ASSERT lines: only F49's `close_state: memory leak` in the four cap runs of each assert build. Sanitizer reports (Ubuntu): only the vendor `UBSan lj_buf.h:170` (in `mix_2000_28_1`, `cat198_concat` and `bccat_concat198`) and, on the 1 MiB thread, the 12 `ASan stack-overflow` setups of `SP`'s runs. `cm_free` returned 0 in every run that printed it; no LeakSanitizer report; no HANG. `FP/bios/st/cat198_concat.lua` on Ubuntu: the vendor report ends 9 of its 10 runs; `4@1` on `ubu1m-san` ended ABORTED 3.885 ms after the request (`H/baseline/ubu1m-san-sp.tsv`).

## E-F75

Fact F75 (§3.2 of the specification). New in v6.

- What each new poll keeps across the hook: `SP/RESULT.md` §2.4 (the table of §4.12 follows it).
- `table.concat` (`SP/bios/i21_concat.lua`, the shape of `fmt_i21` with `table.concat(args, ',')` of 7,990 large numbers; SOFT at 50 and 100 ms, 3 runs each): the design's hook gives report 1 in every run; a hook that calls `lua_pushfstring` and `lua_pop` before its normal return gives report 2 in every run, memory-safely: `lj_buf_shrink` and `lua_pushfstring` reset the buffer's write pointer, which `lj_buf_puttab` reads again (`SP/logs/i21-extra.log`, `fr5-sp-*.log`).
- `string.char` (`SP/bios/i21_char.lua`, 7,990 long numeric strings): with the buffer taken before the conversions (build sp2), the violating hook gave report 2, and 2 of 6 runs crashed (Windows, `Segmentation fault`): `lua_pushfstring` runs a GC step, whose atomic phase shrinks `G->tmpbuf`, and `string.char` kept writing through its old pointer. With all conversions first (sp3 and the final build), the violating hook gives report 1 in all 6 runs and no crash (`SP/logs/r5char-sp3-*.log`, `fr5-sp-*.log`). On fp neither function polls, so the first SOFT is raised after the call (`bios.lua:7:` or `:8:`).
- `unpack` and `fpbuf` (`FP`'s harness, `SP/m/fpbuf.c`, `FP/bios/fpbuf.lua`; `SP/logs/fpbuf-win.log`, `fpbuf-alma-*.log`, `fpbuf-ubu-assert-san.log`, final build `fpbuf-*-final-*.log`): mode 0 (as `cm_hook`) ALL OK on fp and sp, every platform; mode 1 (`tmpbuf` used by the hook) T2 and T3 BAD on fp and sp; mode 3 (re-arm) ALL OK. Mode 2 (the hook runs a full GC): on fp T3 BAD (the output corrupted). On sp2 and sp3 the process crashed: Windows exit 139, AlmaLinux 8 `realloc(): invalid next size` (exit 134), Ubuntu `AddressSanitizer: heap-buffer-overflow` in `copyTV` in `lj_cf_unpack` (`lib_base.c:254`), 0 bytes after a 32,232-byte block (the Lua stack): the GC shrinks the thread's stack to what the frames use (`lj_state_shrinkstack` from `gc_traverse_thread`, `lj_gc.c:320`), below the room that `unpack`'s `lua_checkstack` had made. The final build checks that room again after each poll that served a request; mode 2 then gives T3 BAD with no crash and no sanitizer report on Windows, AlmaLinux 8 and Ubuntu, as on fp.
- `fpbuf`'s T3 is the source of 13s `i21_break_unpack` (v7): `string.format` of `unpack(args)` over 7,990 copies of the largest double, with `luaJIT_interrupt` from another thread every 500 µs. It differs in two points: its interrupter fires at once, and `fpbuf` allocates with `realloc`, which ASan checks. The machine uses LuaJIT's allocator, and a build without the re-check gives no report there (review probe: `r6-verify/native-and-patches-2/`).
- (v7, the sixth review, native-and-patches-2) v6's form of the case, `unpack(args)` over 7,990 slots, does not reliably reach `unpack`'s re-check: the call takes a few µs, and `format` then runs about 220–230 ms. A SOFT at the gate lands in `unpack` in 16 of 20 runs, at gate+0.5 ms in 0 of 20 (Windows rel; review probe: `r6-c-luajit/bios/unpack_reach.lua`, `res-reach-win-rel`, `res-reach05-win-rel`). Hook runs inside `unpack`'s poll per run, by the time of the first SOFT: 0 ms, 1 (10 of 10 runs); 0.02 ms, 1 (5 of 5); 0.1 ms and 1 ms, 0 (review probe: `r6-evidence/res-win-rel*/`). The verifier: 0 at gate+1 ms in 3 of 3 runs on Windows rel, and on Ubuntu (`lxg` waits for the gate with `usleep(50)`) 0 at gate+0 in 5 of 5 and at gate+1 ms in 3 of 3 (`r6-verify/native-and-patches-2/res-win-rel`, `res-ubu-san-gc`).
- (v7) A build without the re-check (`r6-evidence/nochk.patch`) passes v6's form. On Windows rel and assert 10 of 10 runs each end ERROR `done`, report 1, with no crash and no ASSERT; `format` ran about 4 times faster, so its arguments were overwritten (`r6-evidence/res-win-rel-nochk`, `res-win-assert-nochk`). On Ubuntu under ASan and UBSan, with `lib_base.o` sanitized, 2 runs landed in `unpack`'s poll; `format` then took 59 ms, and both runs gave ERROR `done`, report 1 and no sanitizer report (`r6-verify/native-and-patches-2/res-ubu-san-nochk`). The machine creates its state with `luaL_newstate` (`natives/src/machine.c:1181`), so LuaJIT's own allocator holds the Lua stack, and ASan sees no redzone between its blocks.
- (v7, the sixth review, consistency-5) Tier 0's setup against `SP`'s, with `SP/m/fpbuf.c` in mode 2, 5 runs each, on Ubuntu (review probe: `r6-verify/consistency-5/`, `tier0cfg.sh`, `ljalloc.sh`, `out/run-*.log`). Without the re-check: the driver sanitized, the uninstrumented `libluajit.a` and a `realloc` state (Tier 0's setup): rc 0, T3 BAD and no report in 5 of 5; `SP`'s setup (ten LuaJIT objects sanitized): ASan `heap-buffer-overflow` in `lj_cf_unpack` in 5 of 5; `luaL_newstate` with the LuaJIT objects sanitized: SEGV in `lj_alloc_malloc` in 3 of 5, rc 0 and no report in 2; `luaL_newstate` with Tier 0's setup: SEGV in 2 of 5, rc 0 and no report in 3. The final build with the re-check, Tier 0's setup: as the first. `natives/tests/machine-test.sh:100-112` sanitizes only `machine.c` and `machine_test.c` and links the uninstrumented `libluajit.a`. So sanitizing the LuaJIT objects adds nothing while the state uses LuaJIT's allocator.
- (v7) The reworked case (the verifier's bios `r6-verify/native-and-patches-2/bios/fix_coll.lua`: the code of `bios/i21_break_unpack.lua`, with one comment line and without the blank line before `local N`) passes `unpack(tt, 1, 7990)` over the 65,536 colliding keys of `soft_unpack.lua` to `format`. With the re-check: 547–663 hook runs inside `unpack`'s poll per run on Windows rel, at gate+0 and gate+1 ms, and 540–569 on Ubuntu at gate+1 ms; every run ERROR `done`, report 1. Without it: also no crash, no ASSERT and no sanitizer report (Windows rel and assert 485–690 hook runs inside the poll, Ubuntu 541–553) (`r6-verify/native-and-patches-2/res-win-rel`, `res-win-rel-nochk`, `res-win-assert-nochk`, `res-ubu-san-gc`, `res-ubu-san-nochk`). So the case runs the re-check and cannot fail without it.
- (v7, the final check) The reworked case ran on the shared harness with the bios that `bios/i21_break_unpack.lua` keeps (final check: `FC/bios/i21_break_unpack.lua`; case lists `FC/i21u.win.txt`, `FC/i21u.lin.txt`). The plain `sp` drivers cannot send a stream of requests, so the check used the tags that round 6 registered for this case on the LuaJIT libraries of the `sp` baseline: `r6ev-gc` on Windows and `n2v-gc` on Linux (on Ubuntu with `lib_base.o` sanitized). The hook runs a full GC on every normal return, as `cm_test_i21break`'s mode 2 does. A SOFT goes every 500 µs from the first request until `cm_resume` returns; the first one comes at the gate in 5 runs and 0.5 ms after it in 5. Each platform ran 10 runs, one at a time, with nothing else running. At each normal return the hook records whether level 0 is the C function `unpack` (`lua_getstack` and `lua_getinfo("Sn")`, `r6-evidence/m/machine_r6gc.c`).
- (v7, the final check) With the re-check, each of the 40 runs gives ERROR `done` (traceback `bios.lua:56`), report 1, `cm_free` 0 and exit 0, with no HANG, no ASSERT and, on Ubuntu, no ASan, UBSan or LeakSanitizer report. Hook runs inside `unpack`'s poll per run: Windows rel 486–531, Windows assert 486–522, AlmaLinux 8 assert 523–568, Ubuntu 491–546. `hooks=` adds 0–2 runs in another C poll, 0–1 at a bytecode and the run that served `t.req(1)`. Gate → return: 243.4–265.5, 243.4–261.8, 262.0–284.1 and 246.8–276.6 ms; the time before the gate (process start and the 65,536 keys) is 2.33–2.57 s. The first request at 0 ms and at 0.5 ms gives the same ranges (`FC/res-win-rel`, `res-win-assert`, `res-alma-assert`, `res-ubu-san`).
- (v7, the final check) Without the re-check (`r6ev-gc-nochk`, `n2v-nochk`: `r6-evidence/nochk.patch` removes the `lj_state_checkstack` call after `lj_intr_poll`; the AlmaLinux 8 assert library was built for this check), each of the 40 runs also gives ERROR `done`, report 1 and `cm_free` 0, with no crash, no ASSERT and no sanitizer report. Hook runs inside `unpack`'s poll per run: 480–502, 480–529, 512–573 and 513–568; gate → return 240.3–250.9, 240.2–265.2, 256.2–286.4 and 257.9–288.4 ms (`FC/res-win-rel-nochk`, `res-win-assert-nochk`, `res-alma-assert-nochk`, `res-ubu-san-nochk`).
- (v7, the final check) So in every run the requests land in `unpack`'s polls, with the first request at 0 ms or at 0.5 ms, and the case cannot tell the two builds apart: status, message and report are the same, and the hook counts and times overlap.

## E-F76

Fact F76 (§3.2 of the specification). New in v6.

- `lj_meta_cat` is the first poll caller with a Lua frame on top: the concatenation runs in the frame of the Lua function itself. `lj_dispatch_intrpoll` runs the hook inside `lj_vm_cpcall`, whose C frame stores `L` in its PC slot ("Any value outside of bytecode is ok", `vm_x64.dasc`, `->vm_cpcall`). `lua_getinfo` takes the PC of a Lua frame on top from the innermost C frame (`lj_debug.c:62-67`, `debug_framepc`), found no PC there, so `currentline` was -1, and `soft_raise` (D38) skipped the frame (`SP/RESULT.md` §7.2).
- With the first `SP` build, and with a probe build that leaves out only the PC line (`SP/lj-nopc-rel`, `SP/bin/t6s-nopc-rel.exe`, `SP/logs/softcat-nopc.log`): a soft abort in a top-level concatenation gave `Too long without yielding` with no position, and in a function it named the caller's line (`bios.lua:9:` for a concatenation on line 6). After the fix: `bios.lua:6:` in both bios, `soft_cat_top` on every platform and `soft_cat_fn` on Windows (`SP/logs/softcat.log`, `flmt-*.log`) (v7).
- The other readers of a C frame's PC, by reading: `lj_debug.c:97` walks past C frames with a negative `nres` (the `lj_vm_cpcall` frame has one) for frames below; `lua_yield` reads it only on a frame that can yield, which this one is not (`lj_api.c:1252`); `lj_err.c:1042` (v7), `lj_dispatch.c`, `lj_trace.c`, `lj_snap.c` and `lj_ccallback.c` write their own frames.

## E-F77

Fact F77 (§3.2 of the specification). New in v6.

The SOFT bios (`SP/bios/soft_*.lua`) have a `t.gate()` and then, on one line, a `pcall` of the polled call; the next line is `t.report(1)`, and the last line raises `after pcall: <ok>|<message>`. SOFT 50 ms after the gate. fp and sp on Windows, release and assert (`SP/logs/r5-*.log`, `fr5-sp-*.log`, `r5char-sp3-*.log`, `softcat.log`), on AlmaLinux 8 (release and assert, both threads) and on Ubuntu ASan and UBSan (both threads) (`SP/logs/lmt-*.log`, `flmt-*.log`); every platform gives the same message. Cobalt: `SP/logs/cobalt-soft.log` (`SP/cobalt/c_*.lua`; `unpack` written as `table.unpack or unpack`), one run each. Times are SOFT → return of `cm_resume` (Cobalt: `handleEvent`) (`SP/RESULT.md` §7.1):

| Bios: the polled call on line L | fp: message, time | sp: message, time | Cobalt |
|---|---|---|---|
| `soft_max`: `math.max` of 7,990 × a 100,000-digit string, L = 5 | `bios.lua:6:` (the next line), not caught; 0.55–0.59 s | `after pcall: false\|bios.lua:5:`; 0.30–1.8 ms | `bios.lua:6:`, not caught; 1.17 s |
| `soft_char`: `string.char` of 7,990 × `'0…065'` (100,002 chars), L = 5 | `bios.lua:6:`, not caught; 50–137 ms | `after pcall: false\|bios.lua:5:`; 0.27–2.2 ms | `bios.lua:6:`, not caught; 0.96 s |
| `soft_concat`: `table.concat` of 40,000 × `1.7976931348623157e308`, L = 5 | `bios.lua:6:`, not caught; 1.01–1.17 s | `after pcall: false\|bios.lua:5:`; 0.24–1.9 ms | `bios.lua:6:`, not caught; 54 ms |
| `soft_insert`: `table.insert(tab, 1, true)` over a sparse border (`S3`'s shape with M = 12), L = 9 | `bios.lua:10:`, not caught; 6.2–7.5 s | `after pcall: false\|bios.lua:9:`; 0.22–2.0 ms | `bios.lua:10:`, not caught; 29.4 s |
| `soft_unpack`: `unpack(tt, 1, 7990)` over 65,536 colliding number keys, L = 51 | `bios.lua:52:`, not caught; 168–199 ms | `after pcall: false\|bios.lua:51:`; 0.28–2.0 ms | the keys do not collide in Cobalt: `true\|nil`, the call ends before the SOFT |
| `soft_cat`: a 194-operand concatenation in `pcall(function() return o .. … end)`, `__concat = table.maxn`, L = 6 | `after pcall: false\|bios.lua:6:`; 0.72–1.31 s | the same text; 5.9–10.5 ms | the same text; 0.47 s |
| `soft_cat_top`: 198 operands at the top level of the bios, L = 6 | `bios.lua:7:` (the next line); 0.69–1.29 s | `bios.lua:6:`; 1.3–5.0 ms | `bios.lua:7:`; 0.52 s |
| `soft_cat_fn`: the concatenation on line 6 in `f`, `pcall(f)` on line 9 (Windows) | `after pcall: false\|bios.lua:6:`; 0.68–0.72 s | the same text; 3.5–7.2 ms | the same text; 0.49 s |
| `S1/mm_soft.lua`: `math.max(unpack(args))` with no `pcall`, L = 4 (Windows) | `bios.lua:5:`, traceback `bios.lua: in main chunk`; 4.5–4.9 s | `bios.lua:4:`, traceback `[C]: in field 'max'`; 0.32–1.7 ms | not run |
| `S2/class_soft.lua`: `string.find` with a 16 MB set, under `pcall` (Windows) | `false\|bios.lua:9:`, raised in `find` at a 4,096-byte poll; 18.7–19.1 s | the same text; 0.7–3.1 ms | polls in `StringMatch` (`S2`: 11.6 ms) |

- A soft abort caught inside `table.insert(t, pos, v)` leaves the slots that were moved, as after any error in that loop (for example `not enough memory` in a rehash); the other four functions change nothing that the program can see (`SP/RESULT.md` §7.1; by reading of the loops).
- HARD and CLOSE in the same bios: sp 0.029–6.2 ms, fp 50 ms to 6.3 s. `soft_char.lua 2@50`: sp ABORTED 0.032–0.034 ms, 2 hook runs; `soft_unpack.lua 4@50`: 0.036–0.046 ms, 2 hook runs; `soft_cat.lua 4@50`: 1.404–6.195 ms on AlmaLinux 8 and Ubuntu, 2 hook runs (`SP/logs/fr5-sp-*.log`, `flmt-*.log`).
- The SOFT runs use 1 hook run each (`SP/logs/flmt-*.log`).

## E-F78

Fact F78 (§3.2 of the specification). New in v6.

`SP/bench/cost_sweep.lua` and `cost_unpack.lua` with `FP`'s and the final `SP`'s plain `luajit.exe` (Windows release), alternating, 3 rounds, best of 7 runs per item and round, each run about 0.3 s; the machine ran nothing else (`SP/logs/cost-win.log`, `cost-unpack-win.log`; on build sp3 `cost-win-sp3.log`). "Interpreter" is `jit.off()`. ns per unit (the unit is what the new poll runs once for), fp → sp (`SP/RESULT.md` §8):

| Item (unit) | Interpreter | JIT |
|---|---|---|
| `math.max` of 10 numeric strings (argument; the C fallback) | 5.76 → 5.76–5.82 (+0.00) | 0.00–0.02 → 0.00–0.02 (the recorder folds the constant strings) |
| `string.char` of 10 numbers (argument) | 2.12–2.22 → 2.62–2.64 (+0.50: the poll and the second loop) | 0.017 → 0.017 (compiled; the C function does not run) |
| `table.concat` of 10 two-byte strings (element) | 4.32–4.39 → 4.56–4.61 (+0.24) | 2.87–2.88 → 4.04–4.08 (+1.17 per element, +11.7 ns or +41 % per call: the call is no longer compiled) |
| `table.concat` of 1,000 two-byte strings (element) | 2.81–2.88 → 3.05–3.06 (+0.24) | 1.35–1.36 → 1.53 (+0.18) |
| `table.concat` of 1,000 integers with `','` (element) | 20.53–21.00 → 20.59–20.88 (none measurable) | 20.53–20.71 → 20.59–20.77 (none measurable) |
| `table.insert(t, 1, v)` into 100 elements (moved slot) | 0.620–0.633 → 0.717–0.725 (+0.10) | 0.665–0.670 → 0.757–0.760 (+0.09; not compiled on either build) |
| `unpack` of 100 elements (element) | 1.11–1.18 → 1.23–1.24 (+0.06–0.12) | 1.01–1.07 → 1.22–1.27 (+0.15–0.20; not compiled) |
| `unpack` of 7,990 elements (element) | 0.667–0.677 → 0.723–0.727 (+0.05) | 0.667–0.670 → 0.737–0.747 (+0.07) |
| `string.find(s, '^[%w_]*')` over 1 MB (char of a set) | 2.50–2.51 → 2.60–2.62 (+0.11) | 2.49–2.52 → 2.62–2.63 (+0.13; matching is never compiled) |
| `string.find(s, '^a*')` over 1 MB (char, no set) | 1.08–1.09 → 0.87 (−0.21) | 1.09–1.10 → 0.87 (−0.21) |
| `o .. o` with a Lua `__concat` (metamethod call) | 9.20 → 9.40–9.50 (+0.2–0.3) | 0.17–0.20 → 0.17–0.20 (compiled; `lj_meta_cat` does not run) |

- The poll itself (one load and one branch) is below the resolution where the loop does other work per unit. `string.char`'s +0.5 ns is the poll and the second loop together. On build sp3 `unpack` cost 0.85–0.87 ns per element of 100 against fp's 0.82–1.04, so part of the final `unpack` difference is code placement; the faster `'^a*'` loop is code placement too.
- No skip costs nothing with no request pending. With requests, the hook runs once at the next poll for each request that arrives (E-F72).
- `string.format`'s poll: E-F70 ("Cost", 0–0.2 ns per conversion). The fallback polls of F67 were not measured.
- One machine, Windows release only, plain `luajit.exe`; the JIT numbers depend on what the recorder does with each benchmark loop. The worst value of the row, +41 %, is the call of 10 short strings.
- (v7, the sixth review, evidence-3) v6's row said that the difference per step stays near the resolution of the measurement. The table above resolves it: `string.char` +0.40 to +0.50 ns per argument (about +20 %), `table.insert` +0.09 to +0.10 ns per moved slot (about +15 %), `table.concat` of 1,000 strings on a trace +0.18 ns per element, `unpack` of 100 elements on a trace +0.15 to +0.20 ns; build sp3 gives the same differences (`SP/logs/cost-win.log`, `cost-unpack-win.log`, `cost-win-sp3.log`). The row now says a fraction of a nanosecond, largest for `string.char` in the interpreter.

## E-F79

Fact F79 (§3.2 of the specification). New in v6.

**Row 3 of the merged table** (`C/TABLE.md`). `lj_tab_resize` (`lj_tab.c:231-292`): the reinsert loop (`:281-290`, also `:275` for an array shrink) calls `lj_tab_set` per key, which walks the chain: O(n²) in one call. Callers: `rehashtab` from `lj_tab_newkey` (TSETV and TSETS, `rawset`, `table.insert`, the JIT's NEWREF); `lj_tab_reasize` (BC_TSETM at `vm_x64.dasc:4101`, `lj_parse.c:1811`, `lj_record.c:1746`); the parser's constructor templates (`lj_parse.c:1763`) and constant tables (`:216`, `:230`; v7: build-tree lines). `hashnum` (`lj_tab.h:45`) has no seed. A poll cannot run inside the reinsert loop: the new node array holds only part of the keys, and only a local refers to the old one.

- 524,288 non-integer doubles with one `hashrot` value fill a table of 2^19 nodes; the next new key rehashes to 2^20 nodes (`S1/rh_rawset_524288.lua`; 2^20 keys cannot rehash under the cap). 216,298 ms Windows assert, 201,497 ms Windows rel, 198,768 ms AlmaLinux 8 rel (`S1`); rerun 200,885 ms Windows rel (`C/logs/rr-win-rel.log`). 131,072 keys: 6.3–18.5 s (`S1`, `S3`).
- The parser route (D48 does not cover it): `load` of a constructor `{[k1]=1, …}` with colliding keys rehashes the template at every power of two between two per-token polls (`C/bios/parse_coll_*.lua`). HARD inside `load` of 65,537 keys → 2,605 ms (gate+5,200 ms; `C/logs/pgap-win.log`), 131,073 keys → 9,720 ms (`C/logs/batchA-win.log`); the longest gap between two reader calls of a `load` reader 2,925 and 2,821 ms (65,537 keys, Windows rel and assert) and 11,757 ms (131,073 keys) (`C/logs/pgap-win.log`); AlmaLinux 8 rel 766 ms at gate+5,000 ms (`C/logs/alma1.log`). A TDUP of such a template followed by TSETM repeats the rehash once per run of the instruction (by reading).
- The sweep's prototype changes nothing here (`SP/RESULT.md` §5, §9; `SP/logs/mt-*.log`, `parse-*.log`): `C/rr_rh_rawset_524288.lua` fp no return 120 s after the request; sp 268.70 s (rel) and 233.68 s (assert) under load. `S1/rh_rawset_131072.lua` and `rh_tset_131072.lua`: 11.5–14.3 s on both builds. `C/parse_coll_65537.lua 2@5200`: fp 0.105 ms and 761.5 ms, sp 1.82 s and 1.40 s; the longest gap between two reader calls 3.26 s on sp and 3.28 s on fp. The worst value of the row, 270 s, is the sp release run.
- Cobalt: LuaJIT's keys do not collide there (0.8–0.9 ms after `hardAbort()`; the parser route 2.3 ms, the longest reader gap 4.4 ms; `C/logs/cobalt-critic.log`). Keys crafted for Cobalt's `Double.hashCode` give the same stretch: 30.6 s for one TSET, 31.1 s after HARD (`S3`).
- The two fixes: (a) reinsert without the lookup: the keys are distinct and the new hash part is empty, so `resize_slot` returns the array slot or calls `lj_tab_newkey` (`S3`; prototyped on Windows release only: the 131,072-key rehash takes 1.9 ms, layouts identical over 14 seeds; not with the full regression and not with the no-skip rule). It covers every caller of `lj_tab_resize`, the parser and TSETM included, but not lookups (rows 4 and 12). (b) A per-state seed in `hashnum` and in the JIT's inline `hashrot` (`lj_asm_x86.h` `asm_href`/`asm_hrefk`, `lj_asm_arm64.h`) (`S1`, not prototyped): it removes the whole class, rows 4 and 12 included.
- A rehash inside a callee (for example `__concat = table.insert` on a table with colliding keys): by reading, not run (`SP/RESULT.md` §9, §10).

## E-F80

Fact F80 (§3.2 of the specification). New in v6.

**Rows 10 and 11 of the merged table** (`C/TABLE.md`). Patch 01 tests `intr` only at a trace's start and loop (`lj_record.c:2932-2947`), and `lj_dispatch_intrpoll` refuses to run on a trace (`lj_dispatch.c:475`, v7).
- Row 10, data-sized string calls on a trace (`recff_string_find`, `lj_ffrecord.c:944-984`, CALL `lj_str_find`; `recff_string_rep`, `:910`, `lj_buf_putstr_rep`; the `upper`, `lower`, `reverse`, `sub` and `format` recorders): 160 plain `string.find(A[i], 'aaaaaaaaaaab', 1, true)` calls over a 28 MB subject of `'a'` in one function trace (2,896 IR in plain luajit; one call about 100 ms; 170 calls do not compile): 17,404 ms Windows assert, 16,355 ms (HARD) and 16,628 ms (CLOSE) Windows rel, 14,651 and 15,037 ms AlmaLinux 8 rel and assert (`C/bios/jit_find_160.lua`; `C/logs/jitcalls1.log`, `batchA-win.log`, `alma1.log`, `jit-traces-plain-win.log`). `string.rep('ab', 15e6)` × 440 in one trace: 10.3 s. `S4`'s 400 `upper` of 14 MB: 1.76–2.05 s. (v7) Cobalt (no JIT) ends the shape after the call in flight: 35.4 ms (`C/logs/cobalt-critic.log`).
- Row 11, string-to-number conversions on a trace (IR_STRTO from `lj_ir.c:404`, `:418`, `lj_opt_narrow.c:469`, `:485`, `:517`, `lj_ffrecord.c:378`; `asm_strto` calls `lj_strscan_num`; also `recff_math_minmax`, `lj_ffrecord.c:662`, and `recff_string_char`, `:890`): `x = x + A[i]` × 400 in one loop trace, each `A[i]` a 29 MB numeric string: 13,113 ms AlmaLinux 8 rel on a 1 MiB thread, 12,415–12,977 ms AlmaLinux 8 rel, 8,839–11,178 ms Windows assert, 8,741 ms Windows rel (`S4`). `math.max` and `string.char` on a trace: up to 763 ms (`S1`, `S2`, `S3`).
- The sweep's prototype changes neither (`SP/RESULT.md` §5, §9): `C/jit_find_160.lua` 16.50–17.72 s, `jit_rep_440.lua` 10.03–11.36 s, `S4/jit_upper_400.lua` 1.87–2.21 s, `S4/jit_strto_400.lua` 8.72–9.45 s, on fp and sp (`SP/logs/mt-*.log`). The worst value of the row, 17.7 s, is `jit_find_160` on sp release. `jit_mathmax_200`, `jit_max_trace` and `jit_char_trace` end 2.7–15.7 ms after HARD on sp: in these bios the long part ran in the interpreter, while the JIT recorded the loop again after the side exit at the gate. No bios kept those conversions on a compiled trace after the request; by reading, `recff_math_minmax` and `recff_string_char` still emit IR_STRTO, which row 11's fix would cover.
- The fixes (`S4`, not prototyped): after each IR call whose cost grows with its data, emit patch 01's `intr` test (an XLOAD of `&g->intr`, BAND 0xff, EQ 0 as a guard) in `lj_ffrecord_func` and at BC_LEN in `lj_record.c` (`:2453`, `:1214`; v7); the list must include `lj_str_find`, `lj_buf_putstr_rep`, `_upper`, `_lower`, `_reverse`, `lj_buf_puttab`, `lj_str_new`, `lj_tab_len` and the `lj_strfmt_put*` calls, and an `intr` test after every CALL avoids the list. For row 11: an `intr` test after each IR_STRTO, or the recording aborts at a string coercion, so that the interpreter bounds it to one bytecode; NYI for string arguments in `recff_math_minmax` and `recff_string_char` covers only those two recorders. Row 9 (`table.concat` on a trace) is closed by D50 (E-F68).
- The trace evidence is plain luajit's trace list (`jit.util.traceinfo`) and the hook count and timing in the machine; only the loop and function shapes named here were tried, and other bodies may hold more calls per trace run (`C/TABLE.md` §3).
- (v7, the sixth review, breaker-6-1) `#t` on a trace. BC_LEN on a table records IR_ALEN (`lj_record.c:2453`, and `:1214` through `rec_mm_len` with LJ_52), which the assembler lowers to a call of `lj_tab_len` (`lj_asm.c:1779-1780`). With the last array slot set and a hash part that holds one chain of colliding number keys, `tab_len_slow` (`lj_tab.c:630-652`) makes about 30 absent integer probes, and each walks the chain; stores between the `#t` defeat ALEN forwarding, so one trace iteration makes hundreds of such calls. Bios: `r6-break/bios/c1_jit_len_*.lua`, `c2_jit_len_262144_1000_hard.lua`, `c2_jit_len_262144_1300_hard.lua`, `c2_jit_len_524288_1000_hard.lua` (an array of 1,024, N − 64 colliding keys from the generator of `SP`'s `soft_unpack.lua`, 20 doubling integer keys; the body runs 300 times to compile, then `t.gate()` and the large run). Request → return on the tag `sp`: N = 2^18, 1,000 `#t` per iteration, HARD 4,000 ms after the gate: 2,740.8 ms; 1,300 per iteration, HARD at 5,000 ms: 2,868.7 ms (`H/results/win-rel-sp-r6c3.win-1/`); HARD 200 ms after the gate, 1,300 per iteration (262,080 keys): 3,382.8 ms, and 1,000 per iteration: 2,603.0 ms (review probe: `r6-verify/breaker-6-1/res-v1-win/table.tsv`); N = 2^17: HARD 421.6 ms, CLOSE 221.0 ms; N = 2^18: HARD 659.3 ms (`H/results/win-rel-sp-r6c2.win-1/`); N = 2^19, HARD at 9,000 ms: 1,450.7 ms (`win-rel-sp-r6c4.win-1`); AlmaLinux 8 rel 320.7 and 828.4 ms (`alma-rel-sp-r6c.lin-1`); Ubuntu under ASan and UBSan 148.5, 442.8 and 444.0 ms (`ubu-san-sp-r6c.lin-1`). One iteration with no request: 400 `#t` take 210 ms at 2^16, 472 ms at 2^17 and 1,013 ms at 2^18; one iteration of 1,000 `#t` at 2^18 takes 3,140.8 ms. The time doubles with the chain, so 2^19 with 1,000 `#t` projects to about 6 s per iteration. Every run ended ABORTED, `cm_free` 0, with no ASSERT and no sanitizer report. In the interpreter the re-armed hook ends the loop after one `#t`, and the loop neither allocates nor creates keys, so neither the GC nor a rehash (F79) causes the stretch. The row and §1.1's second known gap name `#t` now.

## E-S2.3

§2.3 (corrections to the S6a row). Evidence that only §2.3 states.

- §2.3 item 2 (line 128): M1.md:461 says "S6a whitelists one function", but neither check can do that (reader probe: `c-side/lintsim.log`).
- §2.3 item 3 (line 131): With OR-only bits, a SOFT left over from one unit kills the next one at once (reader probe: `luajit-runtime/hard2.log` `idle_soft`).
- §2.3 item 7 (line 139): A hard abort ends with `LUA_YIELD` (a hook yield), `LUAJIT_ERRABORT` (an abort error that nothing caught, D49; `LUA_ERRRUN` without D49), `LUA_ERRMEM`, or even 0 (the coroutine returned after a caught throw) (probe: `W/rel.log` `h_loop`, `h_uncaught_gsub`, `h_tail_return`; reader probe: `luajit-runtime/hard.log` `h_oom_uncaught`).
- §2.3 item 11 (line 143): But `MachineSpecs.Env.event` never calls `reset()` (`MachineSpecs.java:250-261`), so a second soft abort can never fire, on either machine (reader probe: `java-side/timeout-probe.log` §8).
- §2.3 item 13 (line 145): 13. **"`close()` from another thread gives `TIMEOUT` within 100 ms, and the worker frees the state."** It holds while Lua runs: 0.04 ms from the request to the return of `cm_resume` (probe: `W/rel.log` `close_loop`); Cobalt 0.19 ms (probe: `W/cobalt-s6a.log` `close_while_running`). […] It cannot hold while a host call blocks (scenario 19 allows 2 s for `close()` to return, M1.md:925), in unpolled C work (F68, F71), or during `lua_close` (~40 ms for 64 MiB, M1.md:1112).
- §6.3 scenario 66 `close_runaway` (line 1498): none (Cobalt 0.19 ms)

## E-S4.9

§4.9 (patch 01, the count hook at the stack limit, D47). The prototype's files, and probe results that only §4.9 states.

- §4.9 (line 837): The prototype's patch file is `PC/patches/01-interrupt.patch`; its diff against the repository's copy is `PC/01-interrupt.patch.diff`, and the code against the patched tree is `PC/callhook-vs-patched.diff`.
- §4.9, "Termination" (line 885): The hook never runs, and `aborting` stays 0. The repository's LuaJIT ends the same way (review probe: `r2-c-luajit/drv/r2bios/hr_J*.lua`; `r2-verify-c-luajit/logs/hr-*.txt`: ERROR 0.72–1.40 ms after the request).
- §4.9, "The patch file" (line 889): The prototype built release and assert LuaJIT on Windows and on AlmaLinux 8 from the vendor tree with all eight patches; every other source file is byte-identical to the repository's build tree.
- §6.4 (line 1532): A request within 21 slots of the limit while the stack already has the headroom size, with no `pcall` below it (ERROR `stack overflow`, §4.9; only the review's `hr_J` probe reaches it).

## E-S4.10

§4.10 (patch 07, the parser poll, D48). The prototype's files, and probe and build results that only §4.10 states.

- §4.10 (line 895) (count; v6 counts the hunks of the regenerated patch in §4.0 instead, E-S4.12): `07-interruptible-patterns.patch` gains five hunks in four files.
- §4.10 (line 895): The prototype's regenerated patch file is a drop-in replacement, `PL/regen/07-interruptible-patterns.patch`; the code against the patched tree is `PL/lexpoll.diff`.
- §4.10, "Yield" (line 909): A probe ends with `hooks=1` when nothing catches it, and with `hooks=2` when a `pcall` catches it and the next bytecode aborts. Before D49's `load` lines, `load(function)` returned `nil` and the next bytecode aborted (`hooks=2`). With them, `load` re-raises the abort, and such a case ends with `hooks=1` (`PH/RESULT.md` §7.2).
- §4.10, "Built together" (line 919): The combination of 01 (D47), the D39 lines and 07 (D48) was built and run on Windows, release and assert (review probe: `r2-c-luajit/`, `r2-break/`): no regression case changes, and the D47 and D48 cases keep their results. The round-2 review also ran its bios on AlmaLinux 8, and further shapes on the combined build ended as this spec says: parses nested near LJ_MAX_XLEVEL, hook yields in coroutines that `load` readers resume, a 20 MB live heap under allocation churn, and requests that race `api_call`'s guard (`r2-break/logs/deepparse.log`, `readers.log`, `gc_big.log`, `guard_race2.log`).
- §9, risk "Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes …" (line 1721): The round-2 review built D39, D47 and D48 together, the D49 prototype built all four, and the prototypes `YG` and `FP` added D50's polls on Windows, AlmaLinux 8 and Ubuntu 26.04 (§4.10, §4.11, §4.12); step 1 builds all five in the repository.

## E-S4.11

§4.11 (patches 01 and 07, the abort error, D49). The prototype's files, which step 1 of §8.2 starts from, and results that only §4.11 and its dependents state.

- §4.0 (line 314): The D49 prototype applied its regenerated 01 and 07 with the script unchanged.
- §4.5 (line 725) (the source lines of the build tree; §4.11 gives those of the prototype's tree): D49 does not need D39: `load` re-raises the abort error, and the catching `pcall` frame or resume base clears HOOK_ACTIVE (`lj_err.c:155`, `:185`).
- §4.9 (line 837): The D49 prototype regenerated patch 01 with the D47 and D49 hunks: `PH/regen5/patches/01-interrupt.patch` (§4.11).
- §4.10 (line 895): The D49 prototype regenerated it again with D49's `load` lines: `PH/regen5/patches/07-interruptible-patterns.patch` (§4.11).
- §4.11 (line 924) (count): `01-interrupt.patch` gains four file sections: `lj_err.c`, a second block in `luajit_rolling.h`, `lib_base.c` and `Makefile.dep`.
- §4.11 (line 924): The prototype's regenerated patch files are drop-in replacements that also carry D47 and D48: `PH/regen5/patches/01-interrupt.patch` and `PH/regen5/patches/07-interruptible-patterns.patch`. The code against the combined tree is `PH/hunk/hardabort.diff`. The `machine.c` change against the round-2 review's machine is `PH/hunk/machine_ha-vs-fix.diff`; it has a `CM_UNPINNED` switch for a probe comparison, which the real change drops. The LuaJIT line numbers in this section refer to the working tree of `PH/combined` (vendor 047efd3b, the patches of D39, D47 and D48, and the D49 hunk), not to the build tree at 9b5cb5f.
- §4.11 (line 1010): In the regenerated 07, only the `load` hunk changes, and the `lj_dispatch.c` hunk numbers move by 3 and 24 lines.
- §4.11 (line 1011): The repository's `build-patched-luajit.sh` applied the regenerated set, 01–08, with no skip. The built objects equal the probed ones except `lj_load.o`, which lacks the D39 lines: they go into patch 02 (§4.5).
- §6.1 13k (line 1152): The first ends ABORTED through D49's re-raise: the catching `pcall` frame or the resume base clears HOOK_ACTIVE (review probe: `r3-c-luajit/logs/nod39.log`, `r3-javaparity/logs/t6c-load-nod39.log`).
- §8.2 step 1 (line 1599): The prototype's `PH/regen5/patches/01-interrupt.patch` and `07-interruptible-patterns.patch` carry D47, D48 and D49; the D39 hunk goes into 02, 07 gains the D50 hunks (`YG/ffpoll.diff`, and the `lj_strfmt.c` section `FP/fmtpoll-patch07.diff`), 07's comments are reworded (§4.10), and its header gains the D50 polls (the title line, a `lib_base.c` sentence: the `tostring` and `pairs`/`ipairs` C fallbacks poll first, and an `lj_strfmt.c` item: `lj_strfmt_putarg` polls before each conversion; §4.12).
- (v6, §4.0's hunk counts) Counted from the `@@` lines of the files: `PH/regen5/patches/01-interrupt.patch` has 11 file sections and 19 hunks (`Makefile` 1, `Makefile.dep` 2, `lib_base.c` 2, `lj_dispatch.c` 3, `lj_err.c` 4, `lj_obj.h` 1, `lj_record.c` 2, `lj_state.c` 1, `lj_state.h` 1, `lj_trace.c` 1, `luajit_rolling.h` 1). The repository's `natives/luajit-patches/01-interrupt.patch` at 9b5cb5f has 6 and 8 (`Makefile` 1, `lj_dispatch.c` 2, `lj_obj.h` 1, `lj_record.c` 2, `lj_trace.c` 1, `luajit_rolling.h` 1), and its `02-xpcall-handler-in-hook.patch` has one hunk (`lj_err.c`).

## E-S4.12

§4.12 (patch 07, the fast-function and format polls, D50). The prototypes' files, which step 1 of §8.2 starts from, and build results that only §4.12 states. E-F67 and E-F70 hold the measurements.

- §4.12 (line 1026) (count; v6 counts the hunks of the regenerated patch in §4.0 instead): `07-interruptible-patterns.patch` gains two hunks in `lib_base.c`, a poll in each of two functions (F67), and a file section `lj_strfmt.c` with two hunks: `#include "lj_dispatch.h"` and a poll before each conversion of `string.format` (F70).
- §4.12, "The `lib_base.c` hunks" (line 1027): The prototype's diff against `PH`'s combined tree is `YG/ffpoll.diff`. It built `YG/lj-ff-rel` and `YG/lj-ff-assert`, in which only `lib_base.o` differs from `PH`'s objects.
- §4.12, "The `lj_strfmt.c` section" (line 1028): The prototype's git-format section for patch 07 is `FP/fmtpoll-patch07.diff`; it goes after the `src/lj_str.c` section, because git orders the files by path. No other patch touches `lj_strfmt.c`: the vendor file (047efd3b, blob 7b441f6) equals the file after patches 01–06, so the hunk offsets hold, and `git apply` of the section on a copy of the vendor file applies cleanly. The prototype built `FP/lj-fp-rel` and `FP/lj-fp-assert` from `YG`'s trees; only `lj_strfmt.o`, `libluajit.a` and `luajit.exe` were rebuilt.
- §8.2 step 1 (line 1599): The prototype's `PH/regen5/patches/01-interrupt.patch` and `07-interruptible-patterns.patch` carry D47, D48 and D49; the D39 hunk goes into 02, 07 gains the D50 hunks (`YG/ffpoll.diff`, and the `lj_strfmt.c` section `FP/fmtpoll-patch07.diff`), 07's comments are reworded (§4.10), and its header gains the D50 polls (the title line, a `lib_base.c` sentence: the `tostring` and `pairs`/`ipairs` C fallbacks poll first, and an `lj_strfmt.c` item: `lj_strfmt_putarg` polls before each conversion; §4.12).
- (v6) The sweep's prototype regenerated patch 07 as a drop-in for step 1: `SP/regen/07-interruptible-patterns.patch`. It is `FP`'s patch 07 (`PH/regen5/patches/07-interruptible-patterns.patch` plus `YG/ffpoll.diff` and `FP/fmtpoll-patch07.diff`) with the change of §4.12 and the new header (`SP/regen/sp07-header.txt`) and doc comment of `lj_dispatch_intrpoll` (`SP/regen/intrpoll-doc.txt`); `SP/regen/hunks-for-result.txt` shows the new hunks. The chain check: `git archive` of `vendor/luajit` at 047efd3b (read only), `PH/regen5` patches 01–06, the new 07, then `PH/regen5` 08, all with `git apply -v`; the new 07 applies with 14 "Applied patch … cleanly" lines and no offset (`SP/regen/a7-final.log`), and 08 applies cleanly with offsets in 21 hunks, as on `FP`'s state of 07 (`a8-final.log`, `a8-fp.log`). The result (`SP/regen/chk-final`) equals `SP`'s Windows source tree (`SP/lj-sp-rel/src`, ignoring CR) in every `.c`, `.h` and `.dasc` file except `lj_load.c` (the D39 lines, which step 1 puts into patch 02); the same check on `FP`'s state of 07 gives the same difference (`chk-fp`). No other patch touches `lib_math.c`, `lj_buf.c`, `lj_ffrecord.c` or `lj_meta.c`. The regenerated patch lacks only §4.10's rewording (the rethrow also covers a Lua stack overflow in the parser) and the fourth line of the `lj_strfmt.c` poll comment (`sb is G->tmpbuf: …`, §4.12), which round 5 added; neither depends on the sweep (v7).
- (v6, §4.0's hunk counts) Counted from the `@@` lines: `SP/regen/07-interruptible-patterns.patch` has 14 file sections and 38 hunks (`lib_base.c` 4, `lib_math.c` 2, `lib_string.c` 10, `lib_table.c` 3, `lj_buf.c` 2, `lj_dispatch.c` 2, `lj_dispatch.h` 1, `lj_ffrecord.c` 2, `lj_lex.c` 3, `lj_meta.c` 2, `lj_obj.h` 1, `lj_parse.c` 2, `lj_str.c` 2, `lj_strfmt.c` 2). The repository's `natives/luajit-patches/07-interruptible-patterns.patch` at 9b5cb5f has 6 and 17 (`lib_string.c` 9, `lib_table.c` 2, `lj_dispatch.c` 2, `lj_dispatch.h` 1, `lj_obj.h` 1, `lj_str.c` 2). The restructure found that v5's counts followed two rules (§4.10 left out its two `#include` lines, §4.12 counted its `#include`); v6 counts `@@` lines only.

## E-S6.1

§6.1 (Tier 0). Case names of the writer's probe and notes on the prototypes' counts that belong to no fact.

- §6.1 13c (line 1133): Two bounded loops in one `pcall` each, SOFT sent twice in the unit: exactly one raised (probe `s_once`).
- §6.1 13c (line 1134): Three units of `pcall(loop); coroutine.yield(e)`, with `cm_request(0)` after each (the `reset()`): three YIELDs, each filter `bios.lua:2: Too long without yielding`; then HARD → ABORTED (probe `units`).
- §6.1 13c (line 1135): SOFT requested while idle, then `cm_request(0)`: the next unit runs normally (probe `clear`).
- §6.1 13c (line 1137): SOFT from a host call (`t.req(1)` on line 1): `bios.lua:2: …` (probe `soft_in_host`).
- §6.1 13q (line 1247): The prototypes' counts below are totals for the whole run, so they bound the count from the gate.
- (v6) 13r `fmt_soft_normal` is the fifth review's `fmt_i21` (review probe: `r5-consistency/skip/bios/fmt_i21.lua`; E-F70).
- (v6) The sources of 13s, and what the sweep's prototype gave (sp, the final build; E-F74, E-F75, E-F77): `max_long` is `r5-verify-break/mathmax_long_29k.lua` (19 hook runs for the whole run on every platform; CLOSE ran on `S1/mm_max_29k_1mb.lua`, the same shape); `min_long` is the shape of `S1/mm_min_29k_1mb.lua` (Windows); `char_long` is `r5-verify-break/strchar_long_7990.lua` (2 hook runs); `concat_maxdbl` is `S4/k_f68_concat_2m.lua` without its comment line (1 hook run); `concat_jit` is `S4/jit_concat_100.lua` (5 hook runs); `insert_sparse` is `S3/ins_sparse_17.lua` without its four comment lines (1 hook run; report 5.37002e+08); `unpack_coll` and `soft_unpack` are `SP/bios/soft_unpack.lua`, whose key generator is that of `C/bios/unpack_coll_*.lua` (CLOSE ran at 50 ms, 2 hook runs); `cat_unpack` is `C/bios/cat_unpack_coll_4096.lua` (1 hook run; HARD at 1 ms on every platform, CLOSE at 100 ms on Windows); `set_scan` is `C/bios/class_u29_hard.lua` (2 hook runs); `fmt_concat` is `S2/f70_fmt_tostring_concat1e308.lua` without its two comment lines (2 hook runs); the SOFT bios are `SP/bios/soft_*.lua` (1 hook run each; `soft_cat_fn` ran on Windows only); `concat_soft_normal` is `SP/bios/i21_concat.lua`; `i21_break_char` is `SP/bios/i21_char.lua`, run with `SP/m/machine_probe.c` (`PROBE_BAD`: `lua_pushfstring` and `lua_pop` before the normal return), which `cm_test_i21break`'s mode 1 stands for; `i21_break_unpack` is `FP`'s `fpbuf` T3 in the machine, with mode 2 standing for `fpbuf`'s mode 2 (a full GC). The files under `bios/` keep the bios text; their first comment lines are reworded with the same line count.
- (v7, the sixth review, native-and-patches-2) `i21_break_unpack` is reworked: its bios is the one that the final check ran, `FC/bios/i21_break_unpack.lua` (lines 2–49 of `soft_unpack.lua`, then the case's six lines), whose two comment lines `bios/i21_break_unpack.lua` rewords; apart from those lines and one blank line, it is the verifier's `r6-verify/native-and-patches-2/bios/fix_coll.lua`; mode 2 still stands for `fpbuf`'s mode 2 (a full GC). Its results: E-F75.
- (v7, the sixth review, consistency-4) `set_scan`'s 2 hook runs are the whole run: no hook runs before the first gate, one serves the SOFT inside the first gate's `pcall`, and one serves the HARD after the second gate (`SP/logs/flmt-lxg-ubu-sp-assert-san.log:58` `hooks=2`; `SP/linux/lxg.c:139-142` reads `cm_test_abort` only after the run). A count taken at the second gate gives 1, so 13q–13s count from the first `t.gate()`.

## E-S6.3

§6.3 (Tier 2). The sources of the Cobalt column, and values that only §6.3 states.

- §6.3, "Harness changes" (line 1464): A trigger helper runs an action on `spec-trigger` a delay after the k-th `t.gate()` (50 ms unless the scenario gives another: 20 ms for scenarios 68 and 68b, whose parse ends about 90–100 ms after the gate, and for scenario 72, as the prototype ran it), and optionally a second action 50 ms after `marks` reaches k2.
- §6.3, "Harness changes" (line 1466): The Cobalt column is `W/cobalt-s6a.log` (the same bios, `t.out` in place of `term.write`), except where a cell names another probe: scenario 63 (`cct-contract/timeout-probe.log`) and the scenarios that the review and the prototypes added (their own Cobalt runs). The LuaJIT side is `W/rel.log`, a review probe, a prototype, or the frame rule, as noted.
- §6.3 scenario 55g `soft_coroutine` (line 1482): none (review probe: `r1-parity/cobalt-r1-summary.log` `co_soft`)
- §6.3 scenario 55h `soft_format_tostring` (line 1483): none (review probe: `r1-parity/cobalt-r1-summary.log` `format_tostring_soft`)
- §6.3 scenario 61a–k `hard_*` (line 1489): none ((k): review probe: `r1-parity/cobalt-r1-summary.log` `format_tostring_hard`)
- §6.3 scenario 66 `close_runaway` (line 1498): none (Cobalt 0.19 ms)
- §6.3 scenario 71 `hard_before_create` (line 1504): none (Cobalt: TIMEOUT, marks 0; review probe: `r2-java-parity/cobalt-r2.log` `71`)
- §9, risk "The S2 and S6a tests rely on wall-clock triggers (50 ms …" (line 1727): Scenarios 68 and 68b trigger 20 ms after the gate, because their parse lasts about 90–100 ms; a faster machine shrinks that margin.

## E-S7

§7 (decisions). Measurements and probes that only an alternative of a decision states.

- §7 D43, alternative (a) (line 1575): (a) A scheduler that clamps the budget to 300 ms, wrapping the real `ComputerThread` (reader probe: `cct-contract/e2e-probe3.log`): the same Monitor code, shorter runs, but a timeline CC:T never uses.
- §7 D47, alternative (a) (line 1579): (a) **Re-arm only, no headroom** (the review's `lj_dispatch_fix.c`): it allocates nothing and ends every HARD, but a SOFT in the window reaches the program as `stack overflow` and is raised after its `pcall`.
- §7 D49, alternative (b) (line 1581): (b) **No Lua `pcall` frame catches it; only C frames do:** one throw per C frame, but the search phase of SEH and DWARF walks the frames again for each native frame, so the cost is quadratic in the C frames: 58.6–61.8 ms for 4,000 nested `sort` comparators (default: 4.25–7.74 ms), 121–240 ms for 8,000–16,000 levels on an 8 MiB thread.

## E-S9

§9 (risks). Coverage that only a risk row states.

- §9, risk "Rebuilding LuaJIT for D39, D47, D48, D49 and D50 changes …" (line 1721): The hunks are small: D39 two lines, D47 one changed function and two new ones, D48 five hunks, D49 one status, one API, one unwinder helper and three re-raise sites, D50 three polls (two in `lib_base.c`, one in `lj_strfmt.c`).
- §9, risk "Hook yields and hook errors on Linux x64 unwind through …" (line 1726): The prototypes ran hook yields and hook errors on AlmaLinux 8 (`PC/logs/linux.log`, `PL/linux/linux.log`), and the review ran hook errors on Ubuntu 26.04 (`r1-c-luajit/lx.log`, 2,000 soft-abort units).
