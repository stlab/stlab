if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set(stlab_Clang_base_flags /W4 /WX -Wpedantic)
  set(stlab_Clang_debug_flags)
else()
  set(stlab_Clang_base_flags -Wall -Werror -ftemplate-backtrace-limit=0)
  set(stlab_Clang_debug_flags -gdwarf-3)
endif()
set(stlab_Clang_coverage_flags --coverage)
set(stlab_Clang_release_flags)

string(CONCAT generator
  "${stlab_Clang_base_flags};"
  "$<$<OR:$<CONFIG:DEBUG>,"
  "$<CONFIG:RELWITHDEBINFO>>:${stlab_Clang_debug_flags};>"
  "$<$<OR:$<CONFIG:RELEASE>,"
  "$<CONFIG:RELWITHDEBINFO>,"
  "$<CONFIG:MINSIZEREL>>:${stlab_Clang_release_flags};>"
  "$<$<AND:$<CONFIG:DEBUG>,"
  "$<BOOL:${stlab.coverage}>>:${stlab_Clang_debug_flags};>")

target_compile_options(development INTERFACE
  $<$<CXX_COMPILER_ID:Clang>:${generator}>)

if(NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_link_libraries(development INTERFACE
    $<$<CXX_COMPILER_ID:Clang>:${generator}>)
endif()
