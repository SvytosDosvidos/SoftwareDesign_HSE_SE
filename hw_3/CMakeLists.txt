cmake_minimum_required(VERSION 3.28)
project(hw_3)

set(CMAKE_CXX_STANDARD 20)

add_executable(server src/main.cpp)
add_executable(client src/client.cpp
        includes/peoples.h
        src/people.cpp
)

add_executable(file_store src/file_store.cpp src/artifact_store.cpp)

add_executable(file_analysis src/file_analysis.cpp)
