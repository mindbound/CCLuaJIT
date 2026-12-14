# S6a: bios files of Tier 0 items 13m and 13s

These files are the exact bios texts of S6a.md §6.1, items 13m (the Lua stack limit, D47) and 13s (the sweep's polls, D50).

## Item 13m

The `stkov_*` files are the bios of item 13m. The probes of the S6a review built them in C. `machine_test.c` uses the same text byte for byte, because the expected k ranges and line numbers follow from it.

Every file has the same core:
- `leaf(...)` sets `reached` and, in loop mode, runs a loop.
- `rec(n, k)` declares 180 locals (`local a1, a2, …, a180`) and calls `leaf(unpack(PAD, 1, k))` at depth 0. `PAD` holds 1 to 300.
- A binary search finds `lo`, the deepest depth whose leaf is reached. `pcall(rec, lo, k)` then enters the leaf with k pad values near the Lua stack limit.

| File | Lines | Case in 13m | Host functions |
|---|---|---|---|
| `stkov_scan.lua` | 26 | Scan: one unit per k from 125 to 160. The leaf loops on line 5; line 9 is `leaf(unpack(PAD, 1, k))`. | `t.gate` |
| `stkov_interp_5.lua` | 38 | Regular hooks, no request: an interpreted loop in the leaf at `kmax - 5`, then a probe at `kmax + 20`. | `t.report` |
| `stkov_cap2_5_0.lua` | 42 | The cap: (off, slack) = (5, 0). | `t.report`, `t.capnow`, `t.gate`, `t.mark` |
| `stkov_cap2_5_200.lua` | 42 | The cap: (off, slack) = (5, 200). | `t.report`, `t.capnow`, `t.gate`, `t.mark` |
| `stkov_cap2_10_0.lua` | 42 | The cap: (off, slack) = (10, 0). | `t.report`, `t.capnow`, `t.gate`, `t.mark` |

`stkov_interp_5.lua` and the three `stkov_cap2_*` files share a second form of the core, with the mode switches `lmode` and `rmode`. In `stkov_cap2_*`, every loop compiles before `t.capnow`, so no trace starts under the exhausted cap (F49).

The requests, the expected results and the results without D47 are in S6a.md §6.1, item 13m.

## Item 13s

These bios are too long to read inline, or a probe generated part of them (the colliding number keys, the concatenations of 194 and 198 operands, the 100 calls of `jit_concat_100.lua`). `machine_test.c` uses the same text byte for byte, because the expected line numbers follow from it. The first comment lines say what each file does.

| File | Lines | Case in 13s | Host functions |
|---|---|---|---|
| `jit_concat_100.lua` | 120 | `concat_jit`: 100 `table.concat` calls in one compiled function; the table grows to 1,048,576 copies of `1/3` after it compiles. | `t.gate` |
| `soft_unpack.lua` | 53 | `unpack_coll` and `soft_unpack`: `unpack(tt, 1, 7990)` over 65,536 number keys that share one hash chain; the `pcall` is on line 51. | `t.gate`, `t.report` |
| `i21_break_unpack.lua` | 56 | `i21_break_unpack`: `string.format` of `unpack(tt, 1, 7990)` over the keys of `soft_unpack.lua`, after a `pcall` that uses up the soft abort; run with `cm_test_i21break`'s mode 2. | `t.req`, `t.gate`, `t.report` |
| `cat_unpack_coll_4096.lua` | 58 | `cat_unpack`: one concatenation of 198 operands whose `__concat` is `unpack`, over a chain of 4,096 colliding number keys. | `t.gate` |
| `class_u29_hard.lua` | 27 | `set_scan`: `max_expand` over a 29 MB set, after a phase that finds a poll boundary. | `t.now`, `t.gate`, `t.report` |
| `soft_cat.lua` | 8 | CLOSE in a concatenation of 194 operands inside `pcall(function() … end)`. | `t.gate`, `t.report` |
| `soft_cat_top.lua` | 8 | `soft_cat_top`: a concatenation of 198 operands at the top level, on line 6. | `t.gate`, `t.report` |
| `soft_cat_fn.lua` | 11 | `soft_cat_fn`: the concatenation of `soft_cat.lua` in a function on line 6, and `pcall(f)` on line 9. | `t.gate`, `t.report` |

The key generator in `soft_unpack.lua`, `i21_break_unpack.lua` and `cat_unpack_coll_4096.lua` builds non-integer doubles that LuaJIT's `hashnum` puts into one hash chain (S6a.md F79). Building 65,536 such keys rehashes the table at each power of two, so `soft_unpack.lua` and `i21_break_unpack.lua` have a longer case watchdog (S6a.md §6.1, item 13s).

The requests and the expected results are in S6a.md §6.1, item 13s.
