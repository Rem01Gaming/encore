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

#include "ProfileController.hpp"

#include <algorithm>

#include "EncoreBridge.hpp"
#include "BinderMonitor.hpp"
#include "EncoreConfigStore.hpp"
#include "Profiler.hpp"

#include <EncoreLog.hpp>
#include <EncoreUtility.hpp>
#include <GameRegistry.hpp>

ProfileController g_controller;

namespace {

// Minimum time between two boost toasts for the same package.
constexpr auto kBoostToastCooldown = std::chrono::seconds(60);

const char *mode_name(Mode mode) {
    switch (mode) {
        case Mode::Performance: return "performance";
        case Mode::Balance: return "balance";
        case Mode::Powersave: return "powersave";
    }
    return "unknown";
}

bool same_tweaks(const Profile &a, const Profile &b) {
    return a.mode == b.mode && a.lite == b.lite && a.tweaks_enabled == b.tweaks_enabled;
}

void show_boost_toast(const std::string &package) {
    EncoreBridge::get().call("TOAST", "SHORT Boosting " + package);
}

} // namespace

void ProfileController::initialize(bool battery_saver) {
    std::lock_guard<std::mutex> lk(mutex_);
    screen_awake_ = true;
    battery_saver_ = battery_saver;
    prev_dnd_ = BinderMonitor::get().getZenMode() != 0;
    ready_ = true;
}

void ProfileController::reevaluate() {
    std::lock_guard<std::mutex> lk(mutex_);
    evaluate_locked();
}

void ProfileController::on_foreground_changed(pid_t pid, uid_t uid, const std::string &package, bool foreground) {
    bool boost_toast = false;

    {
        std::lock_guard<std::mutex> lk(mutex_);
        LOGT("on_foreground_changed: pid={}, uid={}, pkg={}, foreground={}", pid, uid, package, foreground);

        const auto removed = std::erase_if(foreground_, [pid](const Session &s) { return s.pid == pid; });

        if (foreground) {
            if (package.empty()) return;
            foreground_.push_back({pid, uid, package});
        } else if (removed == 0) {
            return; // background event for a process we never tracked
        }

        evaluate_locked();

        if (foreground && applied_ && applied_->mode == Mode::Performance && applied_->tweaks_enabled &&
            game_registry.is_game_registered(package)) {
            boost_toast = should_toast_locked(pid, package);
        }
    }

    // Outside the lock: the bridge call is a round trip to SystemUI.
    if (boost_toast) show_boost_toast(package);
}

bool ProfileController::should_toast_locked(pid_t pid, const std::string &package) {
    // One toast chance per process: re-entering an app that is still running stays silent.
    if (!boost_handled_pids_.insert(pid).second) return false;

    // Opening and closing an app over and over starts new processes, so also rate limit per package.
    const auto now = std::chrono::steady_clock::now();
    const auto [it, inserted] = last_toast_.try_emplace(package, now);
    if (!inserted) {
        if (now - it->second < kBoostToastCooldown) return false;
        it->second = now;
    }

    return true;
}

void ProfileController::on_process_died(pid_t pid) {
    std::lock_guard<std::mutex> lk(mutex_);
    boost_handled_pids_.erase(pid);
    const auto removed = std::erase_if(foreground_, [pid](const Session &s) { return s.pid == pid; });
    if (removed == 0) return;
    LOGT("on_process_died: pid={}", pid);
    evaluate_locked();
}

void ProfileController::on_screen_changed(bool interactive) {
    std::lock_guard<std::mutex> lk(mutex_);
    LOGT("on_screen_changed: interactive={}", interactive);
    screen_awake_ = interactive;
    evaluate_locked();
}

void ProfileController::on_battery_saver_changed(bool battery_saver) {
    std::lock_guard<std::mutex> lk(mutex_);
    LOGT("on_battery_saver_changed: {}", battery_saver);
    battery_saver_ = battery_saver;
    evaluate_locked();
}

void ProfileController::evaluate_locked() {
    if (!ready_) return;

    // Remember the user's own DND state for as long as we are not overriding it
    if (!dnd_active_) {
        prev_dnd_ = BinderMonitor::get().getZenMode() != 0;
    }

    // Settings are looked up now (not when the app came to foreground), so edits to
    // gamelist.json take effect on apps that are already running.
    std::vector<EncoreGameList> games;
    for (const auto &session: foreground_) {
        if (auto game = game_registry.find_game(session.package)) {
            games.push_back(std::move(*game));
        }
    }

    const auto prefs = config_store.get_preferences();
    const Policy policy{
            .screen_awake = screen_awake_,
            .battery_saver = battery_saver_,
            .enforce_lite_mode = prefs.enforce_lite_mode,
            .tweaks_enabled = !prefs.disable_tweaks,
    };
    const Profile next = resolve_profile(games, policy);

    if (!applied_ || !same_tweaks(*applied_, next)) {
        LOGI("Applying {} profile{} ({} foreground game(s))", mode_name(next.mode),
             next.lite ? " (lite)" : "", games.size());
        apply_profile(next);
    }
    applied_ = next;

    if (next.dnd && !dnd_active_) {
        dnd_active_ = true;
        set_do_not_disturb(true);
    } else if (!next.dnd && dnd_active_) {
        dnd_active_ = false;
        set_do_not_disturb(prev_dnd_);
    }
}
