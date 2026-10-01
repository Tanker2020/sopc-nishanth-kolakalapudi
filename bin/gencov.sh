#!/bin/sh
set -eu

# Set ROOT_DIR to GITHUB_WORKSPACE or the top-level Git directory if GITHUB_WORKSPACE is not set
ROOT_DIR=${GITHUB_WORKSPACE:-$(git rev-parse --show-toplevel)}
COV_OUTPUT="${ROOT_DIR}/coverage.info"
HTML_OUTPUT="${ROOT_DIR}/coverage.out"

# Flags to suppress clang/lcov version mismatch warnings on macOS.
LCOV_IGNORE="--ignore-errors inconsistent,unsupported,format,empty,unused"

# Read clang-instrumented coverage data with clang's own gcov reader
# (llvm-cov gcov). Using the system gcov produces "cannot merge previous GCDA
# file: corrupt" and yields no usable data.
# lcov invokes the gcov tool through a shell and cannot handle a tool path
# containing spaces (such as this repository's parent directory). Give it a
# temporary, space-free symlink instead.
GCOV_DIR=$(mktemp -d /tmp/sopc-gcov.XXXXXX)
GCOV_TOOL="${GCOV_DIR}/llvm-gcov.sh"
ln -s "${ROOT_DIR}/bin/llvm-gcov.sh" "${GCOV_TOOL}"
trap 'rm -f "${GCOV_TOOL}"; rmdir "${GCOV_DIR}"' 0

# Capture coverage data
# shellcheck disable=SC2086
lcov --capture --directory "${ROOT_DIR}" --no-external --output-file "${COV_OUTPUT}" --gcov-tool "${GCOV_TOOL}" ${LCOV_IGNORE}

# Remove unwanted coverage data
# shellcheck disable=SC2086
lcov --remove "${COV_OUTPUT}" "${ROOT_DIR}/build/*" -o "${COV_OUTPUT}" ${LCOV_IGNORE}
# shellcheck disable=SC2086
lcov --remove "${COV_OUTPUT}" "${ROOT_DIR}/externals/*" -o "${COV_OUTPUT}" ${LCOV_IGNORE}
# shellcheck disable=SC2086
lcov --remove "${COV_OUTPUT}" '*.h' -o "${COV_OUTPUT}" ${LCOV_IGNORE}
# shellcheck disable=SC2086
lcov --remove "${COV_OUTPUT}" '*.hpp' -o "${COV_OUTPUT}" ${LCOV_IGNORE}

# Generate HTML report. genhtml (lcov 2.x) additionally flags an "UNK" line
# category on some clang-instrumented files; ignore it so the report completes.
# shellcheck disable=SC2086
genhtml "${COV_OUTPUT}" --output-directory "${HTML_OUTPUT}" ${LCOV_IGNORE} --ignore-errors category

# Print messages to the user
echo "Coverage report has been generated as ${COV_OUTPUT}"
echo "An HTML view of this report is available in ${HTML_OUTPUT}"
