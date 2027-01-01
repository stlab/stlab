cmake_minimum_required(VERSION 3.24)

include(cmake/CPM.cmake)
# [DEPENDENCY] https://github.com/stlab/cpp-library/releases
CPMAddPackage("gh:stlab/cpp-library@8.0.0")
include("${cpp-library_SOURCE_DIR}/cpp-library.cmake")
cpp_library_enable_dependency_tracking()

set(CMAKE_CXX_STANDARD 20 CACHE STRING "The C++ standard to use")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
project(stlab LANGUAGES CXX)
option(STLAB_INSTALL "Enable installation of stlab" ${PROJECT_IS_TOP_LEVEL})

if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  add_compile_options(/EHsc)
else()
  add_compile_options(-fexceptions)
endif()

include(CTest)
include(GNUInstallDirs)
include(CMakeDependentOption)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

option(BUILD_DOCS "Generate API documentation with Doxygen (requires Doxygen on PATH)" OFF)
option(STLAB_DOXYGEN "Deprecated alias for BUILD_DOCS" OFF)
if(STLAB_DOXYGEN AND NOT BUILD_DOCS)
  set(BUILD_DOCS ON CACHE BOOL "Generate API documentation with Doxygen" FORCE)
  message(STATUS "stlab: STLAB_DOXYGEN is deprecated; use BUILD_DOCS or cmake --preset=docs")
endif()
option(STLAB_DOXYGEN_RELAXED_WARNINGS
  "Disable WARN_IF_UNDOCUMENTED / WARN_AS_ERROR (set OFF for cpp-library-strict builds)" ON)
set(stlab_docs_options
  "FULL_PATH_NAMES = YES"
  "STRIP_FROM_PATH = ${CMAKE_CURRENT_SOURCE_DIR}/include"
  "INCLUDE_PATH = ${PROJECT_BINARY_DIR}/include"
  "ENABLE_PREPROCESSING = YES"
  "MACRO_EXPANSION = YES"
  "EXPAND_ONLY_PREDEF = YES"
  "PREDEFINED = STLAB_VERSION_NAMESPACE_BEGIN()= STLAB_VERSION_NAMESPACE_END()= __cpp_has_concepts=202002L STLAB_NODISCARD()=[[nodiscard]]"
  "HIDE_FRIEND_COMPOUNDS = YES"
  "LAYOUT_FILE = ${CMAKE_CURRENT_SOURCE_DIR}/docs/doxygen/DoxygenLayout.xml")
if(STLAB_DOXYGEN_RELAXED_WARNINGS)
  list(APPEND stlab_docs_options "WARN_IF_UNDOCUMENTED = NO" "WARN_AS_ERROR = NO")
endif()
cpp_library_setup(
  DESCRIPTION "Modern, modular C++ algorithms, data structures, and concurrency primitives"
  NAMESPACE stlab
  REQUIRES_CPP_VERSION 20
  ENABLE_THREADS OFF
  INSTALL_OPTION STLAB_INSTALL
  HEADERS version.hpp
  SOURCES stlab.cpp
  DOCS_EXCLUDE_SYMBOLS "stlab::detail"
  DOCS_INPUTS docs/doxygen
  DOCS_OPTIONS ${stlab_docs_options})

add_library(stlab-core INTERFACE)
add_library(stlab::stlab-core ALIAS stlab-core)

# [DEPENDENCY] https://github.com/stlab/stlab-execution/releases
set(STLAB_EXECUTION_VERSION 1.0.2)
CPMAddPackage("gh:stlab/stlab-execution@${STLAB_EXECUTION_VERSION}")
# Backend selection belongs to execution. These resolved values are needed only by private tests.
get_target_property(stlab_execution_imported stlab::execution IMPORTED)
get_target_property(stlab_execution_type stlab::execution TYPE)
if(NOT stlab_execution_imported)
  get_target_property(stlab_execution_source stlab::execution SOURCE_DIR)
  foreach(setting IN ITEMS STLAB_THREAD_SYSTEM STLAB_TASK_SYSTEM STLAB_MAIN_EXECUTOR)
    get_directory_property(${setting} DIRECTORY "${stlab_execution_source}" DEFINITION ${setting})
  endforeach()
endif()

