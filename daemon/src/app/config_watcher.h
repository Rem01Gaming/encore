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

#ifndef ENCORE_APP_CONFIG_WATCHER_H_
#define ENCORE_APP_CONFIG_WATCHER_H_

#include <functional>
#include <string>

#include "app/profile_controller.h"
#include "data/config_store.h"
#include "data/game_registry.h"
#include "platform/inotify/inotify_watcher.h"
#include "tweaks/device_mitigation_store.h"

namespace encore {

class ConfigWatcher {
 public:
  ConfigWatcher(GameRegistry* games, ConfigStore* config,
                DeviceMitigationStore* mitigations,
                ProfileController* controller,
                std::function<void()> on_module_update);

  ConfigWatcher(const ConfigWatcher&) = delete;
  ConfigWatcher& operator=(const ConfigWatcher&) = delete;

  bool Start();

 private:
  enum class Target {
    kGamelist,
    kConfig,
    kDeviceMitigation,
    kModuleUpdate,
  };

  void OnEvent(const inotify_event* event, const std::string& path,
               Target target);
  void OnGamelistModified(const std::string& path);
  void OnConfigModified(const std::string& path);
  void OnDeviceMitigationModified(const std::string& path);
  void OnModuleUpdateCreated();

  InotifyWatcher::WatchReference MakeReference(const char* path, Target target);

  GameRegistry* const games_;
  ConfigStore* const config_;
  DeviceMitigationStore* const mitigations_;
  ProfileController* const controller_;
  const std::function<void()> on_module_update_;

  InotifyWatcher watcher_;
};

}  // namespace encore

#endif  // ENCORE_APP_CONFIG_WATCHER_H_
