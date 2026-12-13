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

#include "tweaks/profile_applier.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>

#include "platform/system/shell.h"
#include "util/file_util.h"
#include "util/log.h"
#include "util/paths.h"

extern char** environ;

namespace encore {

void ProfileApplier::SetProfilerEnv() const {
  const auto prefs = config_.GetPreferences();

  // Clear every ENCORE_* variable left over from a previous run.
  for (char** env = environ; *env != nullptr; ++env) {
    const std::string entry(*env);
    if (entry.rfind("ENCORE_", 0) != 0) continue;
    const size_t eq_pos = entry.find('=');
    if (eq_pos == std::string::npos) continue;
    unsetenv(entry.substr(0, eq_pos).c_str());
  }

  for (const auto& item :
       mitigations_.GetCachedMitigationItems(prefs.use_device_mitigation)) {
    std::string env_var = "ENCORE_" + item;
    std::transform(env_var.begin(), env_var.end(), env_var.begin(),
                   [](unsigned char c) {
                     if (!std::isalnum(c) && c != '_') return '_';
                     return static_cast<char>(std::toupper(c));
                   });
    setenv(env_var.c_str(), "1", 1);
    LOGD_TAG("ProfileApplier", "Set mitigation env var: {}", env_var);
  }

  const auto cpu_governor = config_.GetCpuGovernor();
  setenv("ENCORE_BALANCED_CPUGOV", cpu_governor.balance.c_str(), 1);
  setenv("ENCORE_POWERSAVE_CPUGOV", cpu_governor.powersave.c_str(), 1);
}

void ProfileApplier::RunPerfCommon() const {
  WriteToFile(kProfileModeFile, 0, "\n");  // 0 = initializing

  if (config_.GetPreferences().disable_tweaks) {
    LOGI_TAG("ProfileApplier",
             "Tweaks are disabled in config, skipping perfcommon");
    return;
  }

  SetProfilerEnv();
  if (Systemv("%s/bin/encore_profiler perfcommon", kModulePath)) {
    LOGE("Unable to execute profiler changes to perfcommon");
  }
}

void ProfileApplier::Apply(const Profile& profile) const {
  WriteToFile(kProfileModeFile, static_cast<int>(profile.mode), "\n");

  if (!profile.tweaks_enabled) {
    LOGI_TAG("ProfileApplier",
             "Tweaks are disabled in config, skipping profile {}",
             static_cast<int>(profile.mode));
    return;
  }

  const char* arg = "balance";
  switch (profile.mode) {
    case Mode::kPerformance:
      arg = profile.lite ? "performance_lite" : "performance";
      break;
    case Mode::kBalance:
      arg = "balance";
      break;
    case Mode::kPowersave:
      arg = "powersave";
      break;
  }

  SetProfilerEnv();
  if (Systemv("%s/bin/encore_profiler %s", kModulePath, arg) != 0) {
    LOGE_TAG("ProfileApplier", "Unable to execute profiler changes to {}", arg);
  }
}

}  // namespace encore
