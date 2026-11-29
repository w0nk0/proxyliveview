cmake_minimum_required(VERSION 3.16)
project(proxyliveview CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)

add_executable(proxyliveview src/main.cpp src/graph.hpp src/graph.cpp src/poller.hpp src/poller.cpp)
target_link_libraries(proxyliveview PRIVATE Qt5::Widgets Qt5::Network)
