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

#include "app/config_watcher.h"

#include <unistd.h>

#include <stdexcept>
#include <utility>

#include "platform/system/system_util.h"
#include "util/log.h"
#include "util/paths.h"

namespace encore {

ConfigWatcher::ConfigWatcher(GameRegistry* games, ConfigStore* config,
                             DeviceMitigationStore* mitigations,
                             ProfileController* controller,
                             std::function<void()> on_module_update)
    : games_(games),
      config_(config),
      mitigations_(mitigations),
      controller_(controller),
      on_module_update_(std::move(on_module_update)) {}

InotifyWatcher::WatchReference ConfigWatcher::MakeReference(const char* path,
                                                            Target target) {
  return {
      .path = path,
      .callback_func = [this, target](const inotify_event* event,
                                      const std::string& p, int,
                                      void*) { OnEvent(event, p, target); },
      .context = static_cast<int>(target),
      .additional_data = nullptr,
  };
}

bool ConfigWatcher::Start() {
  try {
    if (!watcher_.AddFile(MakeReference(kGamelistFile, Target::kGamelist))) {
      LOGE_TAG("InotifyWatcher", "Failed to add gamelist watch");
      return false;
    }
    if (!watcher_.AddFile(MakeReference(kConfigFile, Target::kConfig))) {
      LOGE_TAG("InotifyWatcher", "Failed to add config watch");
      return false;
    }
    if (!watcher_.AddFile(
            MakeReference(kDeviceMitigationFile, Target::kDeviceMitigation))) {
      LOGE_TAG("InotifyWatcher", "Failed to add device mitigation watch");
      return false;
    }
    if (!watcher_.AddDirectory(
            MakeReference(kModulePath, Target::kModuleUpdate))) {
      LOGE_TAG("InotifyWatcher", "Failed to add module update watch");
      return false;
    }

    if (!config_->LoadConfig()) {
      LOGE_TAG("EncoreConfig", "Failed to load config file");
      return false;
    }

    logging::SetLevel(config_->GetPreferences().log_level);
    games_->LoadFromJson(kGamelistFile);
    mitigations_->LoadConfig();

    watcher_.Start();
    if (access(kModuleUpdateFile, F_OK) == 0) OnModuleUpdateCreated();
    return true;
  } catch (const std::runtime_error& e) {
    LOGE_TAG("InotifyWatcher", "{}", e.what());
    return false;
  }
}

void ConfigWatcher::OnEvent(const inotify_event* event, const std::string& path,
                            Target target) {
  if (event->mask & (IN_CLOSE_WRITE | IN_MOVED_TO)) {
    switch (target) {
      case Target::kGamelist:
        OnGamelistModified(path);
        break;
      case Target::kConfig:
        OnConfigModified(path);
        break;
      case Target::kDeviceMitigation:
        OnDeviceMitigationModified(path);
        break;
      case Target::kModuleUpdate:
        break;
    }
  }

  if ((event->mask & IN_CREATE) && target == Target::kModuleUpdate &&
      std::string(event->name) == "update") {
    OnModuleUpdateCreated();
  }
}

void ConfigWatcher::OnGamelistModified(const std::string& path) {
  LOGD_TAG("ConfigWatcher", "Gamelist modified");
  if (games_->LoadFromJson(path)) controller_->Reevaluate();
}

void ConfigWatcher::OnConfigModified(const std::string& path) {
  LOGD_TAG("ConfigWatcher", "Config modified");
  if (!config_->Reload()) {
    LOGW_TAG("ConfigWatcher", "Failed to reload config from {}", path);
    return;
  }
  logging::SetLevel(config_->GetPreferences().log_level);
  controller_->Reevaluate();
}

void ConfigWatcher::OnDeviceMitigationModified(const std::string& path) {
  LOGD_TAG("ConfigWatcher", "Device mitigation modified");
  mitigations_->LoadConfig(path);
}

void ConfigWatcher::OnModuleUpdateCreated() {
  LOGI_TAG("ConfigWatcher",
           "Module update file detected, signaling daemon to stop");
  Notify("Please reboot your device to complete module update.");
  on_module_update_();
}

}  // namespace encore
