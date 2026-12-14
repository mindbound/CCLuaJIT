# S6a: the TSan harness (Tier 0 item 15)

`EVIDENCE.md` holds the evidence of the specification; the bios files of Tier 0 items 13m and 13s are in `bios/`, with their own `README.md`.

| File | What |
|---|---|
| `tsan_interrupt.c` | The two racing-request rules of Tier 0 item 14 as a program of its own (S6a.md §6.1, item 15), because Tier 0 as a whole stops under ThreadSanitizer (`reports/s1-fixes.md:60`). Rule 1: one machine, a requester sends random bits from {0, SOFT} in a tight loop, 2,000 units, each YIELDs. Rule 2: 300 units on fresh machines, random bits from 0 to 7, the requester joined before `cm_free` (I15); each YIELD or ABORTED. |
| `ubuntu-tsan.sh` | Builds the assert LuaJIT of Tier 0 in `/tmp/cclj-tsan-s6a` (reused while its stamp matches), builds `machine.c` and the harness with `-fsanitize=thread` against it, runs the harness and counts the TSan reports. |

Run on Ubuntu 26.04 (gcc with libtsan), from the repository:

    bash docs/port-1.21.1/artifacts/s6a/ubuntu-tsan.sh

Pass: exit 0, both rules OK and no TSan report. gcc warns with `-Wtsan` about the two `__atomic_thread_fence` calls of `machine.c` (in `cm_hook` and `cm_request`); the script lists the two warnings and does not count them. TSan models neither the fences nor the VM's accesses to `intr` in the uninstrumented library, so a clean run covers races on the fields of `cm_machine`, not F42's ordering (F64).

Negative control: give the script a copy of `natives/src` in which `cm_request` also stores the new bits with a plain write after its compare-and-swap (`m->intr_req = nw;`):

    bash docs/port-1.21.1/artifacts/s6a/ubuntu-tsan.sh <copy-of-natives-src>

The script must exit 1 with data race reports that name `machine.c`: the plain write in `cm_request` against the atomic loads of `intr_req` by the owner (`cm_hook`, `cm_resume`, `api_call`'s guard).
