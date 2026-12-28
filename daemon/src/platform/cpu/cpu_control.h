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

#ifndef ENCORE_PLATFORM_CPU_CPU_CONTROL_H_
#define ENCORE_PLATFORM_CPU_CPU_CONTROL_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "platform/cpu/unique_fd.h"

namespace encore {

struct CpuTimes {
  std::uint64_t idle = 0;
  std::uint64_t total = 0;
};

using CpuTimesSnapshot = std::map<int, CpuTimes>;

class CpuControl {
 public:
  enum class Access { kReadOnly, kReadWrite };

  struct Policy {
    int id = 0;
    std::vector<int> cpus;
    std::vector<std::uint32_t> frequencies;

   private:
    friend class CpuControl;
    UniqueFd cur_freq, min_read, max_read, governor_read, governors;
    UniqueFd min_write, max_write, governor_write;
  };

  static CpuControl& Get();

  CpuControl() = default;
  CpuControl(const CpuControl&) = delete;
  CpuControl& operator=(const CpuControl&) = delete;

  bool initialize(
      Access access = Access::kReadWrite,
      const std::string& cpufreq_root = "/sys/devices/system/cpu/cpufreq",
      const std::string& proc_stat = "/proc/stat");

  const std::vector<Policy>& policies() const { return policies_; }

  std::optional<std::uint32_t> get_current_freq(int policy) const;
  std::optional<std::uint32_t> get_min_freq(int policy) const;
  std::optional<std::uint32_t> get_max_freq(int policy) const;
  std::optional<std::string> get_governor(int policy) const;
  std::vector<std::string> get_available_governors(int policy) const;

  bool set_min_freq(int policy, std::uint32_t khz) const;
  bool set_max_freq(int policy, std::uint32_t khz) const;
  bool set_governor(int policy, std::string_view governor) const;

  CpuTimesSnapshot read_cpu_times() const;

  std::optional<int> get_utilization(int policy, const CpuTimesSnapshot& prev,
                                     const CpuTimesSnapshot& now) const;

 private:
  const Policy* Find(int policy) const;

  std::vector<Policy> policies_;
  UniqueFd proc_stat_;
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_CPU_CPU_CONTROL_H_
