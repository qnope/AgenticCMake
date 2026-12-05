cmake_minimum_required(VERSION 4.5)
project(demo VERSION 1.2 LANGUAGES CXX)

# packages
find_package(spdlog CONFIG REQUIRED)
find_package(Foo_Bar CONFIG REQUIRED)

add_subdirectory(core)
add_subdirectory(app)
add_subdirectory(old)
