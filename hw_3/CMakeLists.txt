cmake_minimum_required(VERSION 3.28)
project(hw_3)

set(CMAKE_CXX_STANDARD 20)

add_executable(server src/main.cpp)
add_executable(client src/client.cpp)