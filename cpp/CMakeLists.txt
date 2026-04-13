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

project(MazeSolver CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenMP REQUIRED)

add_executable(maze_solver
    main.cpp
    maze.cpp
    bfs_sequential.cpp
    bfs_parallel.cpp
)

target_compile_options(maze_solver PRIVATE -O2 -Wall -Wextra)
target_link_libraries(maze_solver PRIVATE OpenMP::OpenMP_CXX)
