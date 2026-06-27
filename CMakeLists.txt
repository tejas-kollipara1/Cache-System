cmake_minimum_required(VERSION 3.14)
project(build_cache CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to Release so timing numbers are meaningful
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Warnings + optimization
add_compile_options(
    -Wall -Wextra -Wpedantic
    $<$<CONFIG:Release>:-O2>
    $<$<CONFIG:Debug>:-g -O0>
)

include_directories(include)

add_executable(build_cache
    src/graph.cpp
    src/lru_cache.cpp
    src/build_cache.cpp
    src/main.cpp
)
