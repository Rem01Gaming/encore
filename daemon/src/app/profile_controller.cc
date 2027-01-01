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

#include "app/profile_controller.h"

#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <utility>

#include "util/log.h"

namespace encore {
namespace {

// Minimum time between two boost toasts for the same package.
constexpr auto kBoostToastCooldown = std::chrono::seconds(60);

const char* ModeName(Mode mode) {
  switch (mode) {
    case Mode::kPerformance:
      return "performance";
    case Mode::kBalance:
      return "balance";
    case Mode::kPowersave:
      return "powersave";
  }
  return "unknown";
}

bool SameTweaks(const Profile& a, const Profile& b) {
  return a.mode == b.mode && a.lite == b.lite &&
         a.tweaks_enabled == b.tweaks_enabled;
}

}  // namespace

ProfileController::ProfileController(const GameRegistry* games,
                                     const ConfigStore* config,
                                     Delegate* delegate, Clock clock)
    : games_(games),
      config_(config),
      delegate_(delegate),
      clock_(std::move(clock)) {}

std::chrono::steady_clock::time_point ProfileController::DefaultClock() {
  return std::chrono::steady_clock::now();
}

void ProfileController::Initialize(bool battery_saver) {
  std::lock_guard<std::mutex> lock(mutex_);
  battery_saver_ = battery_saver;
  prev_dnd_ = delegate_->IsDoNotDisturbEnabled();
  ready_ = true;
}

void ProfileController::Reevaluate() {
  std::lock_guard<std::mutex> lock(mutex_);
  EvaluateLocked();
}

void ProfileController::OnForegroundChanged(pid_t pid, uid_t uid,
                                            const std::string& package,
                                            bool foreground) {
  bool boost_toast = false;

  {
    std::lock_guard<std::mutex> lock(mutex_);
    LOGT("OnForegroundChanged: pid={}, uid={}, pkg={}, foreground={}", pid, uid,
         package, foreground);

    const auto removed = std::erase_if(
        foreground_, [pid](const Session& s) { return s.pid == pid; });

    if (foreground) {
      if (package.empty()) return;
      foreground_.push_back({pid, uid, package});
    } else if (removed == 0) {
      return;
    }

    EvaluateLocked();

    if (foreground && applied_ && applied_->mode == Mode::kPerformance &&
        applied_->tweaks_enabled && games_->IsGameRegistered(package)) {
      boost_toast = ShouldToastLocked(pid, package);
    }
  }

  if (boost_toast) delegate_->ShowBoostToast(package);
}

bool ProfileController::ShouldToastLocked(pid_t pid,
                                          const std::string& package) {
  if (!boost_handled_pids_.insert(pid).second) return false;

  const auto now = clock_();
  const auto [it, inserted] = last_toast_.try_emplace(package, now);
  if (!inserted) {
    if (now - it->second < kBoostToastCooldown) return false;
    it->second = now;
  }
  return true;
}

void ProfileController::OnProcessDied(pid_t pid) {
  std::lock_guard<std::mutex> lock(mutex_);
  boost_handled_pids_.erase(pid);
  const auto removed = std::erase_if(
      foreground_, [pid](const Session& s) { return s.pid == pid; });
  if (removed == 0) return;
  LOGT("OnProcessDied: pid={}", pid);
  EvaluateLocked();
}

void ProfileController::OnScreenChanged(bool interactive) {
  std::lock_guard<std::mutex> lock(mutex_);
  LOGT("OnScreenChanged: interactive={}", interactive);
  screen_awake_ = interactive;
  EvaluateLocked();
}

void ProfileController::OnBatterySaverChanged(bool battery_saver) {
  std::lock_guard<std::mutex> lock(mutex_);
  LOGT("OnBatterySaverChanged: {}", battery_saver);
  battery_saver_ = battery_saver;
  EvaluateLocked();
}

ProfileController::Status ProfileController::GetStatus() const {
  std::lock_guard<std::mutex> lock(mutex_);
  Status status;
  if (applied_) {
    status.mode = ModeName(applied_->mode);
    status.lite = applied_->lite;
    status.tweaks_enabled = applied_->tweaks_enabled;
  }
  status.dnd_active = dnd_active_;
  status.foreground_packages.reserve(foreground_.size());
  for (const Session& session : foreground_) {
    status.foreground_packages.push_back(session.package);
  }
  return status;
}

std::string ProfileController::GetStatusJson() const {
  const Status status = GetStatus();

  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  writer.StartObject();
  writer.Key("mode");
  writer.String(status.mode.c_str());
  writer.Key("lite");
  writer.Bool(status.lite);
  writer.Key("tweaksEnabled");
  writer.Bool(status.tweaks_enabled);
  writer.Key("dndActive");
  writer.Bool(status.dnd_active);
  writer.Key("foregroundPackages");
  writer.StartArray();
  for (const std::string& package : status.foreground_packages) {
    writer.String(package.c_str());
  }
  writer.EndArray();
  writer.EndObject();
  return buffer.GetString();
}

void ProfileController::EvaluateLocked() {
  if (!ready_) return;

  if (!dnd_active_) {
    prev_dnd_ = delegate_->IsDoNotDisturbEnabled();
  }

  std::vector<GameEntry> games;
  for (const Session& session : foreground_) {
    if (auto game = games_->FindGame(session.package)) {
      games.push_back(std::move(*game));
    }
  }

  const auto prefs = config_->GetPreferences();
  const Policy policy{
      .screen_awake = screen_awake_,
      .battery_saver = battery_saver_,
      .enforce_lite_mode = prefs.enforce_lite_mode,
      .tweaks_enabled = !prefs.disable_tweaks,
  };
  const Profile next = ResolveProfile(games, policy);

  if (!applied_ || !SameTweaks(*applied_, next)) {
    LOGI("Applying {} profile{} ({} foreground game(s))", ModeName(next.mode),
         next.lite ? " (lite)" : "", games.size());
    delegate_->ApplyProfile(next);
  }
  applied_ = next;

  // The most recently foregrounded game, while it can be seen.
  pid_t fas_target = 0;
  std::string fas_package;
  if (screen_awake_) {
    for (auto it = foreground_.rbegin(); it != foreground_.rend(); ++it) {
      if (games_->IsGameRegistered(it->package)) {
        fas_target = it->pid;
        fas_package = it->package;
        break;
      }
    }
  }
  delegate_->SetFasTarget(
      fas_target, fas_package,
      fas_target != 0 && prefs.fas_verbose_data_collection);

  if (next.dnd && !dnd_active_) {
    dnd_active_ = true;
    delegate_->SetDoNotDisturb(true);
  } else if (!next.dnd && dnd_active_) {
    dnd_active_ = false;
    delegate_->SetDoNotDisturb(prev_dnd_);
  }
}

}  // namespace encore
