# The core library
add_library(core STATIC)
target_sources(core PRIVATE core.cpp)

target_include_directories(core PUBLIC include)
# version comes from a variable: locked
target_compile_definitions(core PRIVATE "CORE_VERSION=\"${PROJECT_VERSION}\"")
target_compile_features(core PUBLIC cxx_std_20)
target_link_libraries(core
    PRIVATE
        spdlog::spdlog
        Foo_Bar::Foo_Bar
)
