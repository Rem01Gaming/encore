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

#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <sys/types.h>

#include <Profile.hpp>

/**
 * @brief Tracks which apps are in the foreground and keeps the applied profile in sync.
 */
class ProfileController {
public:
    /**
     * @brief Seeds the initial system state and starts accepting events.
     */
    void initialize(bool battery_saver);

    /**
     * @brief Recompute and apply the profile.
     */
    void reevaluate();

    /**
     * @param package Package name of @p uid. Only read when @p foreground is true.
     */
    void on_foreground_changed(pid_t pid, uid_t uid, const std::string &package, bool foreground);
    void on_process_died(pid_t pid);
    void on_screen_changed(bool interactive);
    void on_battery_saver_changed(bool battery_saver);

private:
    struct Session {
        pid_t pid;
        uid_t uid;
        std::string package;
    };

    void evaluate_locked();
    bool should_toast_locked(pid_t pid, const std::string &package);

    std::mutex mutex_;
    bool ready_ = false;

    // Inputs
    std::vector<Session> foreground_; ///< every process with foreground activities, games or not
    bool screen_awake_ = true;
    bool battery_saver_ = false;

    // Applied state
    std::optional<Profile> applied_;
    bool dnd_active_ = false; ///< true while we are overriding the user's DND setting
    bool prev_dnd_ = false;   ///< the user's own DND state, restored when we stop overriding

    // Boost toast bookkeeping
    std::unordered_set<pid_t> boost_handled_pids_; ///< processes that already had their one toast chance
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> last_toast_; ///< per package
};

extern ProfileController g_controller;
