#pragma once

#include <array>
#include <utility>
#include <vector>

struct Cell {
    bool is_wall = true;
};

class Maze {
public:
    static constexpr int WIDTH = 101;
    static constexpr int HEIGHT = 101;
    static constexpr std::pair<int, int> START{1, 1};
    static constexpr std::pair<int, int> END{WIDTH - 2, HEIGHT - 2};

    explicit Maze(int seed = 42);

    bool is_wall(int x, int y) const;
    bool in_bounds(int x, int y) const;
    std::vector<std::pair<int, int>> open_neighbors(int x, int y) const;
    void print_to_stdout() const;

private:
    std::array<std::array<Cell, WIDTH>, HEIGHT> grid_{};

    void generate(int seed);
};
