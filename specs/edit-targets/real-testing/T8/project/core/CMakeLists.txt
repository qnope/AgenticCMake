add_library(core STATIC)
target_sources(core PRIVATE core.cpp core.h)
target_include_directories(core PUBLIC include)
target_compile_definitions(core PUBLIC CORE_API PRIVATE CORE_IMPL)
target_compile_features(core PUBLIC cxx_std_20)

add_library(util STATIC util.cpp)
target_compile_definitions(util PRIVATE ${UTIL_FLAG})
target_include_directories(util PUBLIC inc)

set(DYN_NAME dyn)
add_library(${DYN_NAME} STATIC dyn.cpp)

add_library(iface INTERFACE)
target_include_directories(iface INTERFACE iface_inc)
