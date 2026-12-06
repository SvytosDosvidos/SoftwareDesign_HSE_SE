cmake_minimum_required(VERSION 3.28)
project(hw_3)

set(CMAKE_CXX_STANDARD 20)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/reports.html)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/reports.html" REPORTS_HTML)
configure_file(includes/reports_page.h.in generated/reports_page.h @ONLY)

add_executable(server src/main.cpp)
target_include_directories(server PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_executable(client src/client.cpp)

add_executable(file_store src/file_store.cpp src/artifact_store.cpp)

add_executable(file_analysis src/file_analysis.cpp)
