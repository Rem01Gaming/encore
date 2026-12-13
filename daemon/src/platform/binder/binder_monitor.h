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

#ifndef ENCORE_PLATFORM_BINDER_BINDER_MONITOR_H_
#define ENCORE_PLATFORM_BINDER_BINDER_MONITOR_H_

#include <cstdint>
#include <functional>
#include <string>

namespace encore {

struct ProcessObserverCallbacks {
  std::function<void(int32_t pid, int32_t uid, bool foreground)>
      on_foreground_activities_changed;
  std::function<void(int32_t pid, int32_t uid, int32_t service_types)>
      on_foreground_services_changed;
  std::function<void(int32_t pid, int32_t uid)> on_process_died;
  std::function<void(int32_t pid, int32_t process_uid, int32_t package_uid,
                     const std::string& package_name,
                     const std::string& process_name)>
      on_process_started;
};

using DisplayStateCallback = std::function<void(bool is_interactive)>;
using PowerSaveCallback = std::function<void(bool is_power_save)>;

class BinderMonitor {
 public:
  static BinderMonitor& Get();
  BinderMonitor(const BinderMonitor&) = delete;
  BinderMonitor& operator=(const BinderMonitor&) = delete;
  ~BinderMonitor();

  bool Initialize();
  void SetProcessObserverCallbacks(ProcessObserverCallbacks callbacks);
  void SetDisplayStateCallback(DisplayStateCallback callback);
  void SetPowerSaveCallback(PowerSaveCallback callback);
  bool IsPowerSave();
  int32_t GetZenMode();
  std::string GetPackageNameForUid(int32_t uid);
  void JoinThreadPool();

 private:
  BinderMonitor() = default;
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_BINDER_BINDER_MONITOR_H_
