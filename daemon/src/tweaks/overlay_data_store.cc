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

#include <dirent.h>
#include <cstdlib>
#include <unistd.h>
#include <fstream>
#include <sstream>

#include <algorithm>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tweaks/overlay_layout.h"
#include "util/log.h"

namespace encore {
namespace {

constexpr char kCpufreqRoot[] = "/sys/devices/system/cpu/cpufreq";
constexpr char kProcStat[] = "/proc/stat";
constexpr char kAdrenoRoot[] = "/sys/class/kgsl/kgsl-3d0";
constexpr char kThermalRoot[] = "/sys/class/thermal";
constexpr char kBatteryTempPath[] = "/sys/class/power_supply/battery/temp";

constexpr const char* kSocZonePrefixes[] = {"cpu-", "cpuss-", "gpuss-"};

struct ThermalZones {
  std::string battery;
  std::vector<std::string> soc;
};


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
  return !s.empty() &&
         s.find_first_not_of("+-0123456789") == std::string::npos;
}

struct CpuTimes {
  long long idle = 0;
  long long total = 0;
};

std::map<int, CpuTimes> ReadProcStat() {
  std::map<int, CpuTimes> result;
  std::ifstream file(kProcStat);
  std::string line;
  while (std::getline(file, line)) {
    if (line.rfind("cpu", 0) != 0) continue;
    int index = -1;
    if (sscanf(line.c_str(), "cpu%d", &index) != 1 || index < 0) continue;
    CpuTimes times;
    long long user = 0, nice = 0, system = 0, idle = 0, iowait = 0,
              irq = 0, softirq = 0, steal = 0;
    if (sscanf(line.c_str(), "cpu%*d %lld %lld %lld %lld %lld %lld %lld %lld",
               &user, &nice, &system, &idle, &iowait, &irq, &softirq,
               &steal) < 4) {
      continue;
    }
    times.idle = idle + iowait;
    times.total = user + nice + system + idle + iowait + irq + softirq +
                  steal;
    result[index] = times;
  }
  return result;
}


std::optional<int> LoadBetween(const std::vector<int>& cpus,
                               const std::map<int, CpuTimes>& prev,
                               const std::map<int, CpuTimes>& now) {
  long long idle_delta = 0;
  long long total_delta = 0;
  for (int cpu : cpus) {
    auto p = prev.find(cpu);
    auto n = now.find(cpu);
    if (p == prev.end() || n == now.end()) return std::nullopt;
    idle_delta += n->second.idle - p->second.idle;
    total_delta += n->second.total - p->second.total;
  }
  if (total_delta <= 0) return std::nullopt;
  return static_cast<int>((100 * (total_delta - idle_delta)) / total_delta);
}

std::vector<int> ParseCpuList(std::string list) {
  std::vector<int> cpus;
  std::replace(list.begin(), list.end(), '-', ' ');
  std::istringstream ss(list);
  int cpu;
  while (ss >> cpu) cpus.push_back(cpu);
  return cpus;
}

ThermalZones ResolveThermalZones() {
  ThermalZones zones;
  DIR* dir = opendir(kThermalRoot);
  if (dir == nullptr) return zones;
  while (dirent* entry = readdir(dir)) {
    const std::string name = entry->d_name;
    if (name.rfind("thermal_zone", 0) != 0) continue;
    const std::string base = std::string(kThermalRoot) + "/" + name;
    const auto type = ReadTrimmed(base + "/type");
    if (!type) continue;
    if (*type == "battery") {
      zones.battery = base + "/temp";
      continue;
    }
    for (const char* prefix : kSocZonePrefixes) {
      if (type->rfind(prefix, 0) == 0) {
        zones.soc.push_back(base + "/temp");
        break;
      }
    }
  }
  closedir(dir);
  return zones;
}

std::optional<int> NormalizeCelsius(long long raw) {
  const long long c = std::llabs(raw) >= 1000 ? raw / 1000 : raw;
  if (c <= 0 || c > 150) return std::nullopt;
  return static_cast<int>(c);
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
  static const ThermalZones zones = ResolveThermalZones();

  std::optional<int> hottest;
  for (const std::string& path : zones.soc) {
    const auto raw = ReadInt(path);
    if (!raw) continue;
    const auto c = NormalizeCelsius(*raw);
    if (c && (!hottest || *c > *hottest)) hottest = c;
  }
  return hottest;
}

std::optional<int> OverlayDataStore::ReadBatteryTempC() {
  static const ThermalZones zones = ResolveThermalZones();
  static const bool has_power_supply_temp =
      access(kBatteryTempPath, F_OK) == 0;

  if (!zones.battery.empty()) {
    if (const auto raw = ReadInt(zones.battery)) {
      if (const auto c = NormalizeCelsius(*raw)) return c;
    }
  }
  if (has_power_supply_temp) {
    if (const auto raw = ReadInt(kBatteryTempPath)) {
      const long long c = *raw / 10;
      if (c > 0 && c <= 150) return static_cast<int>(c);
    }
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
  static std::map<int, CpuTimes> prev_stat;
  static std::map<int, int> last_load;
  std::lock_guard<std::mutex> lock(mu);
  const std::map<int, CpuTimes> now_stat = ReadProcStat();
  bool consumed_interval = false;

  DIR* dir = opendir(kCpufreqRoot);
  if (dir != nullptr) {
    std::vector<std::string> names;
    while (dirent* entry = readdir(dir)) {
      std::string name = entry->d_name;
      if (name.rfind("policy", 0) == 0) names.push_back(name);
    }
    closedir(dir);
    std::sort(names.begin(), names.end());

    for (const std::string& name : names) {
      const std::string pdir = std::string(kCpufreqRoot) + "/" + name;
      const auto freq = ReadInt(pdir + "/scaling_cur_freq");
      if (!freq) continue;
      std::optional<int> load;
      if (const auto affected = ReadTrimmed(pdir + "/affected_cpus")) {
        const std::vector<int> cpus = ParseCpuList(*affected);
        if (!cpus.empty()) {
          load = LoadBetween(cpus, prev_stat, now_stat);
          if (load) {
            last_load[cpus.front()] = *load;
            consumed_interval = true;
          } else if (auto it = last_load.find(cpus.front());
                     it != last_load.end()) {
            load = it->second;
          }
        }
      }

      rows.push_back({name,
                      {std::to_string(*freq / 1000) + " MHz",
                       load ? std::to_string(*load) + "%" : "--%"}});
    }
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
  min_widths.label = 7;                 // "battery"
  min_widths.cells = {7, 4};            // "0000 MHz" / "0000 mA", "100%"
  return SerializeLines(AlignRows(CollectRows(), min_widths));
}

}  // namespace encore
