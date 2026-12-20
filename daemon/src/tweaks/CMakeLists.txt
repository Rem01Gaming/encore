encore_add_library(encore_tweaks
    SOURCES device_mitigation_store.cc overlay_data_store.cc overlay_layout.cc
            profile_applier.cc
    DEPS encore_core encore_data encore_platform encore_util)
