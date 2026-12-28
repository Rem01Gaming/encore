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

#ifndef ENCORE_PLATFORM_THERMAL_THERMAL_MONITOR_H_
#define ENCORE_PLATFORM_THERMAL_THERMAL_MONITOR_H_

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace encore {

class ThermalMonitor {
 public:
  static ThermalMonitor& Get();

  ThermalMonitor() = default;
  ~ThermalMonitor();
  ThermalMonitor(const ThermalMonitor&) = delete;
  ThermalMonitor& operator=(const ThermalMonitor&) = delete;

  bool initialize(const std::string& thermal_root = "/sys/class/thermal",
                  const std::string& battery_supply_temp =
                      "/sys/class/power_supply/battery/temp");

  std::optional<float> get_temp(std::string_view type) const;

  std::optional<float> get_temp_socmax() const;

  std::optional<float> get_temp_battery() const;

 private:
  void Close();

  std::map<std::string, int, std::less<>> zones_;
  std::vector<int> die_fds_;
  int battery_supply_fd_ = -1;
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_THERMAL_THERMAL_MONITOR_H_
