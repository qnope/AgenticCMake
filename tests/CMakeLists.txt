find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

# One test executable per folder, each with its own main.cpp. Each test runs in
# under 1 ms; the ones that cannot are labelled "slow" in the folder's CMakeLists.txt.
add_subdirectory(cmake)
add_subdirectory(model)
add_subdirectory(loader)
add_subdirectory(settings)
add_subdirectory(vcpkg)
add_subdirectory(presets)
add_subdirectory(gui)
