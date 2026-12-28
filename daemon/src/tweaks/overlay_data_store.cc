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

#include "tweaks/overlay_data_store.h"

#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "platform/cpu/cpu_control.h"
#include "platform/thermal/thermal_monitor.h"
#include "tweaks/overlay_layout.h"
#include "util/log.h"

namespace encore {
namespace {

constexpr char kAdrenoRoot[] = "/sys/class/kgsl/kgsl-3d0";

constexpr const char* kCurrentNowPaths[] = {
    "/sys/class/power_supply/battery/current_now",
    "/sys/class/power_supply/bms/current_now",
};
constexpr const char* kCapacityPaths[] = {
    "/sys/class/power_supply/battery/capacity",
    "/sys/class/power_supply/bms/capacity",
};

std::optional<std::string> ReadTrimmed(const std::string& path) {
  std::ifstream file(path);
  if (!file.is_open()) return std::nullopt;
  std::string line;
  std::getline(file, line);

  const auto first = line.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return std::string();
  const auto last = line.find_last_not_of(" \t\r\n");
  return line.substr(first, last - first + 1);
}

bool IsNumeric(const std::string& s) {
  return !s.empty() && s.find_first_not_of("+-0123456789") == std::string::npos;
}

}  // namespace

std::optional<long long> OverlayDataStore::ReadInt(const std::string& path) {
  const auto raw = ReadTrimmed(path);
  if (!raw || !IsNumeric(*raw)) return std::nullopt;
  return std::strtoll(raw->c_str(), nullptr, 10);
}

std::optional<long long> OverlayDataStore::ReadBatteryCurrentMa() {
  static std::optional<bool> reports_microamps;

  for (const char* path : kCurrentNowPaths) {
    if (auto raw = ReadInt(path)) {
      if (!reports_microamps) {
        reports_microamps = std::llabs(*raw) <= 15000000;
      }
      const long long ma = *reports_microamps ? *raw / 1000 : *raw;
      return std::llabs(ma);
    }
  }
  return std::nullopt;
}

std::optional<std::pair<long long, int>> OverlayDataStore::ReadAdreno() {
  static const bool available = access(kAdrenoRoot, F_OK) == 0;
  if (!available) return std::nullopt;

  const std::string root = kAdrenoRoot;
  auto freq_hz = ReadInt(root + "/gpuclk");
  if (!freq_hz) freq_hz = ReadInt(root + "/devfreq/cur_freq");
  if (!freq_hz) return std::nullopt;

  int busy = -1;
  if (const auto raw = ReadTrimmed(root + "/gpu_busy_percentage")) {
    busy = std::atoi(raw->c_str());
  }
  if (busy < 0) return std::nullopt;
  return std::make_pair(*freq_hz / 1000000, std::min(busy, 100));
}

std::optional<int> OverlayDataStore::ReadSocTempC() {
  if (const auto c = ThermalMonitor::Get().get_temp_socmax()) {
    return static_cast<int>(*c);
  }
  return std::nullopt;
}

std::optional<int> OverlayDataStore::ReadBatteryTempC() {
  if (const auto c = ThermalMonitor::Get().get_temp_battery()) {
    return static_cast<int>(*c);
  }
  return std::nullopt;
}

std::optional<int> OverlayDataStore::ReadBatteryLevelPct() {
  for (const char* path : kCapacityPaths) {
    if (auto pct = ReadInt(path)) {
      return static_cast<int>(*pct);
    }
  }
  return std::nullopt;
}

std::vector<OverlayRow> OverlayDataStore::CollectRows() {
  std::vector<OverlayRow> rows;

  static std::mutex mu;
  static CpuTimesSnapshot prev_stat;
  static std::map<int, int> last_load;
  std::lock_guard<std::mutex> lock(mu);
  const CpuControl& cpu = CpuControl::Get();
  const CpuTimesSnapshot now_stat = cpu.read_cpu_times();
  bool consumed_interval = false;

  for (const CpuControl::Policy& policy : cpu.policies()) {
    const auto freq = cpu.get_current_freq(policy.id);
    if (!freq) continue;
    auto load = cpu.get_utilization(policy.id, prev_stat, now_stat);
    if (load) {
      last_load[policy.id] = *load;
      consumed_interval = true;
    } else if (auto it = last_load.find(policy.id); it != last_load.end()) {
      load = it->second;
    }

    rows.push_back({"policy" + std::to_string(policy.id),
                    {std::to_string(*freq / 1000) + " MHz",
                     load ? std::to_string(*load) + "%" : "--%"}});
  }
  if (consumed_interval || prev_stat.empty()) prev_stat = now_stat;

  if (const auto gpu = ReadAdreno()) {
    rows.push_back({"adreno",
                    {std::to_string(gpu->first) + " MHz",
                     std::to_string(gpu->second) + "%"}});
  }

  if (const auto c = ReadSocTempC()) {
    rows.push_back({"soc_temp", {std::to_string(*c) + "  °C", ""}});
  }
  if (const auto c = ReadBatteryTempC()) {
    rows.push_back({"batt_temp", {std::to_string(*c) + "  °C", ""}});
  }

  const auto current_ma = ReadBatteryCurrentMa();
  const auto level_pct = ReadBatteryLevelPct();
  if (current_ma || level_pct) {
    rows.push_back({"battery",
                    {current_ma ? std::to_string(*current_ma) + "  mA" : "",
                     level_pct ? std::to_string(*level_pct) + "%" : ""}});
  }

  return rows;
}

std::string OverlayDataStore::GetOverlayJson() {
  OverlayMinWidths min_widths;
  min_widths.label = 7;       // "battery"
  min_widths.cells = {7, 4};  // "0000 MHz" / "0000 mA", "100%"
  return SerializeLines(AlignRows(CollectRows(), min_widths));
}

}  // namespace encore
