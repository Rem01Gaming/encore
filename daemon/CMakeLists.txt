cmake_minimum_required(VERSION 3.22)
project(encore LANGUAGES CXX)

option(ENCORE_BUILD_TESTS "Build the host unit tests" OFF)
option(ENCORE_WERROR "Treat compiler warnings as errors" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CheckPIESupported)
include(EncoreModule)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

check_pie_supported(LANGUAGES CXX)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -DNDEBUG")

add_compile_options(
    -fexceptions
    -Wpedantic -Wall -Wextra -Wformat -Wuninitialized)
if(ENCORE_WERROR)
  add_compile_options(-Werror)
endif()

set(ENCORE_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(NOT ANDROID)
  # Host builds (unit tests) have no Bionic, so provide the few Android-only
  # headers the platform layer includes.
  include_directories(SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/host_stubs")
endif()

add_subdirectory(third_party)
add_subdirectory(src)

if(ENCORE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
