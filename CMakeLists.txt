cmake_minimum_required(VERSION 3.20)
project(Fixcast LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Shared header-only target for all apps, tests, and benchmarks
add_library(fixcast_headers INTERFACE)
target_include_directories(fixcast_headers INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(fixcast_headers INTERFACE -Wall -Wextra)

# Exchange app
add_executable(exchange apps/exchange.cpp)
target_link_libraries(exchange PRIVATE fixcast_headers)

include(FetchContent)

# --- GoogleTest ---
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        v1.15.2
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(googletest)
enable_testing()
add_subdirectory(tests)

# --- Google Benchmark ---
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  benchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG        v1.9.1
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(benchmark)
add_subdirectory(bench)