# [DEPENDENCY] https://github.com/stlab/stlab-algorithm/releases
CPMAddPackage("gh:stlab/stlab-algorithm@4.0.1")
# [DEPENDENCY] https://github.com/stlab/stlab-forest/releases
CPMAddPackage("gh:stlab/stlab-forest@4.0.1")
target_link_libraries(stlab PUBLIC
  $<BUILD_INTERFACE:stlab::algorithm>
  $<INSTALL_INTERFACE:stlab::$<1:algorithm>>
  $<BUILD_INTERFACE:stlab::execution>
  $<INSTALL_INTERFACE:stlab::$<1:execution>>
  $<BUILD_INTERFACE:stlab::forest>
  $<INSTALL_INTERFACE:stlab::$<1:forest>>)
target_link_libraries(stlab-core INTERFACE
  $<BUILD_INTERFACE:stlab::execution>
  $<INSTALL_INTERFACE:stlab::$<1:execution>>
  $<BUILD_INTERFACE:stlab::forest>
  $<INSTALL_INTERFACE:stlab::$<1:forest>>)
# Defer the installed package's target lookup to the consumer. Otherwise CMake
# requires the source dependency to be exported even when its install option is OFF.

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build" FORCE)
endif()
cmake_dependent_option(stlab.coverage
  "Enable binary instrumentation to collect test coverage information in the DEBUG configuration"
  OFF PROJECT_IS_TOP_LEVEL OFF)

cmake_dependent_option(STLAB_NO_STD_COROUTINES
  "Suppress usage of standard coroutines. Useful for non-conforming compilers."
  OFF "CMAKE_CXX_STANDARD VERSION_GREATER_EQUAL 20" ON)
if(STLAB_NO_STD_COROUTINES)
  set(STLAB_STD_COROUTINES 0)
else()
  set(STLAB_STD_COROUTINES 1)
endif()

target_include_directories(stlab PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_definitions(stlab PUBLIC $<$<BOOL:${WIN32}>:NOMINMAX>)
if(WIN32 AND BUILD_SHARED_LIBS)
  target_compile_definitions(stlab PRIVATE STLAB_BUILD_SHARED_LIBRARY)
endif()

add_subdirectory(include/stlab)
add_subdirectory(src)

# [DEPENDENCY] https://github.com/stlab/stlab-copy-on-write/releases
CPMAddPackage("gh:stlab/stlab-copy-on-write@1.1.1")
target_link_libraries(stlab PUBLIC
  $<BUILD_INTERFACE:stlab::copy-on-write>
  $<INSTALL_INTERFACE:stlab::$<1:copy-on-write>>)
# [DEPENDENCY] https://github.com/stlab/stlab-enum-ops/releases
CPMAddPackage("gh:stlab/stlab-enum-ops@1.2.0")
target_link_libraries(stlab PUBLIC
  $<BUILD_INTERFACE:stlab::enum-ops>
  $<INSTALL_INTERFACE:stlab::$<1:enum-ops>>)

message(STATUS "stlab: Disable Coroutines: ${STLAB_NO_STD_COROUTINES}")

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten" OR STLAB_EMSCRIPTEN_PTHREADS)
    # [DEPENDENCY] https://github.com/doctest/doctest/releases
    CPMAddPackage("gh:doctest/doctest@2.5.3")
  endif()
  add_subdirectory(test)
endif()

include("${cpp-library_SOURCE_DIR}/cmake/cpp-library-install.cmake")
cpp_library_map_dependency("$<INSTALL_INTERFACE:stlab::$<1:execution>>"
  "stlab-execution ${STLAB_EXECUTION_VERSION}")
cpp_library_map_dependency("$<INSTALL_INTERFACE:stlab::$<1:algorithm>>" "stlab-algorithm 4.0.1")
cpp_library_map_dependency("$<INSTALL_INTERFACE:stlab::$<1:forest>>" "stlab-forest 4.0.1")
# These existing release dependencies can be supplied by CPM's source cache without
# a tracked find_package call; retain their actual package constraints for installation.
cpp_library_map_dependency("$<INSTALL_INTERFACE:stlab::$<1:copy-on-write>>"
  "stlab-copy-on-write 1.1.1")
cpp_library_map_dependency("$<INSTALL_INTERFACE:stlab::$<1:enum-ops>>" "stlab-enum-ops 1.2.0")
if(STLAB_INSTALL)
  install(TARGETS stlab-core EXPORT stlabTargets)
endif()
