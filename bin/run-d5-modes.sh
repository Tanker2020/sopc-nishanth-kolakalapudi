#!/bin/bash
# run-d5-modes.sh -- Deliverable 5 regression check (REQUIREMENTS5 D5-R2,
# D5-R3). Runs the whole system suite and the Deliverable 4 memory tests in
# each of the three builds:
#
#   none  topc -do           no optimization, no SOP transformations
#   std   topc --no-sop-opt  LLVM's standard O2 pipeline only
#   sop   topc               O2 with T1 and T2 (the default)
#
# Every test must pass in every build. Exits 1 if any run fails.
set -u

ROOT_DIR=${TOPDIR:-$(git rev-parse --show-toplevel)}
if [ -z "${TOPCLANG:-}" ]; then
  echo "error: TOPCLANG env var must be set"
  exit 1
fi

status=0
for mode in none std sop; do
  case "${mode}" in
    none) flags="-do" ;;
    std)  flags="--no-sop-opt" ;;
    sop)  flags="" ;;
  esac

  echo "== ${mode}: system tests"
  python3 "${ROOT_DIR}/test/system/run.py" -j "${JOBS:-8}" --mode "${mode}" \
    2>&1 | grep -v '^profiling' | tail -3
  [ "${PIPESTATUS[0]}" -eq 0 ] || status=1

  echo "== ${mode}: memory tests"
  TOPC_FLAGS="${flags}" "${ROOT_DIR}/bin/run-sop-memory-tests.sh" 2>&1 | tail -1
  [ "${PIPESTATUS[0]}" -eq 0 ] || status=1
done

exit ${status}
