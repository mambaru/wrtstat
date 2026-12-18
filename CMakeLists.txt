cmake_minimum_required(VERSION 3.10)
project(wrtstat VERSION "0.9.14")

include(cmake/ci.cmake)

wci_submodule(NAME faslib)
wci_submodule(NAME wjson)

# Атомарные счетчики gcov: без них многопоточные тесты (registry_pool_stress)
# теряют обновления и lcov получает отрицательные счетчики строк.
# Флаг добавляется после сабмодулей, поэтому их сборка не меняется.
if ( CODE_COVERAGE AND "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" )
  add_compile_options(-fprofile-update=atomic)
endif()

add_subdirectory(wrtstat)

if ( BUILD_TESTING )
  enable_testing()
  add_subdirectory(tests)
  if ( WITH_SAMPLES )
    add_subdirectory(examples)
    add_subdirectory(benchmarks)
  endif()
endif()

include(cmake/install.cmake)
