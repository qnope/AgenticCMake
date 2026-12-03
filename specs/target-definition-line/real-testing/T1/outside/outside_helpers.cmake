function(outside_make_target name)
  add_custom_target(${name}
    COMMAND echo outside)
endfunction()
