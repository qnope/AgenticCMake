if(NOT TARGET Foo_Bar::Foo_Bar)
  add_library(Foo_Bar::Foo_Bar INTERFACE IMPORTED)
  target_compile_definitions(Foo_Bar::Foo_Bar INTERFACE HAVE_FOO_BAR=1)
endif()
