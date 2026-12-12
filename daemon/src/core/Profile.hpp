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

#include <cstdint>
#include <vector>

#include <Encore.hpp>

/**
 * Pure profile-selection logic. Nothing in here touches Android, Binder, the
 * filesystem or global state, so it can be unit tested on the host.
 */

/**
 * @brief Profile the device should be running.
 *
 * The numeric values are written to `current_profile` and read by the WebUI
 * (0 is reserved for "initializing", which is written by run_perfcommon()).
 */
enum class Mode : uint8_t {
    Performance = 1,
    Balance = 2,
    Powersave = 3,
};

struct Profile {
    Mode mode = Mode::Balance;
    bool lite = false;          ///< Only meaningful when mode == Performance.
    bool dnd = false;           ///< Do-not-disturb requested by a foreground game.
    bool tweaks_enabled = true; ///< false = "disable tweaks" preference is on.

    bool operator==(const Profile &) const = default;
};

/** @brief Inputs that are not per-game. */
struct Policy {
    bool screen_awake = true;
    bool battery_saver = false;
    bool enforce_lite_mode = false;
    bool tweaks_enabled = true;
};

/**
 * @brief Decide the profile from the settings of every game currently in the foreground.
 *
 * - No foreground game, or the screen is off: powersave while battery saver is on, balance otherwise.
 * - Otherwise the games' settings are merged so that the "higher" setting wins:
 *   highest preset, lite_mode only if every game asks for it, enable_dnd if any game asks for it.
 * - Lite mode only applies to the performance preset.
 */
[[nodiscard]] Profile resolve_profile(const std::vector<EncoreGameList> &foreground_games, const Policy &policy);
