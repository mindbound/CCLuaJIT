#!/bin/bash
# S6a.md section 6.1, item 15: tsan_interrupt.c and machine.c under ThreadSanitizer, linked with an uninstrumented
# assert LuaJIT (F64), because Tier 0 as a whole stops under TSan (reports/s1-fixes.md:60). For Ubuntu 26.04 (gcc
# with libtsan). Not part of machine-test.sh or CI.
#
# usage: docs/port-1.21.1/artifacts/s6a/ubuntu-tsan.sh [<src-dir>]
#   <src-dir>  holds the machine.c and cclj_machine.h to test (default: natives/src). The negative control passes a
#              copy with one plain cross-thread access (README.md).
# Environment: TSAN_WORK (default /tmp/cclj-tsan-s6a): the LuaJIT tree, the program, build.log and run.log.
#   The assert LuaJIT is built there with build-patched-luajit.sh and the flags of machine-test.sh, and reused
#   while its stamp (as machine-test.sh writes it) matches. TSAN_TIMEOUT: seconds for the run (default 600).
# Counts: every "WARNING: ThreadSanitizer:" report by kind, and the data race reports that name machine.c in any
#   frame of the report (an access, or the allocation of the heap block). The harness touches a field of cm_machine
#   only in its host function, on the owner thread (rep is m->rep_buf), and TSan sees no access of the uninstrumented
#   VM (F64), so a race on a field of cm_machine names machine.c. TSan models no fences (F64): gcc's -Wtsan warnings
#   for the two __atomic_thread_fence calls are expected and listed; any other compiler warning stops the script.
# Exit 0: both rules hold and TSan reported nothing. 1: a rule failed, any TSan report, a crash, or no result in
#   time. 2: usage or build failure.
set -euo pipefail

die() { echo "ubuntu-tsan: $*" >&2; exit 2; }

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
SRC=${1:-$ROOT/natives/src}
[ -f "$SRC/machine.c" ] && [ -f "$SRC/cclj_machine.h" ] || die "no machine.c and cclj_machine.h in $SRC"
SRC=$(cd "$SRC" && pwd)
WORK=${TSAN_WORK:-/tmp/cclj-tsan-s6a}
TIMEOUT=${TSAN_TIMEOUT:-600}
TREE=$WORK/luajit-assert
OUT=$WORK/run
LUAJIT_SRC=$ROOT/vendor/luajit
PATCHES=$ROOT/natives/luajit-patches
ASSERT_FLAGS="-DLUA_USE_ASSERT -DLUA_USE_APICHECK"
command -v gcc >/dev/null 2>&1 || die "gcc not found"

echo "host: $(. /etc/os-release; echo "$PRETTY_NAME"), $(gcc --version | head -1)"
echo "source: $SRC/machine.c"

# The stamp of machine-test.sh, so that the tree here is the one Tier 0 builds on this host.
STAMP=$(
  echo "commit=$(git -C "$LUAJIT_SRC" rev-parse HEAD)"
  echo "extra=$ASSERT_FLAGS"
  echo "inputs=$(cat "$PATCHES"/0*.patch "$PATCHES/build-patched-luajit.sh" | sha256sum | cut -c1-64)"
  echo "compiler=$(gcc -dumpmachine) $(gcc -dumpfullversion 2>/dev/null || gcc -dumpversion)"
  echo "libc=$(ldd --version 2>&1 | head -1)"
)
if [ -f "$TREE/src/libluajit.a" ] && [ "$(cat "$TREE/cclj-assert.stamp" 2>/dev/null)" = "$STAMP" ]; then
  echo "== reusing the assert LuaJIT in $TREE"
else
  echo "== building the assert LuaJIT into $TREE (log: $WORK/luajit-build.log)"
  mkdir -p "$WORK"
  TARGET_CFLAGS= bash "$PATCHES/build-patched-luajit.sh" "$LUAJIT_SRC" "$TREE" "$ASSERT_FLAGS" \
    > "$WORK/luajit-build.log" 2>&1 || { tail -30 "$WORK/luajit-build.log" >&2; die "LuaJIT build failed"; }
  printf '%s\n' "$STAMP" > "$TREE/cclj-assert.stamp"
