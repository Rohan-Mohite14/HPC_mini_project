// tests/test_maze_generation.cpp
// Verifies maze structural properties after generation.

#include "maze.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <queue>

#define PASS(msg) (printf("  [PASS] %s\n", msg))
#define FAIL(msg) (printf("  [FAIL] %s\n", msg), failures++)

int failures = 0;

// ── Test 1: Dimensions ────────────────────────────────────────────────────────
void test_dimensions() {
    Maze m(42);
    if (Maze::WIDTH == 101 && Maze::HEIGHT == 101)
        PASS("Maze dimensions are 101x101");
    else
        FAIL("Maze dimensions wrong — expected 101x101");
}

// ── Test 2: Border is all walls ───────────────────────────────────────────────
void test_border_walls() {
    Maze m(42);
    bool ok = true;
    for (int x = 0; x < Maze::WIDTH; x++) {
        if (!m.is_wall(x, 0) || !m.is_wall(x, Maze::HEIGHT-1)) { ok = false; break; }
    }
    for (int y = 0; y < Maze::HEIGHT; y++) {
        if (!m.is_wall(0, y) || !m.is_wall(Maze::WIDTH-1, y)) { ok = false; break; }
    }
    ok ? PASS("Border is all walls") : FAIL("Border has non-wall cells");
}

// ── Test 3: Start and end are open ────────────────────────────────────────────
void test_start_end_open() {
    Maze m(42);
    auto [sx, sy] = Maze::START;
    auto [ex, ey] = Maze::END;
    (!m.is_wall(sx, sy)) ? PASS("Start cell (1,1) is open")
                         : FAIL("Start cell (1,1) is a wall — bad generation");
    (!m.is_wall(ex, ey)) ? PASS("End cell (99,99) is open")
                         : FAIL("End cell (99,99) is a wall — bad generation");
}

// ── Test 4: Maze is fully connected (all open cells reachable from start) ─────
void test_connectivity() {
    Maze m(42);
    auto [sx, sy] = Maze::START;

    std::set<std::pair<int,int>> visited;
    std::queue<std::pair<int,int>> q;
    q.push({sx, sy});
    visited.insert({sx, sy});

    while (!q.empty()) {
        auto [x, y] = q.front(); q.pop();
        for (auto nb : m.open_neighbors(x, y)) {
            if (!visited.count(nb)) {
                visited.insert(nb);
                q.push(nb);
            }
        }
    }

    // Count total open cells
    int total_open = 0;
    for (int y = 0; y < Maze::HEIGHT; y++)
        for (int x = 0; x < Maze::WIDTH; x++)
            if (!m.is_wall(x, y)) total_open++;

    if ((int)visited.size() == total_open)
        PASS("All open cells are reachable from start (fully connected)");
    else
        FAIL("Maze is NOT fully connected — isolated open cells exist");
}

// ── Test 5: Same seed = same maze ─────────────────────────────────────────────
void test_determinism() {
    Maze m1(42), m2(42), m3(99);
    bool same_seed_ok = true, diff_seed_ok = false;

    for (int y = 0; y < Maze::HEIGHT && same_seed_ok; y++)
        for (int x = 0; x < Maze::WIDTH && same_seed_ok; x++)
            if (m1.is_wall(x,y) != m2.is_wall(x,y)) same_seed_ok = false;

    for (int y = 0; y < Maze::HEIGHT && !diff_seed_ok; y++)
        for (int x = 0; x < Maze::WIDTH && !diff_seed_ok; x++)
            if (m1.is_wall(x,y) != m3.is_wall(x,y)) diff_seed_ok = true;

    same_seed_ok ? PASS("Same seed produces identical mazes (deterministic)")
                 : FAIL("Same seed produces different mazes — broken RNG seeding");
    diff_seed_ok ? PASS("Different seeds produce different mazes")
                 : FAIL("Different seeds produce identical mazes — RNG not seeded");
}

// ── Test 6: No even-row/col cells are open (backtracker grid property) ────────
void test_grid_parity() {
    // In recursive backtracker on odd grid:
    // cells at even x AND even y should always be walls
    Maze m(42);
    bool ok = true;
    for (int y = 0; y < Maze::HEIGHT && ok; y += 2)
        for (int x = 0; x < Maze::WIDTH && ok; x += 2)
            if (!m.is_wall(x, y)) ok = false;

    ok ? PASS("Even-coordinate corner cells are walls (backtracker property)")
       : FAIL("Even-coordinate corner cell is open — maze generation bug");
}

// ── Test 7: open_neighbors returns only in-bounds non-wall cells ──────────────
void test_neighbors_valid() {
    Maze m(42);
    bool ok = true;
    for (int y = 1; y < Maze::HEIGHT-1 && ok; y++) {
        for (int x = 1; x < Maze::WIDTH-1 && ok; x++) {
            for (auto [nx, ny] : m.open_neighbors(x, y)) {
                if (!m.in_bounds(nx, ny) || m.is_wall(nx, ny)) ok = false;
            }
        }
    }
    ok ? PASS("open_neighbors returns only valid non-wall in-bounds cells")
       : FAIL("open_neighbors returned an out-of-bounds or wall cell");
}

int main() {
    printf("\n=== test_maze_generation ===\n");
    test_dimensions();
    test_border_walls();
    test_start_end_open();
    test_connectivity();
    test_determinism();
    test_grid_parity();
    test_neighbors_valid();
    printf("\n%s\n", failures == 0 ? "All maze tests passed." : "SOME MAZE TESTS FAILED.");
    return failures > 0 ? 1 : 0;
}
