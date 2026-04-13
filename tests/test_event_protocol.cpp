// tests/test_event_protocol.cpp
// Verifies the stdout event protocol contract between C++ and Python.
// Takes maze_solver binary path as argv[1].

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sstream>
#include <array>
#include <stdexcept>

#define PASS(msg) (printf("  [PASS] %s\n", msg))
#define FAIL(msg) (printf("  [FAIL] %s\n", msg), failures++)

int failures = 0;

std::string run_solver(const std::string& binary, int seed = 42) {
    std::string cmd = binary + " " + std::to_string(seed) + " 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) throw std::runtime_error("Failed to launch solver");
    std::string result;
    char buf[4096];
    while (fgets(buf, sizeof(buf), pipe)) result += buf;
    pclose(pipe);
    return result;
}

std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> lines;
    std::istringstream ss(s);
    std::string line;
    while (std::getline(ss, line)) if (!line.empty()) lines.push_back(line);
    return lines;
}

// ── Test 1: Output is non-empty ───────────────────────────────────────────────
void test_nonempty(const std::string& out) {
    (!out.empty()) ? PASS("Solver produces output") : FAIL("Solver produced no output");
}

// ── Test 2: First line is MAZE 101 101 ────────────────────────────────────────
void test_maze_header(const std::vector<std::string>& lines) {
    (lines[0] == "MAZE 101 101")
        ? PASS("First line is 'MAZE 101 101'")
        : FAIL(("First line wrong: '" + lines[0] + "' (expected 'MAZE 101 101')").c_str());
}

// ── Test 3: 101 WALL lines follow ─────────────────────────────────────────────
void test_wall_lines(const std::vector<std::string>& lines) {
    int count = 0;
    bool ok = true;
    for (int i = 1; i <= 101 && i < (int)lines.size(); i++) {
        if (lines[i].rfind("WALL ", 0) != 0) { ok = false; break; }
        // Format: WALL <row> <101-char string>
        int row;
        char rowstr[200];
        if (sscanf(lines[i].c_str(), "WALL %d %199s", &row, rowstr) != 2) { ok = false; break; }
        if ((int)strlen(rowstr) != 101) { ok = false; break; }
        // Only 0 and 1 allowed
        for (int c = 0; c < 101; c++) {
            if (rowstr[c] != '0' && rowstr[c] != '1') { ok = false; break; }
        }
        count++;
    }
    (count == 101 && ok)
        ? PASS("101 valid WALL lines with 101-char '01' strings")
        : FAIL("WALL lines missing, malformed, or wrong length");
}

// ── Test 4: START seq appears ─────────────────────────────────────────────────
void test_start_seq(const std::vector<std::string>& lines) {
    bool found = false;
    for (auto& l : lines) if (l == "START seq") { found = true; break; }
    found ? PASS("'START seq' line present") : FAIL("'START seq' line missing");
}

// ── Test 5: START par appears after SEQ DONE ──────────────────────────────────
void test_start_par_order(const std::vector<std::string>& lines) {
    int seq_done = -1, start_par = -1;
    for (int i = 0; i < (int)lines.size(); i++) {
        if (lines[i].rfind("SEQ DONE ", 0) == 0) seq_done = i;
        if (lines[i] == "START par") start_par = i;
    }
    (seq_done >= 0 && start_par > seq_done)
        ? PASS("'START par' appears after 'SEQ DONE' (correct section order)")
        : FAIL("Sections out of order: PAR must come after SEQ DONE");
}

// ── Test 6: SEQ VISIT lines have correct format ───────────────────────────────
void test_seq_visit_format(const std::vector<std::string>& lines) {
    int count = 0;
    bool ok = true;
    for (auto& l : lines) {
        if (l.rfind("SEQ VISIT ", 0) != 0) continue;
        int x, y, ts;
        if (sscanf(l.c_str(), "SEQ VISIT %d %d %d", &x, &y, &ts) != 3) { ok = false; break; }
        if (x < 0 || x >= 101 || y < 0 || y >= 101) { ok = false; break; }
        if (ts < 0) { ok = false; break; }
        count++;
    }
    (count > 0 && ok)
        ? PASS(("SEQ VISIT format valid (" + std::to_string(count) + " events)").c_str())
        : FAIL("SEQ VISIT lines missing or malformed (expected: 'SEQ VISIT x y ts_ms')");
}

// ── Test 7: PAR VISIT lines have correct format ───────────────────────────────
void test_par_visit_format(const std::vector<std::string>& lines) {
    int count = 0;
    bool ok = true;
    for (auto& l : lines) {
        if (l.rfind("PAR VISIT ", 0) != 0) continue;
        int x, y, ts;
        if (sscanf(l.c_str(), "PAR VISIT %d %d %d", &x, &y, &ts) != 3) { ok = false; break; }
        if (x < 0 || x >= 101 || y < 0 || y >= 101) { ok = false; break; }
        if (ts < 0) { ok = false; break; }
        count++;
    }
    (count > 0 && ok)
        ? PASS(("PAR VISIT format valid (" + std::to_string(count) + " events)").c_str())
        : FAIL("PAR VISIT lines missing or malformed");
}

