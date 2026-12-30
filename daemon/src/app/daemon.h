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

#ifndef ENCORE_APP_DAEMON_H_
#define ENCORE_APP_DAEMON_H_

#include <atomic>
#include <memory>
#include <string>

#include "app/android_delegate.h"
#include "app/config_watcher.h"
#include "app/profile_controller.h"
#include "data/config_store.h"
#include "data/game_registry.h"
#include "platform/binder/daemon_service.h"
#include "tweaks/device_mitigation_store.h"
#include "tweaks/profile_applier.h"

namespace encore {

class Daemon {
 public:
  Daemon();

  Daemon(const Daemon&) = delete;
  Daemon& operator=(const Daemon&) = delete;

  int Run();

 private:
  bool LoadStartupFiles();
  int Fail(const std::string& detail, const std::string& short_message);
  void RunMainLoop();

  void RequestStop();
  void SetModuleDescriptionStatus(const std::string& status);

  GameRegistry games_;
  ConfigStore config_;
  DeviceMitigationStore mitigations_;
  ProfileApplier applier_;
  fas::Collector collector_;
  AndroidDelegate delegate_;
  ProfileController controller_;
  std::unique_ptr<ConfigWatcher> watcher_;
  std::atomic<bool> stop_requested_{false};
};

}  // namespace encore

#endif  // ENCORE_APP_DAEMON_H_
