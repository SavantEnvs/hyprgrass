#!/usr/bin/env bash
#
# mayhem/test.sh — RUNS upstream's doctest suite for the gesture recognizer (src/gestures/test), built by
# build.sh with the project's normal flags. It asserts which gestures complete, drag, cancel or stay quiet,
# and the progress values for fixed touch streams, so a no-op program fails it.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

RUNNER="$SRC/mayhem/build/test-gestures"
[ -x "$RUNNER" ] || { echo "missing $RUNNER: mayhem/build.sh did not build it" >&2; exit 1; }

out="$("$RUNNER" 2>&1)"
echo "$out" | tail -n 5
line="$(echo "$out" | grep -E '^\[doctest\] test cases:' | tail -n 1)"
# [doctest] test cases: 36 | 36 passed | 0 failed | 0 skipped
if [ -z "$line" ]; then
  echo "no doctest summary: the suite did not run" >&2
  emit_ctrf doctest 0 1 0
  exit $?
fi
passed="$(echo "$line" | grep -oE '[0-9]+ passed' | grep -oE '[0-9]+')"
failed="$(echo "$line" | grep -oE '[0-9]+ failed' | grep -oE '[0-9]+')"
skipped="$(echo "$line" | grep -oE '[0-9]+ skipped' | grep -oE '[0-9]+')"
emit_ctrf doctest "${passed:-0}" "${failed:-0}" "${skipped:-0}"
