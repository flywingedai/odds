cmake_minimum_required(VERSION 3.21)
project(odds_install_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(odds 0.1.0 REQUIRED)

add_executable(odds_install_consumer main.cpp)
target_link_libraries(odds_install_consumer PRIVATE odds::odds)
