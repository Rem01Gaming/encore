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

#include "data/config_store.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

namespace encore {

bool ConfigStore::LoadConfig(const std::string& config_path) {
  return Load(config_path, /*reset_if_invalid=*/true);
}

bool ConfigStore::Load(const std::string& config_path, bool reset_if_invalid) {
  std::lock_guard<std::mutex> load_lock(load_mutex_);
  {
    std::lock_guard<std::mutex> lock(mutex_);
    config_path_ = config_path;
  }

  FILE* fp = fopen(config_path.c_str(), "rb");
  if (!fp) {
    LOGW_TAG("ConfigStore", "Config file not found, creating default: {}",
             config_path);
    return CreateDefaultConfig();
  }

  char read_buffer[65536];
  rapidjson::FileReadStream is(fp, read_buffer, sizeof(read_buffer));

  rapidjson::Document doc;
  doc.ParseStream(is);
  fclose(fp);

  if (doc.HasParseError()) {
    LOGE_TAG("ConfigStore", "Parse error: {} (Offset: {})",
             rapidjson::GetParseError_En(doc.GetParseError()),
             doc.GetErrorOffset());
    return reset_if_invalid && CreateDefaultConfig();
  }

  if (!doc.IsObject()) {
    LOGE_TAG("ConfigStore", "Root is not an object");
    return false;
  }

  return ParseConfig(doc);
}

bool ConfigStore::SaveConfig(const std::string& config_path) {
  std::lock_guard<std::mutex> lock(mutex_);

  rapidjson::Document doc;
  doc.SetObject();
  rapidjson::Document::AllocatorType& allocator = doc.GetAllocator();

  // Serialize preferences
  rapidjson::Value prefs_obj(rapidjson::kObjectType);
  prefs_obj.AddMember("enforce_lite_mode",
                      config_.preferences.enforce_lite_mode, allocator);
  prefs_obj.AddMember("use_device_mitigation",
                      config_.preferences.use_device_mitigation, allocator);
  prefs_obj.AddMember("disable_tweaks", config_.preferences.disable_tweaks,
                      allocator);
  prefs_obj.AddMember("log_level", config_.preferences.log_level, allocator);
  prefs_obj.AddMember("fas_verbose_data_collection",
                      config_.preferences.fas_verbose_data_collection,
                      allocator);
  prefs_obj.AddMember("fas_verbose_data_retention_days",
                      config_.preferences.fas_verbose_data_retention_days,
                      allocator);
  doc.AddMember("preferences", prefs_obj, allocator);

  // Serialize CPU governor
  rapidjson::Value cpu_gov_obj(rapidjson::kObjectType);
  cpu_gov_obj.AddMember(
      "balance",
      rapidjson::Value(config_.cpu_governor.balance.c_str(), allocator).Move(),
      allocator);
  cpu_gov_obj.AddMember(
      "powersave",
      rapidjson::Value(config_.cpu_governor.powersave.c_str(), allocator)
          .Move(),
      allocator);
  doc.AddMember("cpu_governor", cpu_gov_obj, allocator);

  rapidjson::StringBuffer buffer;
  rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
  writer.SetIndent(' ', 2);
  doc.Accept(writer);

  const std::string temp_path = config_path + ".tmp";
  FILE* fp = fopen(temp_path.c_str(), "wb");
  if (!fp) {
    LOGE_TAG("ConfigStore", "Failed to open config file for writing: {}",
             config_path);
    return false;
  }

  const bool written =
      fwrite(buffer.GetString(), 1, buffer.GetSize(), fp) == buffer.GetSize();
  const bool closed = fclose(fp) == 0;
  if (!written || !closed ||
      std::rename(temp_path.c_str(), config_path.c_str()) != 0) {
    LOGE_TAG("ConfigStore", "Failed to save config file: {}", config_path);
    std::remove(temp_path.c_str());
    return false;
  }

  LOGI_TAG("ConfigStore", "Configuration saved to {}", config_path);
  return true;
}

ConfigStore::ConfigData ConfigStore::GetConfig() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return config_;
}

ConfigStore::Preferences ConfigStore::GetPreferences() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return config_.preferences;
}

