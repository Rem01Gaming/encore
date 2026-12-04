# Helpers shared by the daemon and its base libraries.

# encore_add_library(<name> [<dependency>...])
#
# Declares a static library out of every *.cpp in the calling directory.
# Its directory is exported as an include path, and dependencies are linked
# publicly so headers (and their includes) propagate to consumers.
function(encore_add_library name)
    file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
    add_library(${name} STATIC ${sources})
    target_include_directories(${name}
        PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}"
        PRIVATE "${ENCORE_INCLUDE_DIR}")
    if(ARGN)
        target_link_libraries(${name} PUBLIC ${ARGN})
    endif()
endfunction()
