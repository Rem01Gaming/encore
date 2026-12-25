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

#ifndef ENCORE_PLATFORM_BINDER_DAEMON_SERVICE_H_
#define ENCORE_PLATFORM_BINDER_DAEMON_SERVICE_H_

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

struct AIBinder;
struct AIBinder_DeathRecipient;

namespace encore {

class DaemonService {
 public:
  struct Callbacks {
    std::function<std::string()> get_status_json;
    std::function<bool()> reload_config;
    std::function<std::string()> get_overlay_data;
    std::function<void(bool)> on_power_save_changed;
  };

  static DaemonService& Get();

  DaemonService(const DaemonService&) = delete;
  DaemonService& operator=(const DaemonService&) = delete;

  void SetCallbacks(Callbacks callbacks);

  bool Start();

  bool WaitForZygiskCallback(std::chrono::milliseconds timeout);

  std::optional<std::string> Resolve(std::string_view query);

  std::optional<std::string> GetSettingValue(std::string_view table,
                                             std::string_view key);

  bool SetSettingValue(std::string_view table, std::string_view key,
                        std::string_view value);

  bool ShowToast(int duration, std::string_view message);

  const Callbacks& callbacks() const { return callbacks_; }

  bool SetZygiskCallback(AIBinder* callback);

 private:
  DaemonService() = default;
  ~DaemonService();

  Callbacks callbacks_;
  AIBinder* binder_ = nullptr;

  std::mutex callback_mutex_;
  std::condition_variable callback_cv_;
  AIBinder* callback_ = nullptr;
  AIBinder_DeathRecipient* callback_death_recipient_ = nullptr;
  uintptr_t callback_generation_ = 0;

  static void* CookieFor(uintptr_t generation);

  static void OnCallbackDied(void* cookie);
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_BINDER_DAEMON_SERVICE_H_
