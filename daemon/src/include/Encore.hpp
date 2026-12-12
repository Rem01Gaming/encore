/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <cstdint>
#include <string>

#define NOTIFY_TITLE "Encore Tweaks"
#define LOG_TAG "EncoreTweaks"

#define CONFIG_DIR "/data/adb/.config/encore"
#define MODPATH "/data/adb/modules/encore"

#define LOG_FILE CONFIG_DIR "/encore.log"
#define PROFILE_MODE CONFIG_DIR "/current_profile"
#define CONFIG_FILE CONFIG_DIR "/config.json"
#define DEVICE_MITIGATION_FILE CONFIG_DIR "/device_mitigation.json"
#define DEFAULT_CPU_GOV CONFIG_DIR "/default_cpu_gov"
#define ENCORE_GAMELIST CONFIG_DIR "/gamelist.json"

#define MODULE_PROP MODPATH "/module.prop"
#define MODULE_UPDATE MODPATH "/update"

/**
 * @brief Per-app performance preset.
 */
enum class Preset : uint8_t {
    Powersave,
    Balance,
    Performance,
};

inline const char *preset_to_string(Preset p) {
    switch (p) {
        case Preset::Powersave: return "powersave";
        case Preset::Balance: return "balance";
        case Preset::Performance: return "performance";
    }
    return "performance";
}

/** @return true and sets @p out if @p s names a preset. */
inline bool preset_from_string(const std::string &s, Preset &out) {
    if (s == "powersave") out = Preset::Powersave;
    else if (s == "balance") out = Preset::Balance;
    else if (s == "performance") out = Preset::Performance;
    else return false;
    return true;
}

/** @brief Gamelist entry */
struct EncoreGameList {
    std::string package_name;
    Preset preset = Preset::Performance;
    bool lite_mode = false;
    bool enable_dnd = false;
};
