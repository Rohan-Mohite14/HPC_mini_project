// tests/test_bfs_correctness.cpp
// Verifies sequential and parallel BFS produce correct, identical shortest paths.

#include "maze.hpp"
#include "bfs_sequential.hpp"
#include "bfs_parallel.hpp"
#include <cassert>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <fstream>
#include <iterator>

// We need BFS solvers to return their paths for testing.
// This test assumes bfs_sequential and bfs_parallel have a testable API:
//   solve_for_test(maze) -> vector<pair<int,int>>  (path start→end)
// If your implementation only writes to stdout, wrap it:
//   capture stdout during solve, parse SEQ PATH / PAR PATH lines.
// Architecture.md says stdout-only is fine for main — tests may use capture.

#include <cstdlib>
#include <unistd.h>

#define PASS(msg) (printf("  [PASS] %s\n", msg))
#define FAIL(msg) (printf("  [FAIL] %s\n", msg), failures++)

int failures = 0;

// Capture stdout from a callable into a string
template<typename Fn>
std::string capture_stdout(Fn fn) {
    char path[] = "/tmp/maze_captureXXXXXX";
    int fd = mkstemp(path);
    int saved = dup(STDOUT_FILENO);
    dup2(fd, STDOUT_FILENO);
    close(fd);
    fn();
    fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::ifstream in(path);
    std::string out((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    unlink(path);
    return out;
}

std::vector<std::pair<int,int>> parse_path(const std::string& output, const std::string& prefix) {
    std::vector<std::pair<int,int>> path;
    std::istringstream ss(output);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.rfind(prefix + " PATH ", 0) == 0) {
            int x, y;
            sscanf(line.c_str() + prefix.size() + 6, "%d %d", &x, &y);
            path.push_back({x, y});
        }
    }
    return path;
}

std::vector<std::pair<int,int>> parse_visits(const std::string& output, const std::string& prefix) {
    std::vector<std::pair<int,int>> visits;
    std::istringstream ss(output);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.rfind(prefix + " VISIT ", 0) == 0) {
            int x, y, ts;
            sscanf(line.c_str() + prefix.size() + 7, "%d %d %d", &x, &y, &ts);
            visits.push_back({x, y});
        }
    }
    return visits;
}

// ── Test 1: Sequential path is non-empty ─────────────────────────────────────
void test_seq_path_nonempty() {
    Maze m(42);
    BFSSequential seq;
    std::string out = capture_stdout([&]{ seq.solve(m); });
    auto path = parse_path(out, "SEQ");
    (!path.empty()) ? PASS("Sequential BFS produces a non-empty path")
                    : FAIL("Sequential BFS produced NO path — maze may be unsolvable or bug");
}

// ── Test 2: Path starts at START and ends at END ──────────────────────────────
void test_seq_path_endpoints() {
    Maze m(42);
    BFSSequential seq;
    std::string out = capture_stdout([&]{ seq.solve(m); });
    auto path = parse_path(out, "SEQ");
    if (path.empty()) { FAIL("Cannot test endpoints — path is empty"); return; }

    auto [sx, sy] = Maze::START;
    auto [ex, ey] = Maze::END;
    (path.front() == std::make_pair(sx,sy))
        ? PASS("Sequential path starts at START (1,1)")
        : FAIL("Sequential path does NOT start at START");
    (path.back() == std::make_pair(ex,ey))
        ? PASS("Sequential path ends at END (99,99)")
        : FAIL("Sequential path does NOT end at END");
}

// ── Test 3: Path is contiguous (each step is a valid neighbor) ────────────────
void test_seq_path_contiguous() {
    Maze m(42);
    BFSSequential seq;
    std::string out = capture_stdout([&]{ seq.solve(m); });
    auto path = parse_path(out, "SEQ");
    if (path.size() < 2) { FAIL("Path too short to check contiguity"); return; }

    bool ok = true;
    for (size_t i = 1; i < path.size() && ok; i++) {
        int dx = abs(path[i].first  - path[i-1].first);
        int dy = abs(path[i].second - path[i-1].second);
        if (!((dx==1 && dy==0) || (dx==0 && dy==1))) ok = false;
        if (m.is_wall(path[i].first, path[i].second)) ok = false;
    }
    ok ? PASS("Sequential path is contiguous (each step is adjacent non-wall)")
       : FAIL("Sequential path has a gap or walks through a wall");
}

