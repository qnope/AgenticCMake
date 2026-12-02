# Each folder of src/ is its own target, defined in its own CMakeLists.txt that
# lists its files by name: a file that is not listed is not built.
add_subdirectory(config)
add_subdirectory(src)
