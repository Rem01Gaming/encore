include(FetchContent)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Logging initializes its file sink lazily; point it at a temp file.
add_library(encore_test_main STATIC test_main.cc)
target_link_libraries(encore_test_main PUBLIC GTest::gtest encore_util)

function(encore_add_test name)
  cmake_parse_arguments(ARG "" "" "SOURCES;DEPS" ${ARGN})
  add_executable(${name} ${ARG_SOURCES})
  target_link_libraries(${name} PRIVATE ${ARG_DEPS} encore_test_main)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

encore_add_test(core_test
    SOURCES core/game_entry_test.cc core/profile_resolver_test.cc
    DEPS encore_core)
encore_add_test(data_test
    SOURCES data/game_registry_test.cc
    DEPS encore_data)
encore_add_test(app_test
    SOURCES app/profile_controller_test.cc
    DEPS encore_controller)
encore_add_test(tweaks_test
    SOURCES tweaks/overlay_layout_test.cc
    DEPS encore_tweaks)
encore_add_test(cli_test
    SOURCES cli/log_commands_test.cc
    DEPS encore_cli)