// ── Test 4: Parallel path is non-empty ───────────────────────────────────────
void test_par_path_nonempty() {
    Maze m(42);
    BFSParallel par;
    std::string out = capture_stdout([&]{ par.solve(m); });
    auto path = parse_path(out, "PAR");
    (!path.empty()) ? PASS("Parallel BFS produces a non-empty path")
                    : FAIL("Parallel BFS produced NO path");
}

// ── Test 5: Both solvers find the SAME path length (BFS shortest path) ────────
void test_same_path_length() {
    Maze m(42);
    BFSSequential seq;
    BFSParallel   par;
    std::string seq_out = capture_stdout([&]{ seq.solve(m); });
    std::string par_out = capture_stdout([&]{ par.solve(m); });
    auto seq_path = parse_path(seq_out, "SEQ");
    auto par_path = parse_path(par_out, "PAR");

    if (seq_path.size() == par_path.size()) {
        char msg[128];
        snprintf(msg, sizeof(msg),
            "Both solvers find same path length (%zu steps)", seq_path.size());
        PASS(msg);
    } else {
        char msg[128];
        snprintf(msg, sizeof(msg),
            "Path length mismatch — SEQ=%zu PAR=%zu (parallel BFS is WRONG)",
            seq_path.size(), par_path.size());
        FAIL(msg);
    }
}

// ── Test 6: Both paths are identical cell-by-cell ────────────────────────────
void test_same_path_cells() {
    Maze m(42);
    BFSSequential seq;
    BFSParallel   par;
    std::string seq_out = capture_stdout([&]{ seq.solve(m); });
    std::string par_out = capture_stdout([&]{ par.solve(m); });
    auto seq_path = parse_path(seq_out, "SEQ");
    auto par_path = parse_path(par_out, "PAR");

    // BFS shortest path may not be unique — compare as sets of cells
    std::set<std::pair<int,int>> seq_set(seq_path.begin(), seq_path.end());
    std::set<std::pair<int,int>> par_set(par_path.begin(), par_path.end());
    (seq_set == par_set)
        ? PASS("Sequential and parallel paths cover identical cells")
        : FAIL("Sequential and parallel paths differ in cells — parallel BFS correctness bug");
}

// ── Test 7: No cell visited twice by sequential ───────────────────────────────
void test_no_duplicate_visits_seq() {
    Maze m(42);
    BFSSequential seq;
    std::string out = capture_stdout([&]{ seq.solve(m); });
    auto visits = parse_visits(out, "SEQ");
    std::set<std::pair<int,int>> seen;
    bool ok = true;
    for (auto& v : visits) {
        if (seen.count(v)) { ok = false; break; }
        seen.insert(v);
    }
    ok ? PASS("Sequential BFS visits each cell at most once")
       : FAIL("Sequential BFS visits a cell more than once — BFS visited[] bug");
}

// ── Test 8: No cell visited twice by parallel ─────────────────────────────────
void test_no_duplicate_visits_par() {
    Maze m(42);
    BFSParallel par;
    std::string out = capture_stdout([&]{ par.solve(m); });
    auto visits = parse_visits(out, "PAR");
    std::set<std::pair<int,int>> seen;
    bool ok = true;
    for (auto& v : visits) {
        if (seen.count(v)) { ok = false; break; }
        seen.insert(v);
    }
    ok ? PASS("Parallel BFS visits each cell at most once (no race condition)")
       : FAIL("Parallel BFS visits a cell more than once — RACE CONDITION in OpenMP lock");
}

// ── Test 9: Parallel result consistent across 5 runs (non-determinism check) ──
void test_par_consistent_runs() {
    std::vector<size_t> lengths;
    for (int i = 0; i < 5; i++) {
        Maze m(42);
        BFSParallel par;
        std::string out = capture_stdout([&]{ par.solve(m); });
        lengths.push_back(parse_path(out, "PAR").size());
    }
    bool ok = true;
    for (auto l : lengths) if (l != lengths[0]) { ok = false; break; }
    ok ? PASS("Parallel BFS gives consistent path length across 5 runs")
       : FAIL("Parallel BFS gives different path lengths on repeated runs — non-determinism/race");
}

int main() {
    printf("\n=== test_bfs_correctness ===\n");
    test_seq_path_nonempty();
    test_seq_path_endpoints();
    test_seq_path_contiguous();
    test_par_path_nonempty();
    test_same_path_length();
    test_same_path_cells();
    test_no_duplicate_visits_seq();
    test_no_duplicate_visits_par();
    test_par_consistent_runs();
    printf("\n%s\n", failures == 0 ? "All correctness tests passed." : "SOME CORRECTNESS TESTS FAILED.");
    return failures > 0 ? 1 : 0;
}
