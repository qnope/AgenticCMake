ADD_EXECUTABLE(app main.cpp)
#[[ bracket comment ( with ) parens
add_library(hidden x.cpp)
]]
message(STATUS "say \"hi\"\nnext line (not closing)" [=[x]]y]=] [[a b]]) # trailing
#[=[ another
]=]
if((A) OR B)
endif()
set(V ${LIST} "${LIST}" a;b "a;b" ${UNKNOWN} ";;")
