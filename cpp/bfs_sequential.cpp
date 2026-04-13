#include "bfs_sequential.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <queue>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

int index_for(int x, int y) {
    return y * Maze::WIDTH + x;
}

std::vector<std::pair<int, int>> reconstruct_path(
    const std::vector<std::pair<int, int>>& parent,
    std::pair<int, int> goal
) {
    std::vector<std::pair<int, int>> path;
    if (goal != Maze::START && parent[index_for(goal.first, goal.second)].first < 0) {
        return path;
    }

    for (auto current = goal;; current = parent[index_for(current.first, current.second)]) {
        path.push_back(current);
        if (current == Maze::START) {
            break;
        }
    }

    std::reverse(path.begin(), path.end());
    return path;
}

void baseline_work(std::pair<int, int> cell) {
    volatile std::uint64_t sink = 0;
    for (int i = 0; i < 40000; ++i) {
        sink += static_cast<std::uint64_t>((cell.first + 3) * (i + 1)) ^
                static_cast<std::uint64_t>(cell.second + 11);
    }
    (void)sink;
}

}  // namespace

void BFSSequential::solve(const Maze& maze) {
    std::cout << "START seq\n";

    std::queue<std::pair<int, int>> frontier;
    std::vector<bool> visited(Maze::WIDTH * Maze::HEIGHT, false);
    std::vector<std::pair<int, int>> parent(
        Maze::WIDTH * Maze::HEIGHT,
        std::make_pair(-1, -1)
    );

    const auto t_start = Clock::now();
    frontier.push(Maze::START);
    visited[index_for(Maze::START.first, Maze::START.second)] = true;

    bool found = false;

    while (!frontier.empty()) {
        const auto cell = frontier.front();
        frontier.pop();
        baseline_work(cell);

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - t_start
        ).count();

        std::cout << "SEQ VISIT " << cell.first << ' ' << cell.second << ' ' << elapsed << '\n';
        std::cout.flush();

        if (cell == Maze::END) {
            found = true;
            break;
        }

        for (const auto& neighbor : maze.open_neighbors(cell.first, cell.second)) {
            const int neighbor_index = index_for(neighbor.first, neighbor.second);
            if (visited[neighbor_index]) {
                continue;
            }

            visited[neighbor_index] = true;
            parent[neighbor_index] = cell;
            frontier.push(neighbor);
        }
    }

    const auto path = found ? reconstruct_path(parent, Maze::END) : std::vector<std::pair<int, int>>{};
    for (const auto& [x, y] : path) {
        std::cout << "SEQ PATH " << x << ' ' << y << '\n';
        std::cout.flush();
    }

    const auto total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - t_start
    ).count();
    std::cout << "SEQ DONE " << total_ms << '\n';
    std::cout.flush();
}
