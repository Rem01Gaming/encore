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

#ifndef ENCORE_PLATFORM_GPU_GPU_CONTROL_H_
#define ENCORE_PLATFORM_GPU_GPU_CONTROL_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "platform/gpu/gpu_backend.h"

namespace encore {

class GpuControl {
 public:
  enum class Access { kReadOnly, kReadWrite };

  static GpuControl& Get();

  GpuControl() = default;
  GpuControl(const GpuControl&) = delete;
  GpuControl& operator=(const GpuControl&) = delete;

  bool initialize(Access access = Access::kReadWrite,
                  const std::string& root = "");

  bool available() const { return backend_ != nullptr; }
  std::string_view name() const;

  std::optional<std::uint32_t> get_current_freq() const;
  std::optional<std::uint32_t> get_min_freq() const;
  std::optional<std::uint32_t> get_max_freq() const;
  std::vector<std::uint32_t> get_available_frequencies() const;
  std::optional<std::string> get_governor() const;
  std::vector<std::string> get_available_governors() const;
  std::optional<int> get_utilization() const;

  bool set_min_freq(std::uint32_t khz) const;
  bool set_max_freq(std::uint32_t khz) const;
  bool set_governor(std::string_view governor) const;

 private:
  std::unique_ptr<GpuBackend> backend_;
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_GPU_GPU_CONTROL_H_