ConfigStore::CpuGovernor ConfigStore::GetCpuGovernor() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return config_.cpu_governor;
}

void ConfigStore::SetPreferences(const Preferences& prefs) {
  std::lock_guard<std::mutex> lock(mutex_);
  config_.preferences = prefs;
}

void ConfigStore::SetCpuGovernor(const CpuGovernor& governor) {
  std::lock_guard<std::mutex> lock(mutex_);
  config_.cpu_governor = governor;
}

std::string ConfigStore::GetConfigPath() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return config_path_;
}

bool ConfigStore::Reload() {
  return Load(GetConfigPath(), /*reset_if_invalid=*/false);
}

std::string ConfigStore::ReadDefaultCpuGovernor() const {
  // Fallback governor
  std::string default_governor = "schedutil";

  std::ifstream file(kDefaultCpuGovFile);
  if (!file.is_open()) {
    LOGW_TAG("ConfigStore",
             "Default CPU governor file not found, using fallback: {}",
             default_governor);
  }

  if (std::getline(file, default_governor)) {
    LOGD_TAG("ConfigStore", "Read default CPU governor from file: {}",
             default_governor);
  } else {
    LOGW_TAG("ConfigStore",
             "Default CPU governor file is empty, using fallback: {}",
             default_governor);
  }

  file.close();
  return default_governor;
}

bool ConfigStore::CreateDefaultConfig() {
  std::string default_governor = ReadDefaultCpuGovernor();

  // clang-format off
    ConfigData default_config = ConfigData{
        .preferences = {
            .enforce_lite_mode = false,
            .use_device_mitigation = false,
            .disable_tweaks = false,
            .log_level = 4,
            .fas_verbose_data_collection = false,
            .fas_verbose_data_retention_days = 7
        },
        .cpu_governor = {
            .balance = default_governor,
            .powersave = default_governor
        }
    };
  // clang-format on

  {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = default_config;
  }

  return SaveConfig(config_path_);
}

bool ConfigStore::ParseConfig(const rapidjson::Document& doc) {
  ConfigData new_config;

  // Parse preferences
  if (doc.HasMember("preferences") && doc["preferences"].IsObject()) {
    const rapidjson::Value& prefs = doc["preferences"];

    if (prefs.HasMember("enforce_lite_mode") &&
        prefs["enforce_lite_mode"].IsBool()) {
      new_config.preferences.enforce_lite_mode =
          prefs["enforce_lite_mode"].GetBool();
    }

    if (prefs.HasMember("use_device_mitigation") &&
        prefs["use_device_mitigation"].IsBool()) {
      new_config.preferences.use_device_mitigation =
          prefs["use_device_mitigation"].GetBool();
    }

    if (prefs.HasMember("disable_tweaks") && prefs["disable_tweaks"].IsBool()) {
      new_config.preferences.disable_tweaks = prefs["disable_tweaks"].GetBool();
    }

    if (prefs.HasMember("log_level") && prefs["log_level"].IsInt()) {
      new_config.preferences.log_level = prefs["log_level"].GetInt();
    }

    if (prefs.HasMember("fas_verbose_data_collection") &&
        prefs["fas_verbose_data_collection"].IsBool()) {
      new_config.preferences.fas_verbose_data_collection =
          prefs["fas_verbose_data_collection"].GetBool();
    }

    if (prefs.HasMember("fas_verbose_data_retention_days") &&
        prefs["fas_verbose_data_retention_days"].IsInt()) {
      new_config.preferences.fas_verbose_data_retention_days =
          prefs["fas_verbose_data_retention_days"].GetInt();
    }
  }

  // Parse CPU governor
  if (doc.HasMember("cpu_governor") && doc["cpu_governor"].IsObject()) {
    const rapidjson::Value& gov = doc["cpu_governor"];

    if (gov.HasMember("balance") && gov["balance"].IsString()) {
      new_config.cpu_governor.balance = gov["balance"].GetString();
    }

    if (gov.HasMember("powersave") && gov["powersave"].IsString()) {
      new_config.cpu_governor.powersave = gov["powersave"].GetString();
    }
  }

  {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = new_config;
  }

  LOGI_TAG("ConfigStore", "Configuration loaded from {}", config_path_);
  return true;
}

}  // namespace encore
