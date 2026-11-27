#!/usr/bin/env bash
# Збирає характеризаційні тести string_scan.hpp з вимірюванням покриття (g++/clang + gcov).
# Запуск з кореня репозиторію nlohmann/json:
#   bash characterization/run_coverage.sh
# Змінні середовища: CXX (компілятор, за замовчуванням g++), GCOV (gcov, наприклад gcov-14), BUILD_DIR.
# На macOS з Apple clang використайте GNU gcc з Homebrew: CXX=g++-14 GCOV=gcov-14 bash characterization/run_coverage.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD_DIR:-/tmp/string_scan_cov}"
CXX="${CXX:-g++}"
HEADER=include/nlohmann/detail/input/string_scan.hpp
RESULTS="$ROOT/characterization/results"
mkdir -p "$BUILD" "$RESULTS"
cd "$BUILD"
"$CXX" -std=c++17 -O0 -g --coverage \
  -I"$ROOT/include" -I"$ROOT/tests/thirdparty/doctest" \
  "$ROOT/characterization/test_string_scan.cpp" -o characterization_tests
rm -f ./*.gcda
./characterization_tests | tee "$RESULTS/test_run.txt"
python3 "$ROOT/characterization/gcov_summary.py" "$BUILD" "$HEADER" --uncovered --partial \
  --annotate "$RESULTS/string_scan.hpp.annotated.txt" \
  --html "$RESULTS/string_scan_coverage.html" \
  --source "$ROOT/$HEADER" | tee "$RESULTS/coverage_summary.txt"
echo "Результати: $RESULTS"