// ── Test 8: SEQ DONE and PAR DONE present with valid ms values ────────────────
void test_done_lines(const std::vector<std::string>& lines) {
    int seq_ms = -1, par_ms = -1;
    for (auto& l : lines) {
        if (l.rfind("SEQ DONE ", 0) == 0) sscanf(l.c_str(), "SEQ DONE %d", &seq_ms);
        if (l.rfind("PAR DONE ", 0) == 0) sscanf(l.c_str(), "PAR DONE %d", &par_ms);
    }
    (seq_ms >= 0) ? PASS(("SEQ DONE present, elapsed=" + std::to_string(seq_ms) + "ms").c_str())
                  : FAIL("SEQ DONE line missing or malformed");
    (par_ms >= 0) ? PASS(("PAR DONE present, elapsed=" + std::to_string(par_ms) + "ms").c_str())
                  : FAIL("PAR DONE line missing or malformed");
}

// ── Test 9: SEQ PATH and PAR PATH present ────────────────────────────────────
void test_path_lines(const std::vector<std::string>& lines) {
    int seq_paths = 0, par_paths = 0;
    for (auto& l : lines) {
        if (l.rfind("SEQ PATH ", 0) == 0) seq_paths++;
        if (l.rfind("PAR PATH ", 0) == 0) par_paths++;
    }
    (seq_paths > 0) ? PASS(("SEQ PATH lines present (" + std::to_string(seq_paths) + ")").c_str())
                    : FAIL("No SEQ PATH lines found");
    (par_paths > 0) ? PASS(("PAR PATH lines present (" + std::to_string(par_paths) + ")").c_str())
                    : FAIL("No PAR PATH lines found");
}

// ── Test 10: Timestamps are monotonically non-decreasing ─────────────────────
void test_timestamps_monotonic(const std::vector<std::string>& lines) {
    int last_seq = -1, last_par = -1;
    bool seq_ok = true, par_ok = true;
    for (auto& l : lines) {
        if (l.rfind("SEQ VISIT ", 0) == 0) {
            int x, y, ts; sscanf(l.c_str(), "SEQ VISIT %d %d %d", &x, &y, &ts);
            if (ts < last_seq) seq_ok = false;
            last_seq = ts;
        }
        if (l.rfind("PAR VISIT ", 0) == 0) {
            int x, y, ts; sscanf(l.c_str(), "PAR VISIT %d %d %d", &x, &y, &ts);
            if (ts < last_par) par_ok = false;
            last_par = ts;
        }
    }
    seq_ok ? PASS("SEQ timestamps are monotonically non-decreasing")
           : FAIL("SEQ timestamps go backwards — clock bug");
    par_ok ? PASS("PAR timestamps are mostly non-decreasing (parallel ordering ok)")
           : FAIL("PAR timestamps have severe ordering issues");
}

// ── Test 11: No SEQ/PAR interleaving (SEQ block complete before PAR starts) ───
void test_no_interleaving(const std::vector<std::string>& lines) {
    bool in_seq = false, seq_done = false;
    bool ok = true;
    for (auto& l : lines) {
        if (l == "START seq") { in_seq = true; continue; }
        if (l.rfind("SEQ DONE", 0) == 0) { in_seq = false; seq_done = true; continue; }
        if (l == "START par") continue;
        // PAR lines before SEQ DONE = interleaving
        if (!seq_done && l.rfind("PAR ", 0) == 0) { ok = false; break; }
        // SEQ lines after SEQ DONE = interleaving
        if (seq_done && l.rfind("SEQ ", 0) == 0) { ok = false; break; }
    }
    ok ? PASS("No SEQ/PAR line interleaving (clean section separation)")
       : FAIL("SEQ and PAR lines are interleaved — stdout flushing bug");
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <path_to_maze_solver_binary>\n", argv[0]);
        return 1;
    }

    printf("\n=== test_event_protocol ===\n");
    std::string out;
    try {
        out = run_solver(argv[1], 42);
    } catch (std::exception& e) {
        printf("  [FAIL] Could not run solver: %s\n", e.what());
        return 1;
    }

    auto lines = split_lines(out);
    if (lines.empty()) { printf("  [FAIL] No output from solver\n"); return 1; }

    test_nonempty(out);
    test_maze_header(lines);
    test_wall_lines(lines);
    test_start_seq(lines);
    test_start_par_order(lines);
    test_seq_visit_format(lines);
    test_par_visit_format(lines);
    test_done_lines(lines);
    test_path_lines(lines);
    test_timestamps_monotonic(lines);
    test_no_interleaving(lines);

    printf("\n%s\n", failures == 0 ? "All protocol tests passed." : "SOME PROTOCOL TESTS FAILED.");
    return failures > 0 ? 1 : 0;
}
