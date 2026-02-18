cmake_minimum_required(VERSION 3.15)
project(UdpTcpBridge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(UdpTcpBridge WIN32
    src/main.cpp
    src/gui.cpp
    src/network.cpp
)

target_include_directories(UdpTcpBridge PRIVATE src)
target_link_libraries(UdpTcpBridge PRIVATE ws2_32 comctl32)
