cmake_minimum_required(VERSION 3.22)
project(encore LANGUAGES CXX)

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
    -Wpedantic -Wall -Wextra -Werror -Wformat -Wuninitialized)

set(ENCORE_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_subdirectory(external)
add_subdirectory(base)
add_subdirectory(core)

file(GLOB ENCORED_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(libencored.so ${ENCORED_SOURCES})

target_include_directories(libencored.so PRIVATE "${ENCORE_INCLUDE_DIR}")
target_link_libraries(libencored.so PRIVATE
    rapidjson
    spdlog
    InotifyWatcher
    GameRegistry
    ProfileCore
    EncoreUtility
    DeviceInfo
    BinderNDK
    BinderMonitor
    EncoreBridge)

target_compile_options(libencored.so PRIVATE -flto)
target_link_options(libencored.so PRIVATE -flto)
