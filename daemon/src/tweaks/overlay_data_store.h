/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef ENCORE_TWEAKS_OVERLAY_DATA_STORE_H_
#define ENCORE_TWEAKS_OVERLAY_DATA_STORE_H_

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tweaks/overlay_layout.h"

namespace encore {

class OverlayDataStore {
 public:
  static std::string GetOverlayJson();
  static std::vector<OverlayRow> CollectRows();

 private:
  static std::optional<long long> ReadInt(const std::string& path);
  static std::optional<long long> ReadBatteryCurrentMa();
  static std::optional<int> ReadBatteryLevelPct();
  static std::optional<std::pair<long long, int>> ReadAdreno();
  // Hottest SoC die sensor (cpu-*, cpuss-*, gpuss-*) in °C.
  static std::optional<int> ReadSocTempC();
  // Battery temperature in °C (thermal zone "battery", else power_supply).
  static std::optional<int> ReadBatteryTempC();
};

}  // namespace encore

#endif  // ENCORE_TWEAKS_OVERLAY_DATA_STORE_H_
