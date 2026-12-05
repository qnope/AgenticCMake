add_executable(My_App)
target_sources(My_App PRIVATE main.cpp)
target_compile_features(My_App PRIVATE cxx_std_26)
