# A library with parentheses that do not close the call
add_library(tricky STATIC
    lib.cpp
    "pa)ren.txt" # )
    [[br) .txt]]
    other.cpp
)
target_compile_features(tricky PUBLIC cxx_std_20)
