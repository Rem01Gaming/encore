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

#include "platform/thermal/thermal_monitor.h"

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <charconv>
#include <fstream>

namespace encore {
namespace {

constexpr std::string_view kDiePrefixes[] = {
    // CPU
    "cpu-", "cpuss-", "cpu_little", "cpu_big", "mtktscpu",
    // GPU and NPU
    "gpuss-", "gpu", "apu", "nspss-",
    // MediaTek SoC area sensors
    "soc-top", "soc-bot", "soc1", "soc2"};

bool IsDieSensor(std::string_view type) {
  for (std::string_view prefix : kDiePrefixes) {
    if (type.starts_with(prefix)) return true;
  }
  return false;
}

int OpenNode(const std::string& path) {
  return open(path.c_str(), O_RDONLY | O_CLOEXEC);
}

std::optional<long> ReadRaw(int fd) {
  if (fd < 0) return std::nullopt;
  char buffer[32];
  ssize_t size;
  do {
    size = pread(fd, buffer, sizeof(buffer), 0);
  } while (size < 0 && errno == EINTR);
  if (size <= 0) return std::nullopt;

  long value = 0;
  const auto result = std::from_chars(buffer, buffer + size, value);
  if (result.ec != std::errc()) return std::nullopt;
  return value;
}

std::optional<float> Validate(float celsius) {
  if (celsius <= 0.0f || celsius > 150.0f) return std::nullopt;
  return celsius;
}

std::optional<float> ReadZone(int fd) {
  const auto raw = ReadRaw(fd);
  if (!raw) return std::nullopt;
  const float value = static_cast<float>(*raw);
  return Validate(*raw >= 1000 || *raw <= -1000 ? value / 1000.0f : value);
}

}  // namespace

ThermalMonitor& ThermalMonitor::Get() {
  static ThermalMonitor instance;
  return instance;
}

ThermalMonitor::~ThermalMonitor() { Close(); }

void ThermalMonitor::Close() {
  for (const auto& [type, fd] : zones_) close(fd);
  zones_.clear();
  die_fds_.clear();
  if (battery_supply_fd_ >= 0) close(battery_supply_fd_);
  battery_supply_fd_ = -1;
}

bool ThermalMonitor::initialize(const std::string& thermal_root,
                                const std::string& battery_supply_temp) {
  Close();
  battery_supply_fd_ = OpenNode(battery_supply_temp);

  if (DIR* dir = opendir(thermal_root.c_str())) {
    while (const dirent* entry = readdir(dir)) {
      const std::string_view name = entry->d_name;
      if (!name.starts_with("thermal_zone")) continue;

      const std::string base = thermal_root + "/" + entry->d_name;
      std::ifstream type_file(base + "/type");
      std::string type;
      if (!(type_file >> type) || zones_.contains(type)) continue;

      const int fd = OpenNode(base + "/temp");
      if (fd < 0) continue;
      zones_.emplace(type, fd);
      if (IsDieSensor(type)) die_fds_.push_back(fd);
    }
    closedir(dir);
  }
  return !zones_.empty() || battery_supply_fd_ >= 0;
}

std::optional<float> ThermalMonitor::get_temp(std::string_view type) const {
  const auto it = zones_.find(type);
  if (it == zones_.end()) return std::nullopt;
  return ReadZone(it->second);
}

std::optional<float> ThermalMonitor::get_temp_socmax() const {
  if (const auto vendor = get_temp("soc_max")) return vendor;

  std::optional<float> hottest;
  for (int fd : die_fds_) {
    const auto celsius = ReadZone(fd);
    if (celsius && (!hottest || *celsius > *hottest)) hottest = celsius;
  }
  return hottest;
}

std::optional<float> ThermalMonitor::get_temp_battery() const {
  for (std::string_view type : {"battery", "mtktsbattery"}) {
    if (const auto celsius = get_temp(type)) return celsius;
  }

  const auto raw = ReadRaw(battery_supply_fd_);
  if (!raw) return std::nullopt;
  return Validate(static_cast<float>(*raw) / 10.0f);
}

}  // namespace encore
