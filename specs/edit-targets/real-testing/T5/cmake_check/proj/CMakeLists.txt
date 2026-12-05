cmake_minimum_required(VERSION 4.5)
project(x LANGUAGES NONE)
find_package(Qt6 REQUIRED)
find_package(fmt CONFIG REQUIRED)

add_library(app INTERFACE)
target_link_libraries(app INTERFACE fmt::fmt)
