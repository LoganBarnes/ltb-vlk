#!/usr/bin/env bash
# Runs the tests in a build directory. If any fail, each failure is also reported as an
# annotation on the run, so it can be read from the run's summary without opening the log.
#
# Usage: run-tests.sh <build directory> [extra ctest arguments]
set -uo pipefail

build_dir="$1"
shift

if ctest --test-dir "$build_dir" --output-on-failure "$@"; then
  exit 0
fi

while read -r test; do
  name="${test#*:}"
  name="${name%$'\r'}" # CTest writes the log with CRLF line endings on Windows.
  output="$(ctest --test-dir "$build_dir" -R "^${name}\$" --output-on-failure 2>&1 \
    | grep -v -E 'debug\]|^ *$' | tail -n 25)"
  output="${output//'%'/'%25'}"
  output="${output//$'\n'/'%0A'}"
  echo "::error title=${name} (${build_dir})::${output}"
done < "$build_dir/Testing/Temporary/LastTestsFailed.log"

exit 1
