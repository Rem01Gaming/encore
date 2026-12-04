cmake_minimum_required(VERSION 3.22)
project(encore LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CheckPIESupported)
include(EncoreModule)

# ---------------------------------------------------------------------------
# Toolchain configuration (equivalent of the old Application.mk)
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Android executables must be PIE.
check_pie_supported(LANGUAGES CXX)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Optimisation level used for every non-debug build. AGP builds its "release"
# variant as RelWithDebInfo, so both are pinned to the same flags.
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -DNDEBUG")

add_compile_options(
    -fexceptions
    -Wpedantic -Wall -Wextra -Werror -Wformat -Wuninitialized)

set(ENCORE_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

# ---------------------------------------------------------------------------
# Dependencies and components
# ---------------------------------------------------------------------------
add_subdirectory(external)
add_subdirectory(base)

# ---------------------------------------------------------------------------
# encored
#
# The executable is named lib*.so on purpose: AGP only packages (and strips)
# files that look like native libraries, so this lets :module pick up the
# binary from the daemon's stripped native libs. It is renamed to `encored`
# when the module zip is assembled.
# ---------------------------------------------------------------------------
file(GLOB ENCORED_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(libencored.so ${ENCORED_SOURCES})

target_include_directories(libencored.so PRIVATE "${ENCORE_INCLUDE_DIR}")
target_link_libraries(libencored.so PRIVATE
    rapidjson
    spdlog
    InotifyWatcher
    GameRegistry
    EncoreUtility
    DeviceInfo
    BinderNDK
    BinderMonitor)

target_compile_options(libencored.so PRIVATE -flto)
target_link_options(libencored.so PRIVATE -flto)
