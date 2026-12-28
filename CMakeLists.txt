cmake_minimum_required(VERSION 3.24)
project(dual-link-tunnel-with-failover)

# Another flag for intelliSense
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# GoogleTest requires at least C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_Declare(
  spdlog
  URL https://github.com/gabime/spdlog/archive/refs/tags/v1.17.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googletest)
FetchContent_MakeAvailable(spdlog)

# source files for dl-tun
add_subdirectory(src)

# Header files
add_subdirectory(lib)

# Tests
enable_testing()
add_subdirectory(tests)