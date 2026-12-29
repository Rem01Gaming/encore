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

#include "platform/gpu/gpu_control.h"

#include "platform/gpu/adreno_backend.h"

namespace encore {
namespace {

using BackendFactory = std::unique_ptr<GpuBackend> (*)(const std::string& root,
                                                       bool writable);

constexpr BackendFactory kBackends[] = {
    CreateAdrenoBackend,
};

}  // namespace

GpuControl& GpuControl::Get() {
  static GpuControl instance;
  return instance;
}

bool GpuControl::initialize(Access access, const std::string& root) {
  backend_.reset();
  for (const BackendFactory create : kBackends) {
    backend_ = create(root, access == Access::kReadWrite);
    if (backend_) break;
  }
  return available();
}

std::string_view GpuControl::name() const {
  return backend_ ? backend_->name() : std::string_view{};
}

std::optional<std::uint32_t> GpuControl::get_current_freq() const {
  return backend_ ? backend_->current_freq() : std::nullopt;
}

std::optional<std::uint32_t> GpuControl::get_min_freq() const {
  return backend_ ? backend_->min_freq() : std::nullopt;
}

std::optional<std::uint32_t> GpuControl::get_max_freq() const {
  return backend_ ? backend_->max_freq() : std::nullopt;
}

std::vector<std::uint32_t> GpuControl::get_available_frequencies() const {
  return backend_ ? backend_->frequencies() : std::vector<std::uint32_t>{};
}

std::optional<std::string> GpuControl::get_governor() const {
  return backend_ ? backend_->governor() : std::nullopt;
}

std::vector<std::string> GpuControl::get_available_governors() const {
  return backend_ ? backend_->available_governors()
                  : std::vector<std::string>{};
}

std::optional<int> GpuControl::get_utilization() const {
  return backend_ ? backend_->utilization() : std::nullopt;
}

bool GpuControl::set_min_freq(std::uint32_t khz) const {
  return backend_ && backend_->set_min_freq(khz);
}

bool GpuControl::set_max_freq(std::uint32_t khz) const {
  return backend_ && backend_->set_max_freq(khz);
}

bool GpuControl::set_governor(std::string_view governor) const {
  return backend_ && backend_->set_governor(governor);
}

}  // namespace encore
