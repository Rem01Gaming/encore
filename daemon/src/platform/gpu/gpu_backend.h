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

#ifndef ENCORE_PLATFORM_GPU_GPU_BACKEND_H_
#define ENCORE_PLATFORM_GPU_GPU_BACKEND_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace encore {

class GpuBackend {
 public:
  GpuBackend() = default;
  GpuBackend(const GpuBackend&) = delete;
  GpuBackend& operator=(const GpuBackend&) = delete;
  virtual ~GpuBackend() = default;

  virtual std::string_view name() const = 0;

  virtual std::optional<std::uint32_t> current_freq() = 0;
  virtual std::optional<int> utilization() { return std::nullopt; }

  virtual std::vector<std::uint32_t> frequencies() const { return {}; }
  virtual std::optional<std::uint32_t> min_freq() const { return std::nullopt; }
  virtual std::optional<std::uint32_t> max_freq() const { return std::nullopt; }
  virtual bool set_min_freq(std::uint32_t /*khz*/) { return false; }
  virtual bool set_max_freq(std::uint32_t /*khz*/) { return false; }

  virtual std::optional<std::string> governor() const { return std::nullopt; }
  virtual std::vector<std::string> available_governors() const { return {}; }
  virtual bool set_governor(std::string_view /*governor*/) { return false; }
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_GPU_GPU_BACKEND_H_
