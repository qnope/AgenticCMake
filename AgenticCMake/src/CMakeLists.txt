# Qt is found here so that every folder below sees its targets.
find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)

# The order follows the dependencies: a folder only uses the targets added before it.
add_subdirectory(pch)
add_subdirectory(cmake)
add_subdirectory(presets)
add_subdirectory(model)
add_subdirectory(loader)
add_subdirectory(settings)
add_subdirectory(vcpkg)
add_subdirectory(tool)
add_subdirectory(ai)
add_subdirectory(ui)
add_subdirectory(gui)
add_subdirectory(app)
