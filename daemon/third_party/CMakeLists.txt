foreach(dep IN ITEMS spdlog rapidjson)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${dep}/include")
    message(FATAL_ERROR
        "third_party/${dep} is empty, fetch the submodules with "
        "git submodule update --init --recursive")
  endif()
endforeach()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/encore_fas/uapi")
  message(FATAL_ERROR
      "third_party/encore_fas is empty, fetch the submodules with "
      "git submodule update --init --recursive")
endif()

add_library(rapidjson INTERFACE)
target_include_directories(rapidjson SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/rapidjson/include")

add_library(spdlog INTERFACE)
target_include_directories(spdlog SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/spdlog/include")

add_library(encore_fas INTERFACE)
target_include_directories(encore_fas SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/encore_fas/uapi")
