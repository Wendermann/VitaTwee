cmake_minimum_required(VERSION 3.16)
project(VitaTweeTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_util test_util.cpp ../src/util.cpp)
target_include_directories(test_util PRIVATE ../src)

enable_testing()
add_test(NAME util COMMAND test_util)
