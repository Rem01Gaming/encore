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

#include <algorithm>

#include "Profile.hpp"

namespace {

Mode mode_for(Preset preset) {
    switch (preset) {
        case Preset::Performance: return Mode::Performance;
        case Preset::Balance: return Mode::Balance;
        case Preset::Powersave: return Mode::Powersave;
    }
    return Mode::Balance;
}

} // namespace

Profile resolve_profile(const std::vector<EncoreGameList> &games, const Policy &policy) {
    Profile out;
    out.tweaks_enabled = policy.tweaks_enabled;

    if (games.empty() || !policy.screen_awake) {
        out.mode = policy.battery_saver ? Mode::Powersave : Mode::Balance;
        return out;
    }

    Preset preset = Preset::Powersave;
    bool all_lite = true;
    bool any_dnd = false;

    for (const auto &game: games) {
        preset = std::max(preset, game.preset);
        all_lite = all_lite && game.lite_mode;
        any_dnd = any_dnd || game.enable_dnd;
    }

    out.mode = mode_for(preset);
    out.dnd = any_dnd;
    out.lite = out.mode == Mode::Performance && (all_lite || policy.enforce_lite_mode);
    return out;
}
