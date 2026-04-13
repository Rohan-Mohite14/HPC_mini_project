#include "bfs_parallel.hpp"
#include "bfs_sequential.hpp"
#include "maze.hpp"

#include <cstdlib>

int main(int argc, char* argv[]) {
    const int seed = (argc > 1) ? std::atoi(argv[1]) : 42;

    Maze maze(seed);
    maze.print_to_stdout();

    BFSSequential sequential;
    sequential.solve(maze);

    BFSParallel parallel;
    parallel.solve(maze);

    return 0;
}