fi
echo "$STAMP" | sed 's/^/   /'
read -r -a XCF <<< "$(sed -n 's/^xcflags=//p' "$TREE/cclj-build.txt")"

# Tier 0's flags, plus -fexceptions: a Lua error or hook yield unwinds through cm_hook, and only the cleanups that
# -fexceptions adds keep TSan's shadow stack, and so its report stacks, in step with the real one.
rm -rf "$OUT"
mkdir -p "$OUT"
CFLAGS=(-std=gnu99 -g -O1 -DCCLJ_TEST -DCCLJ_DEBUG -Wall -Wextra -funwind-tables -fexceptions "${XCF[@]}"
        -I"$TREE/src" -I"$SRC" -fsanitize=thread -fno-omit-frame-pointer -fdiagnostics-plain-output)
echo "== gcc ${CFLAGS[*]} -o $OUT/tsan_interrupt $SRC/machine.c $HERE/tsan_interrupt.c $TREE/src/libluajit.a" \
     "-lm -ldl -pthread"
LC_ALL=C gcc "${CFLAGS[@]}" -o "$OUT/tsan_interrupt" "$SRC/machine.c" "$HERE/tsan_interrupt.c" "$TREE/src/libluajit.a" \
  -lm -ldl -pthread > "$OUT/build.log" 2>&1 || { cat "$OUT/build.log" >&2; die "build failed"; }
grep '\[-Wtsan\]' "$OUT/build.log" | sed 's/^/   expected -Wtsan (F64): /' || true
# Not grep -q: under pipefail, its early exit can end the first grep with SIGPIPE and turn a match into a miss.
if grep -v '\[-Wtsan\]' "$OUT/build.log" | grep 'warning:\|error:' >/dev/null; then
  cat "$OUT/build.log" >&2
  die "compiler warnings other than -Wtsan (above)"
fi

echo "== running (timeout $TIMEOUT s; log: $OUT/run.log)"
set +e
( cd "$OUT" && TSAN_OPTIONS="halt_on_error=0 exitcode=0" timeout "$TIMEOUT" ./tsan_interrupt > run.log 2>&1 )
rc=$?
set -e
grep -a '^rule\|^tsan_interrupt:\|^ThreadSanitizer:' "$OUT/run.log" | sed 's/^/   /' || true
reports=$(grep -ac '^WARNING: ThreadSanitizer:' "$OUT/run.log" || true)
read -r races mraces < <(awk '/^WARNING: ThreadSanitizer: data race/ { r = 1; t = 0 } r && /machine\.c:[0-9]/ { t = 1 }
  /^SUMMARY: ThreadSanitizer:/ { if (r) { n++; mc += t } r = 0 } END { print n + 0, mc + 0 }' "$OUT/run.log")
echo "TSan reports: $reports; data races: $races, naming machine.c: $mraces"
grep -a '^WARNING: ThreadSanitizer:' "$OUT/run.log" | sed 's/ (pid=[0-9]*)//' | sort | uniq -c | sed 's/^/   /' || true
[ "$reports" = 0 ] || grep -a -m1 -A30 '^WARNING: ThreadSanitizer:' "$OUT/run.log" | cut -c1-160 | sed 's/^/   /'
if [ "$rc" = 124 ]; then
  echo "ubuntu-tsan: FAILED: no result within $TIMEOUT s"
  exit 1
elif [ "$rc" != 0 ] || [ "$reports" != 0 ]; then
  echo "ubuntu-tsan: FAILED (exit $rc, $reports TSan reports, $mraces data races naming machine.c)"
  exit 1
fi
echo "ubuntu-tsan: OK (both rules hold, no TSan report)"
