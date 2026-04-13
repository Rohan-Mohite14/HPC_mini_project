#!/bin/bash
# tests/run_tests.sh — Master test runner
# Run from project root: bash tests/run_tests.sh

set -e
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/cpp/build"
TEST_BUILD_DIR="$SCRIPT_DIR/build"
JOBS="$(sysctl -n hw.logicalcpu 2>/dev/null || getconf _NPROCESSORS_ONLN)"
PASS=0
FAIL=0
ERRORS=()

green()  { echo -e "\033[32m$1\033[0m"; }
red()    { echo -e "\033[31m$1\033[0m"; }
yellow() { echo -e "\033[33m$1\033[0m"; }

run_test() {
    local name="$1"
    local cmd="$2"
    echo -n "  Running: $name ... "
    if eval "$cmd" > /tmp/test_out.txt 2>&1; then
        green "PASS"
        PASS=$((PASS + 1))
    else
        red "FAIL"
        FAIL=$((FAIL + 1))
        ERRORS+=("$name")
        cat /tmp/test_out.txt | head -20
    fi
}

echo ""
yellow "=== Building C++ solver (Release) ==="
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
cmake "$PROJECT_DIR/cpp" -DCMAKE_BUILD_TYPE=Release -Wno-dev -DCMAKE_EXPORT_COMPILE_COMMANDS=ON > /dev/null
make -j"$JOBS" > /dev/null
SOLVER="$BUILD_DIR/maze_solver"

echo ""
yellow "=== Building C++ tests ==="
mkdir -p "$TEST_BUILD_DIR"
cd "$TEST_BUILD_DIR"
cmake "$SCRIPT_DIR" -DCMAKE_BUILD_TYPE=Release \
    -DSOLVER_SRC="$PROJECT_DIR/cpp" \
    -Wno-dev > /dev/null
make -j"$JOBS" > /dev/null

echo ""
yellow "=== C++ Unit Tests ==="
run_test "Maze Generation"       "$TEST_BUILD_DIR/test_maze_generation"
run_test "BFS Correctness"       "$TEST_BUILD_DIR/test_bfs_correctness"
run_test "Event Protocol"        "$TEST_BUILD_DIR/test_event_protocol $SOLVER"
run_test "Performance Benchmark" "$TEST_BUILD_DIR/test_performance $SOLVER"

echo ""
yellow "=== Python Tests ==="
run_test "Visualizer Parser"     "python3 $SCRIPT_DIR/test_visualizer.py $SOLVER"

echo ""
echo "────────────────────────────────────"
if [ $FAIL -eq 0 ]; then
    green "All $PASS tests passed ✓"
else
    red "$FAIL test(s) FAILED, $PASS passed"
    echo ""
    red "Failed tests:"
    for e in "${ERRORS[@]}"; do
        red "  ✗ $e"
    done
    exit 1
fi
