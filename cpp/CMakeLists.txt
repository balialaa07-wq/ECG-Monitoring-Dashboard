cmake_minimum_required(VERSION 3.16)

project(ecg_monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Charts SerialPort)

add_executable(ecg_monitor ecg_monitor.cpp)

target_link_libraries(ecg_monitor PRIVATE
    Qt6::Widgets
    Qt6::Charts
    Qt6::SerialPort
)
