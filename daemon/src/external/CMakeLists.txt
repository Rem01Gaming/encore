# Header-only third party dependencies (git submodules).

foreach(dep IN ITEMS spdlog rapidjson)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${dep}/include")
        message(FATAL_ERROR
            "external/${dep} is empty. Fetch the submodules with git submodule update --init --recursive")
    endif()
endforeach()

add_library(rapidjson INTERFACE)
target_include_directories(rapidjson SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/rapidjson/include")

add_library(spdlog INTERFACE)
target_include_directories(spdlog SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/spdlog/include")
