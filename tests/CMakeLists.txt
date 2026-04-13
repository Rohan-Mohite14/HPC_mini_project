cmake_minimum_required(VERSION 3.15)

if(APPLE AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    file(GLOB HOMEBREW_GXX_CANDIDATES
        "/opt/homebrew/bin/g++-*"
        "/usr/local/bin/g++-*"
    )
    list(SORT HOMEBREW_GXX_CANDIDATES COMPARE NATURAL ORDER DESCENDING)
    list(LENGTH HOMEBREW_GXX_CANDIDATES HOMEBREW_GXX_COUNT)
    if(HOMEBREW_GXX_COUNT GREATER 0)
        list(GET HOMEBREW_GXX_CANDIDATES 0 HOMEBREW_GXX)
        get_filename_component(HOMEBREW_GXX_DIR "${HOMEBREW_GXX}" DIRECTORY)
        get_filename_component(HOMEBREW_GXX_NAME "${HOMEBREW_GXX}" NAME)
        string(REPLACE "g++-" "gcc-" HOMEBREW_GCC_NAME "${HOMEBREW_GXX_NAME}")
        set(CMAKE_CXX_COMPILER "${HOMEBREW_GXX}" CACHE FILEPATH "Homebrew g++" FORCE)
        set(CMAKE_C_COMPILER "${HOMEBREW_GXX_DIR}/${HOMEBREW_GCC_NAME}" CACHE FILEPATH "Homebrew gcc" FORCE)
    endif()
endif()

project(MazeSolverTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SOLVER_SRC must be passed in: -DSOLVER_SRC=<path to cpp/>
if(NOT DEFINED SOLVER_SRC)
    message(FATAL_ERROR "SOLVER_SRC must be set to the cpp/ directory path")
endif()

if(IS_ABSOLUTE "${SOLVER_SRC}")
    set(SOLVER_SRC_ABS "${SOLVER_SRC}")
else()
    get_filename_component(SOLVER_SRC_ABS "${SOLVER_SRC}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
endif()
set(SOLVER_SRC "${SOLVER_SRC_ABS}")

find_package(OpenMP REQUIRED)

# Shared solver sources (exclude main.cpp)
set(SOLVER_SOURCES
    ${SOLVER_SRC}/maze.cpp
    ${SOLVER_SRC}/bfs_sequential.cpp
    ${SOLVER_SRC}/bfs_parallel.cpp
)

# ── test_maze_generation ──────────────────────────────────────────────────────
add_executable(test_maze_generation
    test_maze_generation.cpp
    ${SOLVER_SOURCES}
)
target_include_directories(test_maze_generation PRIVATE ${SOLVER_SRC})
target_link_libraries(test_maze_generation PRIVATE OpenMP::OpenMP_CXX)

# ── test_bfs_correctness ──────────────────────────────────────────────────────
add_executable(test_bfs_correctness
    test_bfs_correctness.cpp
    ${SOLVER_SOURCES}
)
target_include_directories(test_bfs_correctness PRIVATE ${SOLVER_SRC})
target_link_libraries(test_bfs_correctness PRIVATE OpenMP::OpenMP_CXX)

# ── test_event_protocol ───────────────────────────────────────────────────────
# Takes path to compiled maze_solver binary as argv[1]
add_executable(test_event_protocol
    test_event_protocol.cpp
)
target_include_directories(test_event_protocol PRIVATE ${SOLVER_SRC})

# ── test_performance ──────────────────────────────────────────────────────────
# Takes path to compiled maze_solver binary as argv[1]
add_executable(test_performance
    test_performance.cpp
    ${SOLVER_SOURCES}
)
target_include_directories(test_performance PRIVATE ${SOLVER_SRC})
target_link_libraries(test_performance PRIVATE OpenMP::OpenMP_CXX)
