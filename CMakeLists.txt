cmake_minimum_required(VERSION 3.10)

project(crogue)

find_package(tcodlib CONFIG REQUIRED)

add_executable(CRogue crogue.cpp)

target_link_libraries(CRogue PRIVATE tcodlib::tcodlib)
