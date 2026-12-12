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

#include <algorithm>
#include <cstdlib>

#include "Encore.hpp"
#include "EncoreLog.hpp"
#include "Profiler.hpp"
#include "Write2File.hpp"

#include "DeviceMitigationStore.hpp"
#include "EncoreConfigStore.hpp"

#include <EncoreUtility.hpp>
#include <ShellUtility.hpp>

void set_profiler_env_vars() {
    // Get preferences from config store
    auto prefs = config_store.get_preferences();

    // Clear all existing _ENCORE_* environment variables
    extern char **environ;
    for (char **env = environ; *env; ++env) {
        std::string env_str(*env);
        if (env_str.find("ENCORE_") == 0) {
            // Extract the variable name (up to '=')
            size_t eq_pos = env_str.find('=');
            if (eq_pos != std::string::npos) {
                std::string var_name = env_str.substr(0, eq_pos);
                unsetenv(var_name.c_str());
            }
        }
    }

    auto mitigation_items = device_mitigation_store.get_cached_mitigation_items(prefs.use_device_mitigation);

    // Set environment variable for mitigation items
    for (const auto &item : mitigation_items) {
        std::string env_var = "ENCORE_" + item;
        std::transform(env_var.begin(), env_var.end(), env_var.begin(), [](unsigned char c) {
            if (!std::isalnum(c) && c != '_') return '_';
            return static_cast<char>(std::toupper(c));
        });

        setenv(env_var.c_str(), "1", 1);
        LOGD_TAG("Profiler", "Set mitigation env var: {}", env_var);
    }

    // Set CPU Governor variables
    EncoreConfigStore::CPUGovernor cpu_governor_preference = config_store.get_cpu_governor();
    setenv("ENCORE_BALANCED_CPUGOV", cpu_governor_preference.balance.c_str(), 1);
    setenv("ENCORE_POWERSAVE_CPUGOV", cpu_governor_preference.powersave.c_str(), 1);
}

void run_perfcommon(void) {
    write2file(PROFILE_MODE, 0, "\n"); // 0 = initializing

    if (config_store.get_preferences().disable_tweaks) {
        LOGI_TAG("Profiler", "Tweaks are disabled in config, skipping perfcommon");
        return;
    }

    set_profiler_env_vars();

    if (systemv("%s/bin/encore_profiler perfcommon", MODPATH)) {
        LOGE("Unable to execute profiler changes to perfcommon");
    }
}

void apply_profile(const Profile &profile) {
    write2file(PROFILE_MODE, static_cast<int>(profile.mode), "\n");

    if (!profile.tweaks_enabled) {
        LOGI_TAG("Profiler", "Tweaks are disabled in config, skipping profile {}", static_cast<int>(profile.mode));
        return;
    }

    const char *arg = "balance";
    switch (profile.mode) {
        case Mode::Performance: arg = profile.lite ? "performance_lite" : "performance"; break;
        case Mode::Balance: arg = "balance"; break;
        case Mode::Powersave: arg = "powersave"; break;
    }

    set_profiler_env_vars();

    if (systemv("%s/bin/encore_profiler %s", MODPATH, arg) != 0) {
        LOGE_TAG("Profiler", "Unable to execute profiler changes to {}", arg);
    }
}
