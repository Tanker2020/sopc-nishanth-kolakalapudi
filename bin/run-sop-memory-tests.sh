#!/bin/bash
# run-sop-memory-tests.sh -- Deliverable 4 memory tests.
#
# Builds every program in test/system/memtests/ with AddressSanitizer and
# runs it with leak detection on. One program per row of the memory-safety
# matrix in REQUIREMENTS4.md. A test passes when the program exits 0 and
# the sanitizer prints no report (no leak, no double free, no use after
# free). The script exits 1 if any test fails.
#
#   bin/run-sop-memory-tests.sh           run the tests
#   TOPC_FLAGS=--no-sop-opt bin/run-sop-memory-tests.sh
#        the same, in another build (Deliverable 5: bin/run-d5-modes.sh)
#   bin/run-sop-memory-tests.sh --prove   show the tests can fail: compile
#        with the releases turned off (TOPC_UNSAFE_DISABLE) and expect
#        every test that releases a sequence to report a leak.
set -u

ROOT_DIR=${TOPDIR:-$(git rev-parse --show-toplevel)}
MEMTESTS="${ROOT_DIR}/test/system/memtests"
if [ -z "${TOPCLANG:-}" ]; then
  echo "error: TOPCLANG env var must be set"
  exit 1
fi

PROVE=0
if [ "${1:-}" = "--prove" ]; then
  PROVE=1
  # Turn off every place generated code releases a sequence.
  export TOPC_UNSAFE_DISABLE="destroy-at-exit,free-unnamed-sequence"
fi

WORK=$(mktemp -d)
trap 'rm -rf "${WORK}"' EXIT

pass=0
fail=0
for src in "${MEMTESTS}"/*.top; do
  name=$(basename "${src}" .top)
  cp "${src}" "${WORK}/${name}.top"
  if ! (cd "${WORK}" && TOPDIR="${ROOT_DIR}" "${ROOT_DIR}/bin/build.sh" --san ${TOPC_FLAGS:-} "${name}.top" >"${name}.build" 2>&1); then
    echo "FAIL ${name}: does not compile"
    sed 's/^/    /' "${WORK}/${name}.build" | head -5
    fail=$((fail + 1))
    continue
  fi
  (cd "${WORK}" && ASAN_OPTIONS=detect_leaks=1 "./${name}" >"${name}.out" 2>"${name}.err")
  status=$?
  if grep -q "Sanitizer" "${WORK}/${name}.err"; then report=1; else report=0; fi

  if [ ${PROVE} -eq 1 ]; then
    # With releases disabled a leak report is the expected outcome.
    if [ ${report} -eq 1 ]; then
      echo "ok   ${name}: leak detected with releases disabled"
      pass=$((pass + 1))
    else
      echo "--   ${name}: no report with releases disabled (releases nothing it owns)"
    fi
    continue
  fi

  if [ ${status} -eq 0 ] && [ ${report} -eq 0 ]; then
    echo "PASS ${name}"
    pass=$((pass + 1))
  else
    echo "FAIL ${name}: exit ${status}"
    grep -m3 "ERROR\|SUMMARY" "${WORK}/${name}.err" | sed 's/^/    /'
    fail=$((fail + 1))
  fi
done

echo
if [ ${PROVE} -eq 1 ]; then
  echo "${pass} test(s) detected the missing releases"
  exit 0
fi
echo "${pass} passed, ${fail} failed"
[ ${fail} -eq 0 ]
