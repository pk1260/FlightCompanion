cmake_minimum_required(VERSION 3.21)
project(FlightCompanion VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql)
qt_standard_project_setup()

qt_add_executable(FlightCompanion
    src/main.cpp
    src/ui/MainWindow.h src/ui/MainWindow.cpp
)

target_include_directories(FlightCompanion PRIVATE src)
target_link_libraries(FlightCompanion PRIVATE Qt6::Widgets Qt6::Network Qt6::Sql)