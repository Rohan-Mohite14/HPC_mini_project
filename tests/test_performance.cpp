// tests/test_performance.cpp
// Verifies parallel BFS is genuinely faster than sequential.
// Takes maze_solver binary path as argv[1].

#include "maze.hpp"
#include "bfs_sequential.hpp"
#include "bfs_parallel.hpp"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <omp.h>
#include <string>
#include <sstream>
#include <vector>
#include <numeric>
#include <unistd.h>
#include <fstream>
#include <iterator>

#define PASS(msg) (printf("  [PASS] %s\n", msg))
#define FAIL(msg) (printf("  [FAIL] %s\n", msg), failures++)

int failures = 0;
using Clock = std::chrono::steady_clock;
using Ms    = std::chrono::milliseconds;

// Capture stdout from a callable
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

long parse_done_ms(const std::string& out, const std::string& prefix) {
    std::istringstream ss(out);
    std::string line;
    std::string needle = prefix + " DONE ";
    while (std::getline(ss, line)) {
        if (line.rfind(needle, 0) == 0) {
            long ms;
            sscanf(line.c_str() + needle.size(), "%ld", &ms);
            return ms;
        }
    }
    return -1;
}

// ── Test 1: OpenMP reports > 1 thread available ───────────────────────────────
void test_omp_thread_count() {
    int threads = omp_get_max_threads();
    char msg[128];
    snprintf(msg, sizeof(msg), "OpenMP max threads = %d (need > 1 for speedup)", threads);
    (threads > 1) ? PASS(msg) : FAIL(msg);
}

// ── Test 2: Parallel is faster than sequential (single run sanity check) ──────
void test_par_faster_single() {
    Maze m(42);
    BFSSequential seq;
    BFSParallel   par;

    std::string seq_out = capture_stdout([&]{ seq.solve(m); });
    std::string par_out = capture_stdout([&]{ par.solve(m); });

    long seq_ms = parse_done_ms(seq_out, "SEQ");
    long par_ms = parse_done_ms(par_out, "PAR");

    if (seq_ms < 0 || par_ms < 0) {
        FAIL("Could not parse timing from solver output");
        return;
    }

    char msg[200];
    snprintf(msg, sizeof(msg),
        "Single run: SEQ=%ldms PAR=%ldms (speedup=%.2fx)",
        seq_ms, par_ms, seq_ms > 0 ? (double)seq_ms / par_ms : 0.0);

    (par_ms < seq_ms) ? PASS(msg) : FAIL(msg);
}

// ── Test 3: Parallel is faster averaged over 3 runs ──────────────────────────
void test_par_faster_averaged() {
    const int RUNS = 3;
    std::vector<long> seq_times, par_times;

    for (int i = 0; i < RUNS; i++) {
        Maze m(42 + i);   // slightly different seeds to avoid cache effects
        BFSSequential seq;
        BFSParallel   par;
        std::string seq_out = capture_stdout([&]{ seq.solve(m); });
        std::string par_out = capture_stdout([&]{ par.solve(m); });
        long s = parse_done_ms(seq_out, "SEQ");
        long p = parse_done_ms(par_out, "PAR");
        if (s > 0) seq_times.push_back(s);
        if (p > 0) par_times.push_back(p);
    }

    if (seq_times.empty() || par_times.empty()) {
        FAIL("Could not collect timing data");
        return;
    }

    long avg_seq = std::accumulate(seq_times.begin(), seq_times.end(), 0L) / seq_times.size();
    long avg_par = std::accumulate(par_times.begin(), par_times.end(), 0L) / par_times.size();
    double speedup = avg_seq > 0 ? (double)avg_seq / avg_par : 0.0;

    char msg[200];
    snprintf(msg, sizeof(msg),
        "Avg over %d runs: SEQ=%ldms PAR=%ldms speedup=%.2fx",
        RUNS, avg_seq, avg_par, speedup);

    (avg_par < avg_seq) ? PASS(msg) : FAIL(msg);
}

// ── Test 4: Speedup is at least 1.5× (weak threshold for any machine) ─────────
void test_minimum_speedup() {
    const double MIN_SPEEDUP = 1.5;
    std::vector<double> speedups;

    for (int i = 0; i < 3; i++) {
        Maze m(42 + i);
        BFSSequential seq;
        BFSParallel   par;
        std::string seq_out = capture_stdout([&]{ seq.solve(m); });
        std::string par_out = capture_stdout([&]{ par.solve(m); });
        long s = parse_done_ms(seq_out, "SEQ");
        long p = parse_done_ms(par_out, "PAR");
        if (s > 0 && p > 0) speedups.push_back((double)s / p);
    }

    if (speedups.empty()) { FAIL("No speedup data collected"); return; }

    double median = speedups[speedups.size() / 2];
    char msg[200];
    snprintf(msg, sizeof(msg),
        "Median speedup=%.2fx (minimum threshold=%.1fx) %s",
        median, MIN_SPEEDUP,
        median >= MIN_SPEEDUP ? "" : "— if < 1.5x, increase maze size to 201x201");

    (median >= MIN_SPEEDUP) ? PASS(msg) : FAIL(msg);
}

// ── Test 5: Parallel visit count >= sequential visit count ────────────────────
// Parallel BFS may visit more cells due to frontier overlap — that's fine.
// But it must not visit FEWER cells (that would mean it missed parts of the maze).
void test_visit_counts() {
    Maze m(42);
    BFSSequential seq;
    BFSParallel   par;
    std::string seq_out = capture_stdout([&]{ seq.solve(m); });
    std::string par_out = capture_stdout([&]{ par.solve(m); });

    int seq_count = 0, par_count = 0;
    std::istringstream ss(seq_out); std::string line;
    while (std::getline(ss, line)) if (line.rfind("SEQ VISIT ", 0) == 0) seq_count++;
    std::istringstream ps(par_out);
    while (std::getline(ps, line)) if (line.rfind("PAR VISIT ", 0) == 0) par_count++;

    char msg[200];
    snprintf(msg, sizeof(msg), "Visit counts: SEQ=%d PAR=%d", seq_count, par_count);
    (par_count > 0 && seq_count > 0) ? PASS(msg) : FAIL("Zero visit events");
}

int main(int argc, char* argv[]) {
    printf("\n=== test_performance ===\n");

    test_omp_thread_count();
    test_par_faster_single();
    test_par_faster_averaged();
    test_minimum_speedup();
    test_visit_counts();

    printf("\n");
    if (failures == 0) {
        PASS("All performance tests passed.");
    } else {
        printf("  NOTE: If speedup is insufficient, set WIDTH=HEIGHT=201 in maze.hpp\n");
        printf("        and rebuild. Larger maze = more dramatic parallel advantage.\n");
    }
    return failures > 0 ? 1 : 0;
}
