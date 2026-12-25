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

#ifndef ENCORE_CORE_PROFILE_H_
#define ENCORE_CORE_PROFILE_H_

#include <cstdint>
#include <vector>

#include "core/game_entry.h"

namespace encore {

enum class Mode : uint8_t {
  kPerformance = 1,
  kBalance = 2,
  kPowersave = 3,
};

struct Profile {
  Mode mode = Mode::kBalance;
  bool lite = false;
  bool dnd = false;
  bool tweaks_enabled = true;

  bool operator==(const Profile&) const = default;
};

struct Policy {
  bool screen_awake = true;
  bool battery_saver = false;
  bool enforce_lite_mode = false;
  bool tweaks_enabled = true;
};

[[nodiscard]] Profile ResolveProfile(const std::vector<GameEntry>& games,
                                     const Policy& policy);

}  // namespace encore

#endif  // ENCORE_CORE_PROFILE_H_
