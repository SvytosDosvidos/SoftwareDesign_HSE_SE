cmake_minimum_required(VERSION 3.20)
project(hw_4 CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HTTP REQUIRED IMPORTED_TARGET cpp-httplib)
add_library(common src/service.cpp src/broker.cpp)
target_include_directories(common PUBLIC include)
target_link_libraries(common PUBLIC SQLiteCpp sqlite3 PkgConfig::HTTP hiredis Threads::Threads)

add_executable(orders src/orders.cpp)
target_link_libraries(orders PRIVATE common)

add_executable(payments src/payments.cpp)
target_link_libraries(payments PRIVATE common)
