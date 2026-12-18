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
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

struct AIBinder;
struct AIBinder_DeathRecipient;

namespace encore {

/**
 * @brief Hosts IEncoreDaemon (see
 * common/aidl/.../IEncoreDaemon.aidl) as a named Binder service, so the
 * Zygisk-side module (running inside SystemUI) can call into the daemon.
 *
 * This replaces EncoreBridge entirely, in both directions:
 *  - Daemon-satisfiable calls (status, config reload) are plain two-way
 *    transactions on this service, Zygisk as client, same as before.
 *  - Calls that need SystemUI's own context (toasts, resolving framework
 *    transaction codes via reflection) are now served by a callback object
 *    (IEncoreZygiskCallback) that Zygisk constructs locally and hands to
 *    this service via registerZygiskCallback(), piggybacking on the
 *    connection Zygisk already has as our client. This avoids SystemUI ever
 *    needing to register its own named Binder service (which stock sepolicy
 *    generally won't allow for an ordinary priv-app domain), the same way
 *    binder_monitor.cc already hands *its* callback objects (IProcessObserver
 *    etc.) to system_server as call parameters rather than named services.
 *
 * Singleton, matching BinderMonitor/EncoreBridge's existing style, because
 * binder_monitor.cc's RunResolver() needs to call WaitForZygiskCallback() /
 * Resolve() before Daemon's other members (which used to own this) exist.
 *
 * Caller identity is checked per-transaction against AIBinder_getCallingUid;
 * only uid 0 (root), AID_SYSTEM (1000) and the uid of com.android.systemui
 * (an application uid, resolved by stat on its data directory) are accepted.
 * This mirrors the sepolicy rule that only lets SystemUI's domain `find` the
 * service in the first place; the uid check is defense in depth in case the
 * service name ever leaks to a broader sepolicy
 * grant.
 */
class DaemonService {
 public:
  struct Callbacks {
    // Returns the JSON produced by ProfileController::GetStatusJson().
    std::function<std::string()> get_status_json;
    // Returns ConfigStore::Reload()'s result.
    std::function<bool()> reload_config;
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
  AIBinder* callback_ = nullptr;  // strong ref, owned; null if unregistered
  AIBinder_DeathRecipient* callback_death_recipient_ = nullptr;

  static void OnCallbackDied(void* cookie);
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_BINDER_DAEMON_SERVICE_H_
