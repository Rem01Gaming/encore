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

#include "platform/gpu/adreno_backend.h"

#include <algorithm>
#include <charconv>

#include "platform/sysfs.h"

namespace encore {
namespace {

std::optional<std::uint64_t> ReadUint(const UniqueFd& fd) {
  const std::string text = sysfs::Read(fd);
  const char* begin = text.data();
  const char* end = begin + text.size();
  while (begin != end && *begin == ' ') ++begin;
  std::uint64_t value = 0;
  if (std::from_chars(begin, end, value).ec != std::errc()) return std::nullopt;
  return value;
}

std::optional<std::uint32_t> ReadHzAsKhz(const UniqueFd& fd) {
  const auto hz = ReadUint(fd);
  if (!hz) return std::nullopt;
  return static_cast<std::uint32_t>(*hz / 1000);
}

class AdrenoBackend final : public GpuBackend {
 public:
  AdrenoBackend(const std::string& root, bool writable) {
    const std::string base = root + "/sys/class/kgsl/kgsl-3d0/";
    const std::string devfreq = base + "devfreq/";

    gpuclk_ = sysfs::OpenRead(base + "gpuclk");
    cur_freq_ = sysfs::OpenRead(devfreq + "cur_freq");
    busy_ = sysfs::OpenRead(base + "gpu_busy_percentage");
    min_read_ = sysfs::OpenRead(devfreq + "min_freq");
    max_read_ = sysfs::OpenRead(devfreq + "max_freq");
    governor_read_ = sysfs::OpenRead(devfreq + "governor");
    governors_ = sysfs::OpenRead(devfreq + "available_governors");

    hz_ = sysfs::ReadList<std::uint64_t>(
        sysfs::OpenRead(devfreq + "available_frequencies"));
    std::sort(hz_.begin(), hz_.end());

    if (writable) {
      min_write_ = sysfs::OpenWrite(devfreq + "min_freq");
      max_write_ = sysfs::OpenWrite(devfreq + "max_freq");
      governor_write_ = sysfs::OpenWrite(devfreq + "governor");
    }
  }

  std::string_view name() const override { return "adreno"; }

  std::optional<std::uint32_t> current_freq() override {
    if (const auto khz = ReadHzAsKhz(gpuclk_)) return khz;
    return ReadHzAsKhz(cur_freq_);
  }

  std::optional<int> utilization() override {
    const auto busy = ReadUint(busy_);
    if (!busy) return std::nullopt;
    return static_cast<int>(std::min<std::uint64_t>(*busy, 100));
  }

  std::vector<std::uint32_t> frequencies() const override {
    std::vector<std::uint32_t> khz;
    for (const std::uint64_t hz : hz_) {
      khz.push_back(static_cast<std::uint32_t>(hz / 1000));
    }
    return khz;
  }

  std::optional<std::uint32_t> min_freq() const override {
    return ReadHzAsKhz(min_read_);
  }
  std::optional<std::uint32_t> max_freq() const override {
    return ReadHzAsKhz(max_read_);
  }
  bool set_min_freq(std::uint32_t khz) override {
    return sysfs::Write(min_write_, std::to_string(ToHz(khz)));
  }
  bool set_max_freq(std::uint32_t khz) override {
    return sysfs::Write(max_write_, std::to_string(ToHz(khz)));
  }

  std::optional<std::string> governor() const override {
    const auto words = sysfs::ReadList<std::string>(governor_read_);
    if (words.empty()) return std::nullopt;
    return words.front();
  }
  std::vector<std::string> available_governors() const override {
    return sysfs::ReadList<std::string>(governors_);
  }
  bool set_governor(std::string_view governor) override {
    if (governor.empty() ||
        governor.find_first_of(" \t\n") != std::string_view::npos) {
      return false;
    }
    return sysfs::Write(governor_write_, governor);
  }

 private:
  std::uint64_t ToHz(std::uint32_t khz) const {
    for (const std::uint64_t hz : hz_) {
      if (hz / 1000 == khz) return hz;
    }
    return std::uint64_t{khz} * 1000;
  }

  std::vector<std::uint64_t> hz_;
  UniqueFd gpuclk_, cur_freq_, busy_, min_read_, max_read_, governor_read_;
  UniqueFd governors_, min_write_, max_write_, governor_write_;
};

}  // namespace

std::unique_ptr<GpuBackend> CreateAdrenoBackend(const std::string& root,
                                                bool writable) {
  const std::string kgsl = root + "/sys/class/kgsl/kgsl-3d0";
  if (access(kgsl.c_str(), F_OK) != 0) return nullptr;
  return std::make_unique<AdrenoBackend>(root, writable);
}

}  // namespace encore
