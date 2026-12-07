# Host-side unit tests for the cycle logic. Not part of the ESP-IDF build.
#
#   cmake -S test -B test/build && cmake --build test/build && ./test/build/test_cycle
cmake_minimum_required(VERSION 3.16)
project(fairgame_test C)

set(CMAKE_C_STANDARD 11)
add_executable(test_cycle test_cycle.c ../main/cycle.c)
target_include_directories(test_cycle PRIVATE ../main)
target_compile_options(test_cycle PRIVATE -Wall -Wextra -Werror)

enable_testing()
add_test(NAME cycle COMMAND test_cycle)
