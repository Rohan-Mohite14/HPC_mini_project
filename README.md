# Parallel Maze Solver Using OpenMP and Pygame

A High Performance Computing mini project that compares **Sequential BFS** and **Parallel BFS** for maze solving.  
The project uses:

- `C++` for maze generation and solver implementation
- `OpenMP` for parallelization
- `Python + Pygame` for visualization

The application generates a maze, solves it using both sequential and parallel Breadth First Search, and displays the traversal process side by side so the performance difference can be observed visually.

## Features

- Random maze generation
- Sequential BFS maze solving
- Parallel BFS maze solving using OpenMP
- Real-time visualization with Pygame
- Side-by-side comparison of sequential and parallel traversal
- Replay, pause/resume, and new maze options
- Timing comparison between both approaches

## Project Structure

```text
HPC_mini_project/
├── cpp/
│   ├── main.cpp
│   ├── maze.cpp
│   ├── maze.hpp
│   ├── bfs_sequential.cpp
│   ├── bfs_sequential.hpp
│   ├── bfs_parallel.cpp
│   ├── bfs_parallel.hpp
│   └── CMakeLists.txt
├── python/
│   └── visualizer.py
├── tests/
├── run.sh
└── README.md
