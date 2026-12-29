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

#include "platform/cpu/cpu_control.h"

#include <dirent.h>

#include <algorithm>
#include <charconv>
#include <sstream>

#include "platform/sysfs.h"

namespace encore {
namespace {

using sysfs::OpenRead;
using sysfs::OpenWrite;
using sysfs::Read;
using sysfs::ReadList;
using sysfs::Write;

std::optional<std::uint32_t> ReadKhz(const UniqueFd& fd) {
  const std::string text = Read(fd);
  std::uint32_t value = 0;
  const auto result =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (result.ec != std::errc()) return std::nullopt;
  return value;
}

std::optional<int> ParsePolicyId(std::string_view name) {
  constexpr std::string_view kPrefix = "policy";
  if (!name.starts_with(kPrefix)) return std::nullopt;
  name.remove_prefix(kPrefix.size());
  int id = 0;
  const char* end = name.data() + name.size();
  const auto [ptr, ec] = std::from_chars(name.data(), end, id);
  if (ec != std::errc() || ptr != end) return std::nullopt;
  return id;
}

}  // namespace

CpuControl& CpuControl::Get() {
  static CpuControl instance;
  return instance;
}

bool CpuControl::initialize(Access access, const std::string& cpufreq_root,
                            const std::string& proc_stat) {
  policies_.clear();
  proc_stat_ = OpenRead(proc_stat);

  DIR* dir = opendir(cpufreq_root.c_str());
  if (dir == nullptr) return false;
  while (const dirent* entry = readdir(dir)) {
    const auto id = ParsePolicyId(entry->d_name);
    if (!id) continue;
    const std::string base = cpufreq_root + "/" + entry->d_name + "/";

    Policy policy;
    policy.id = *id;
    policy.cpus = ReadList<int>(OpenRead(base + "related_cpus"));
    if (policy.cpus.empty()) {
      policy.cpus = ReadList<int>(OpenRead(base + "affected_cpus"));
    }
    policy.frequencies = ReadList<std::uint32_t>(
        OpenRead(base + "scaling_available_frequencies"));
    std::sort(policy.frequencies.begin(), policy.frequencies.end());

    policy.cur_freq = OpenRead(base + "scaling_cur_freq");
    policy.min_read = OpenRead(base + "scaling_min_freq");
    policy.max_read = OpenRead(base + "scaling_max_freq");
    policy.governor_read = OpenRead(base + "scaling_governor");
    policy.governors = OpenRead(base + "scaling_available_governors");
    if (access == Access::kReadWrite) {
      policy.min_write = OpenWrite(base + "scaling_min_freq");
      policy.max_write = OpenWrite(base + "scaling_max_freq");
      policy.governor_write = OpenWrite(base + "scaling_governor");
    }
    policies_.push_back(std::move(policy));
  }
  closedir(dir);

  std::sort(policies_.begin(), policies_.end(),
            [](const Policy& a, const Policy& b) { return a.id < b.id; });
  return !policies_.empty();
}

const CpuControl::Policy* CpuControl::Find(int policy) const {
  for (const Policy& entry : policies_) {
    if (entry.id == policy) return &entry;
  }
  return nullptr;
}

std::optional<std::uint32_t> CpuControl::get_current_freq(int policy) const {
  const Policy* p = Find(policy);
  return p ? ReadKhz(p->cur_freq) : std::nullopt;
}

std::optional<std::uint32_t> CpuControl::get_min_freq(int policy) const {
  const Policy* p = Find(policy);
  return p ? ReadKhz(p->min_read) : std::nullopt;
}

std::optional<std::uint32_t> CpuControl::get_max_freq(int policy) const {
  const Policy* p = Find(policy);
  return p ? ReadKhz(p->max_read) : std::nullopt;
}

std::optional<std::string> CpuControl::get_governor(int policy) const {
  const Policy* p = Find(policy);
  if (!p) return std::nullopt;
  const auto words = ReadList<std::string>(p->governor_read);
  if (words.empty()) return std::nullopt;
  return words.front();
}

std::vector<std::string> CpuControl::get_available_governors(int policy) const {
  const Policy* p = Find(policy);
  return p ? ReadList<std::string>(p->governors) : std::vector<std::string>{};
}

bool CpuControl::set_min_freq(int policy, std::uint32_t khz) const {
  const Policy* p = Find(policy);
  return p && Write(p->min_write, std::to_string(khz));
}

bool CpuControl::set_max_freq(int policy, std::uint32_t khz) const {
  const Policy* p = Find(policy);
  return p && Write(p->max_write, std::to_string(khz));
}

bool CpuControl::set_governor(int policy, std::string_view governor) const {
  const Policy* p = Find(policy);
  if (!p || governor.empty() ||
      governor.find_first_of(" \t\n") != std::string_view::npos) {
    return false;
  }
  return Write(p->governor_write, governor);
}

CpuTimesSnapshot CpuControl::read_cpu_times() const {
  CpuTimesSnapshot result;
  std::istringstream stat(Read(proc_stat_));
  std::string line;
  while (std::getline(stat, line)) {
    if (!line.starts_with("cpu")) break;              // cpu lines come first
    if (line.size() < 4 || line[3] == ' ') continue;  // aggregate line

    std::istringstream fields(line.substr(3));
    int cpu = -1;
    if (!(fields >> cpu)) continue;
    // user nice system idle iowait irq softirq steal
    std::uint64_t ticks[8] = {};
    int count = 0;
    while (count < 8 && fields >> ticks[count]) ++count;
    if (count < 4) continue;

    CpuTimes& times = result[cpu];
    times.idle = ticks[3] + ticks[4];
    for (std::uint64_t value : ticks) times.total += value;
  }
  return result;
}

std::optional<int> CpuControl::get_utilization(
    int policy, const CpuTimesSnapshot& prev,
    const CpuTimesSnapshot& now) const {
  const Policy* p = Find(policy);
  if (!p) return std::nullopt;

  std::int64_t idle = 0;
  std::int64_t total = 0;
  for (int cpu : p->cpus) {
    const auto before = prev.find(cpu);
    const auto after = now.find(cpu);
    if (before == prev.end() || after == now.end()) continue;  // offline
    idle += static_cast<std::int64_t>(after->second.idle - before->second.idle);
    total +=
        static_cast<std::int64_t>(after->second.total - before->second.total);
  }
  if (total <= 0) return std::nullopt;
  // iowait is not monotonic, so the ratio can leave the valid range.
  return static_cast<int>(
      std::clamp<std::int64_t>(100 * (total - idle) / total, 0, 100));
}

}  // namespace encore
