# CMake 4.5 gives MSVC 19.52 (Visual Studio 18) no C++26 flag, so
# target_compile_features(cxx_std_26) fails there. Map C++26 to /std:c++latest.
if(MSVC AND NOT CMAKE_CXX26_STANDARD_COMPILE_OPTION)
    set(CMAKE_CXX26_STANDARD_COMPILE_OPTION "-std:c++latest")
    set(CMAKE_CXX26_EXTENSION_COMPILE_OPTION "-std:c++latest")
    list(APPEND CMAKE_CXX_COMPILE_FEATURES cxx_std_26)
    list(APPEND CMAKE_CXX26_COMPILE_FEATURES cxx_std_26)
endif()
