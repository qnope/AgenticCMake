add_library(thirddep STATIC src/d.c)
add_library(thirdlib STATIC src/t.c)
target_link_libraries(thirdlib PUBLIC thirddep)
