encore_add_library(encore_controller
    SOURCES profile_controller.cc
    DEPS encore_core encore_data encore_util)

encore_add_library(encore_app
    SOURCES android_delegate.cc config_watcher.cc daemon.cc
    DEPS encore_controller encore_data encore_fas_client encore_platform
         encore_tweaks encore_util)
