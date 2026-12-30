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

#ifndef ENCORE_DATA_CONFIG_STORE_H_
#define ENCORE_DATA_CONFIG_STORE_H_

#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <rapidjson/document.h>

#include "util/log.h"
#include "util/paths.h"

namespace encore {

class ConfigStore {
 public:
  struct Preferences {
    bool enforce_lite_mode = false;
    bool use_device_mitigation = false;
    bool disable_tweaks = false;
    int log_level = 4;
    bool fas_verbose_data_collection = false;
    int fas_verbose_data_retention_days = 4;
  };

  struct CpuGovernor {
    std::string balance;
    std::string powersave;
  };

  struct ConfigData {
    Preferences preferences;
    CpuGovernor cpu_governor;
  };

  bool LoadConfig(const std::string& config_path = kConfigFile);
  bool SaveConfig(const std::string& config_path = kConfigFile);

  ConfigData GetConfig() const;
  Preferences GetPreferences() const;
  CpuGovernor GetCpuGovernor() const;

  void SetPreferences(const Preferences& prefs);
  void SetCpuGovernor(const CpuGovernor& governor);
  std::string GetConfigPath() const;
  bool Reload();

  ConfigStore() = default;
  ConfigStore(const ConfigStore&) = delete;
  ConfigStore& operator=(const ConfigStore&) = delete;

 private:
  std::string ReadDefaultCpuGovernor() const;
  bool Load(const std::string& config_path, bool reset_if_invalid);
  bool CreateDefaultConfig();
  bool ParseConfig(const rapidjson::Document& doc);

  std::mutex load_mutex_;  // Held for a whole load
  mutable std::mutex mutex_;
  ConfigData config_;
  std::string config_path_ = kConfigFile;
};

}  // namespace encore

#endif  // ENCORE_DATA_CONFIG_STORE_H_
