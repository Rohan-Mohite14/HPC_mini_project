#include "maze.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <stack>

namespace {

constexpr std::array<std::pair<int, int>, 4> kGenerationDirs{{
    {0, -2},
    {2, 0},
    {0, 2},
    {-2, 0},
}};

constexpr std::array<std::pair<int, int>, 4> kStepDirs{{
    {0, -1},
    {1, 0},
    {0, 1},
    {-1, 0},
}};

}  // namespace

Maze::Maze(int seed) {
    generate(seed);
}

bool Maze::is_wall(int x, int y) const {
    return grid_[y][x].is_wall;
}

bool Maze::in_bounds(int x, int y) const {
    return x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT;
}

std::vector<std::pair<int, int>> Maze::open_neighbors(int x, int y) const {
    std::vector<std::pair<int, int>> neighbors;
    neighbors.reserve(4);

    for (const auto& [dx, dy] : kStepDirs) {
        const int nx = x + dx;
        const int ny = y + dy;
        if (in_bounds(nx, ny) && !is_wall(nx, ny)) {
            neighbors.emplace_back(nx, ny);
        }
    }

    return neighbors;
}

void Maze::print_to_stdout() const {
    std::cout << "MAZE " << WIDTH << ' ' << HEIGHT << '\n';
    for (int y = 0; y < HEIGHT; ++y) {
        std::cout << "WALL " << y << ' ';
        for (int x = 0; x < WIDTH; ++x) {
            std::cout << (grid_[y][x].is_wall ? '1' : '0');
        }
        std::cout << '\n';
    }
}

void Maze::generate(int seed) {
    for (auto& row : grid_) {
        for (auto& cell : row) {
            cell.is_wall = true;
        }
    }

    std::mt19937 rng(seed);
    std::stack<std::pair<int, int>> stack;

    grid_[START.second][START.first].is_wall = false;
    stack.push(START);

    while (!stack.empty()) {
        const auto [x, y] = stack.top();

        std::vector<std::pair<int, int>> candidates;
        candidates.reserve(4);

        for (const auto& [dx, dy] : kGenerationDirs) {
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx <= 0 || nx >= WIDTH - 1 || ny <= 0 || ny >= HEIGHT - 1) {
                continue;
            }
            if (grid_[ny][nx].is_wall) {
                candidates.emplace_back(nx, ny);
            }
        }

        if (candidates.empty()) {
            stack.pop();
            continue;
        }

        std::shuffle(candidates.begin(), candidates.end(), rng);
        const auto [nx, ny] = candidates.front();
        const int wall_x = x + (nx - x) / 2;
        const int wall_y = y + (ny - y) / 2;

        grid_[wall_y][wall_x].is_wall = false;
        grid_[ny][nx].is_wall = false;
        stack.emplace(nx, ny);
    }

    grid_[START.second][START.first].is_wall = false;
    grid_[END.second][END.first].is_wall = false;
}
