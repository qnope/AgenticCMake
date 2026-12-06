# Each folder of src/ is its own target, defined in its own CMakeLists.txt that
# lists its files by name: a file that is not listed is not built.
add_subdirectory(config)
# The logo, before src/: the app gives itself the logo with agentic_cmake_add_app_icon.
add_subdirectory(assets)
add_subdirectory(src)
