#!/usr/bin/env bash
# mayhem/test.sh — runs VPhysics-Jolt's functional self-test (built by mayhem/build.sh with normal
# flags): loads a known .phy, parses its KeyValues and a surfaceproperties script, and asserts the
# computed AABB/volume, parsed solid fields and material values. Upstream ships no test suite.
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

BIN="$SRC/mayhem/build/bin/vjolt_selftest"
[ -x "$BIN" ] || { echo "missing $BIN — run mayhem/build.sh" >&2; emit_ctrf vjolt-selftest 0 1; exit 1; }
EXPECTED=(vcollide_load vcollide_aabb vcollide_volume keyparser_solid surfaceprops_values)
out="$("$BIN" "$SRC/mayhem/fuzz_vcollide/testsuite/tetra.phy" 2>&1)"; rc=$?
echo "$out" | grep -E '^(PASS|FAIL|SELFTEST) '
passed=0; failed=0
for t in "${EXPECTED[@]}"; do
  if echo "$out" | grep -qE "^PASS $t( |\$)"; then passed=$((passed+1)); else failed=$((failed+1)); echo "not passed: $t"; fi
done
# The binary's own verdict must agree (it exits non-zero when any check failed).
if [ "$rc" -ne 0 ] && [ "$failed" -eq 0 ]; then failed=1; echo "selftest exited $rc"; fi
emit_ctrf vjolt-selftest "$passed" "$failed"
