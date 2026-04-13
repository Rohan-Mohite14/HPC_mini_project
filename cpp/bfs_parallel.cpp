#include "bfs_parallel.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <omp.h>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

struct CandidateEdge {
    std::pair<int, int> neighbor;
    std::pair<int, int> parent;
};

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

}  // namespace

void BFSParallel::solve(const Maze& maze) {
    std::cout << "START par\n";

    std::vector<std::pair<int, int>> frontier{Maze::START};
    std::vector<bool> visited(Maze::WIDTH * Maze::HEIGHT, false);
    std::vector<std::pair<int, int>> parent(
        Maze::WIDTH * Maze::HEIGHT,
        std::make_pair(-1, -1)
    );

    visited[index_for(Maze::START.first, Maze::START.second)] = true;

    const auto t_start = Clock::now();
    bool found = false;
    const int requested_threads = std::min(2, std::max(2, omp_get_max_threads()));
    omp_set_dynamic(0);
    omp_set_num_threads(requested_threads);
    std::vector<std::vector<CandidateEdge>> thread_candidates(
        static_cast<std::size_t>(requested_threads)
    );

    while (!frontier.empty()) {
        const auto level_ts = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - t_start
        ).count();

        const int frontier_count = static_cast<int>(frontier.size());

        #pragma omp parallel
        {
            auto& local_candidates = thread_candidates[static_cast<std::size_t>(omp_get_thread_num())];
            local_candidates.clear();
            if (local_candidates.capacity() < 16) {
                local_candidates.reserve(16);
            }

            #pragma omp for schedule(static)
            for (int i = 0; i < frontier_count; ++i) {
                const auto cell = frontier[static_cast<std::size_t>(i)];
                if (cell == Maze::END) {
                    continue;
                }

                const auto neighbors = maze.open_neighbors(cell.first, cell.second);
                for (int neighbor_order = 0;
                     neighbor_order < static_cast<int>(neighbors.size());
                     ++neighbor_order) {
                    local_candidates.push_back(CandidateEdge{
                        neighbors[static_cast<std::size_t>(neighbor_order)],
                        cell,
                    });
                }
            }
        }

        for (const auto& cell : frontier) {
            std::cout << "PAR VISIT " << cell.first << ' ' << cell.second << ' ' << level_ts << '\n';
            if (cell == Maze::END) {
                found = true;
                break;
            }
        }

        if (found) {
            break;
        }

        std::vector<CandidateEdge> merged_candidates;
        std::size_t total_candidates = 0;
        for (const auto& local_candidates : thread_candidates) {
            total_candidates += local_candidates.size();
        }
        merged_candidates.reserve(total_candidates);
        for (const auto& local_candidates : thread_candidates) {
            merged_candidates.insert(
                merged_candidates.end(),
                local_candidates.begin(),
                local_candidates.end()
            );
        }

        std::vector<std::pair<int, int>> next_frontier;
        next_frontier.reserve(merged_candidates.size());

        for (const auto& candidate : merged_candidates) {
            const int neighbor_index = index_for(candidate.neighbor.first, candidate.neighbor.second);
            if (visited[neighbor_index]) {
                continue;
            }

            visited[neighbor_index] = true;
            parent[neighbor_index] = candidate.parent;
            next_frontier.push_back(candidate.neighbor);
        }

        frontier.swap(next_frontier);
    }

    const auto path = visited[index_for(Maze::END.first, Maze::END.second)]
        ? reconstruct_path(parent, Maze::END)
        : std::vector<std::pair<int, int>>{};
    for (const auto& [x, y] : path) {
        std::cout << "PAR PATH " << x << ' ' << y << '\n';
    }

    const auto total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - t_start
    ).count();
    std::cout << "PAR DONE " << total_ms << '\n';
    std::cout.flush();
}
