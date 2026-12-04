#!/bin/bash
# run-d5-mutants.sh -- Deliverable 5 test adequacy (WRITEUP-D5 section 6).
#
# Each D5 legality condition can be switched off with TOPC_UNSAFE_DISABLE
# (src/error/RuleToggles.cpp). With one off, the optimizer is deliberately
# unsound: it removes checks or hoists handles it must not. For each such
# mutant this script builds every opttest in the default build, under the
# sanitizer, and reports which tests notice (wrong output, wrong exit status,
# a sanitizer report, or a valid program that no longer compiles). A mutant
# no test notices would be a gap.
set -u

ROOT_DIR=${TOPDIR:-$(git rev-parse --show-toplevel)}
OPT="${ROOT_DIR}/test/system/opttests"
TOPC="${ROOT_DIR}/build/src/topc"
RTLIB="${ROOT_DIR}/build/rtlib/top_rtlib.bc"
if [ -z "${TOPCLANG:-}" ]; then
  echo "error: TOPCLANG env var must be set"
  exit 1
fi
SYSROOT=()
[ "$(uname -s)" = "Darwin" ] && SYSROOT=(-isysroot "$(xcrun --show-sdk-path)")

WORK=$(mktemp -d)
trap 'rm -rf "${WORK}"' EXIT

MUTANTS="d5-lower-bound d5-step d5-index-binder d5-same-bound d5-nested-binder d5-whole-borrow d5-assign d5-declared"
gaps=0
for mutant in ${MUTANTS}; do
  caught=""
  for expected in "${OPT}"/*.expected; do
    stem=$(basename "${expected}" .expected)
    # The program is the longest prefix of the stem with a .top file (as in
    # test/system/run.py); the rest, after one '-', is the argument.
    read -r prog arg < <(python3 -I -c '
import sys, pathlib
stem, d = sys.argv[1], pathlib.Path(sys.argv[2])
for cut in range(len(stem), 0, -1):
    if (d / (stem[:cut] + ".top")).exists() and (cut == len(stem) or stem[cut] == "-"):
        print(stem[:cut], stem[cut + 1:]); break' "${stem}" "${OPT}")
    # Every opttest compiles in the default build (test/system/run.py), so a
    # mutant that makes one fail to compile has been noticed.
    if ! TOPC_UNSAFE_DISABLE="${mutant}" "${TOPC}" --san "${OPT}/${prog}.top" \
        -o "${WORK}/p.bc" 2>/dev/null; then
      caught="${caught} ${stem}(compile)"
      continue
    fi
    if ! "${TOPCLANG}" "${SYSROOT[@]}" -fsanitize=address "${WORK}/p.bc" \
        "${RTLIB}" -o "${WORK}/p" 2>"${WORK}/link"; then
      cat "${WORK}/link" >&2
      echo "error: link failed for ${stem} under ${mutant}" >&2
      exit 2
    fi
    # The inner shell reports a sanitizer abort ("Abort trap") on its own
    # stderr, which is discarded; the status goes through a file.
    (ASAN_OPTIONS=detect_leaks=1 "${WORK}/p" ${arg} >"${WORK}/out" \
       2>"${WORK}/err"; echo $? >"${WORK}/status") 2>/dev/null
    status=$(cat "${WORK}/status")
    want=0; grep -q '\[error\]' "${expected}" && want=255
    if ! cmp -s "${WORK}/out" "${expected}" || [ ${status} -ne ${want} ] ||
       grep -q Sanitizer "${WORK}/err"; then
      caught="${caught} ${stem}"
    fi
  done
  if [ -n "${caught}" ]; then
    echo "caught ${mutant}:${caught}"
  else
    echo "MISSED ${mutant}"
    gaps=$((gaps + 1))
  fi
done
exit $((gaps > 0))
