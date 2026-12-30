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

#ifndef ENCORE_APP_PROFILE_CONTROLLER_H_
#define ENCORE_APP_PROFILE_CONTROLLER_H_

#include <sys/types.h>

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/profile.h"
#include "data/config_store.h"
#include "data/game_registry.h"

namespace encore {

class ProfileController {
 public:
  using Clock = std::function<std::chrono::steady_clock::time_point()>;

  class Delegate {
   public:
    virtual ~Delegate() = default;

    virtual void ApplyProfile(const Profile& profile) = 0;

    virtual bool IsDoNotDisturbEnabled() = 0;
    virtual void SetDoNotDisturb(bool enabled) = 0;

    virtual void ShowBoostToast(const std::string& package) = 0;

    // The game process to collect FAS data from, or zero for none.
    virtual void SetFasTarget(pid_t, const std::string&) {}
  };

  ProfileController(const GameRegistry* games, const ConfigStore* config,
                    Delegate* delegate, Clock clock = &DefaultClock);

  ProfileController(const ProfileController&) = delete;
  ProfileController& operator=(const ProfileController&) = delete;

  void Initialize(bool battery_saver);

  void Reevaluate();

  void OnForegroundChanged(pid_t pid, uid_t uid, const std::string& package,
                           bool foreground);
  void OnProcessDied(pid_t pid);
  void OnScreenChanged(bool interactive);
  void OnBatterySaverChanged(bool battery_saver);

  struct Status {
    std::string mode = "balance";
    bool lite = false;
    bool tweaks_enabled = true;
    bool dnd_active = false;
    std::vector<std::string> foreground_packages;
  };
  Status GetStatus() const;
  std::string GetStatusJson() const;

 private:
  struct Session {
    pid_t pid;
    uid_t uid;
    std::string package;
  };

  static std::chrono::steady_clock::time_point DefaultClock();

  void EvaluateLocked();
  bool ShouldToastLocked(pid_t pid, const std::string& package);

  const GameRegistry* const games_;
  const ConfigStore* const config_;
  Delegate* const delegate_;
  const Clock clock_;

  mutable std::mutex mutex_;
  bool ready_ = false;

  std::vector<Session> foreground_;
  bool screen_awake_ = true;
  bool battery_saver_ = false;

  std::optional<Profile> applied_;
  bool dnd_active_ = false;
  bool prev_dnd_ = false;

  std::unordered_set<pid_t> boost_handled_pids_;
  std::unordered_map<std::string, std::chrono::steady_clock::time_point>
      last_toast_;
};

}  // namespace encore

#endif  // ENCORE_APP_PROFILE_CONTROLLER_H_
