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

#ifndef ENCORE_CORE_GAME_ENTRY_H_
#define ENCORE_CORE_GAME_ENTRY_H_

#include <cstdint>
#include <string>
#include <string_view>

namespace encore {

enum class Preset : uint8_t {
  kPowersave,
  kBalance,
  kPerformance,
};

inline const char* PresetToString(Preset preset) {
  switch (preset) {
    case Preset::kPowersave:
      return "powersave";
    case Preset::kBalance:
      return "balance";
    case Preset::kPerformance:
      return "performance";
  }
  return "performance";
}

inline bool PresetFromString(std::string_view name, Preset* out) {
  if (name == "powersave") {
    *out = Preset::kPowersave;
  } else if (name == "balance") {
    *out = Preset::kBalance;
  } else if (name == "performance") {
    *out = Preset::kPerformance;
  } else {
    return false;
  }
  return true;
}

struct GameEntry {
  std::string package_name;
  Preset preset = Preset::kPerformance;
  bool lite_mode = false;
  bool enable_dnd = false;
};

}  // namespace encore

#endif  // ENCORE_CORE_GAME_ENTRY_H_
