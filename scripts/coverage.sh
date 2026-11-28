#!/usr/bin/env bash
# Runs the tests of a coverage build and reports how much of the library they covered.
#
#   cmake -S . -B build-coverage -DCMAKE_BUILD_TYPE=Debug \
#     -DLTB_VLK_COVERAGE=ON -DLTB_VLK_BUILD_TESTS=ON
#   cmake --build build-coverage
#   scripts/coverage.sh build-coverage
#
# Output, in <build directory>/coverage:
#   summary.txt    Totals per file (also printed).
#   html/          Every source file with its covered lines and branches. Open index.html.
#   coverage.lcov  The same data for tools such as Codecov.
#
# Every source file in the library is counted, including ones no test uses (0%).
#
# Needs llvm-profdata and llvm-cov from the same LLVM as the compiler. They are found with
# xcrun on macOS and on the PATH elsewhere. Set LLVM_PROFDATA and LLVM_COV to override.
set -euo pipefail

if [ "$#" -ne 1 ]; then
  echo "Usage: $0 <build directory>" >&2
  exit 2
fi

build_dir="$(cd "$1" && pwd)"
repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
out_dir="$build_dir/coverage"

find_tool() {
  if command -v xcrun > /dev/null 2>&1 && xcrun --find "$1" > /dev/null 2>&1; then
    xcrun --find "$1"
  else
    command -v "$1"
  fi
}
llvm_profdata="${LLVM_PROFDATA:-$(find_tool llvm-profdata)}"
llvm_cov="${LLVM_COV:-$(find_tool llvm-cov)}"

# The library's object files. They are given to llvm-cov as well as the test executables,
# so source files that no test links in are counted (at 0%) instead of left out.
objects_dir="$build_dir/CMakeFiles/LtbVlk.dir"
if [ ! -d "$objects_dir" ]; then
  echo "No library objects in $build_dir. Was it configured with -DLTB_VLK_COVERAGE=ON and built?" >&2
  exit 1
fi

mkdir -p "$out_dir/profiles"

# Each test executable writes one profile. A failing test still counts as coverage, but
# makes this script fail at the end.
tests_failed=0
for suite in unit gpu; do
  LLVM_PROFILE_FILE="$out_dir/profiles/$suite.profraw" \
    "$build_dir/tests/ltb_vlk_${suite}_tests" > "$out_dir/$suite-tests.log" 2>&1 || {
      tests_failed=1
      echo "The $suite tests failed. See $out_dir/$suite-tests.log" >&2
    }
done

"$llvm_profdata" merge -sparse "$out_dir"/profiles/*.profraw -o "$out_dir/tests.profdata"

# Only this project's own library code is reported.
cov_args=(
  "$build_dir/tests/ltb_vlk_unit_tests"
  -object "$build_dir/tests/ltb_vlk_gpu_tests"
)
while IFS= read -r object; do
  cov_args+=( -object "$object" )
done < <(find "$objects_dir" -name '*.o' | sort)
cov_args+=(
  -instr-profile="$out_dir/tests.profdata"
  -ignore-filename-regex='/src/ltb/apps/'
)
sources=( "$repo_dir/src/ltb" "$repo_dir/include/ltb" )

"$llvm_cov" report "${cov_args[@]}" --show-branch-summary "${sources[@]}" > "$out_dir/summary.txt"
"$llvm_cov" show "${cov_args[@]}" -format=html -show-branches=count \
  -output-dir="$out_dir/html" "${sources[@]}" > /dev/null
"$llvm_cov" export "${cov_args[@]}" -format=lcov "${sources[@]}" > "$out_dir/coverage.lcov"

cat "$out_dir/summary.txt"
echo
echo "HTML report: $out_dir/html/index.html"

exit "$tests_failed"
