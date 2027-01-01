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

#include "fas/frame_meter.h"

#include <algorithm>
#include <chrono>

namespace encore {
namespace fas {
namespace {

void Trim(std::deque<std::uint64_t>& frames, std::uint64_t now_ns) {
  while (!frames.empty() &&
         frames.front() + FrameMeter::kWindowNs <= now_ns) {
    frames.pop_front();
  }
}

}  // namespace

std::uint64_t FrameMeter::Now() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void FrameMeter::Start(std::uint64_t now_ns) {
  std::lock_guard<std::mutex> lock(mutex_);
  surfaces_.clear();
  started_ns_ = now_ns;
}

void FrameMeter::Stop() {
  std::lock_guard<std::mutex> lock(mutex_);
  surfaces_.clear();
  started_ns_.reset();
}

void FrameMeter::AddFrame(std::uint64_t surface, std::uint64_t ts_ns) {
  std::lock_guard<std::mutex> lock(mutex_);
  auto& frames = surfaces_[surface];
  Trim(frames, ts_ns);
  frames.push_back(ts_ns);
}

std::optional<int> FrameMeter::ReadFps(std::uint64_t now_ns) {
  std::lock_guard<std::mutex> lock(mutex_);
  read_ns_ = now_ns;
  if (!started_ns_ || now_ns < *started_ns_ + kWindowNs) return std::nullopt;

  std::size_t busiest = 0;
  for (auto it = surfaces_.begin(); it != surfaces_.end();) {
    Trim(it->second, now_ns);
    busiest = std::max(busiest, it->second.size());
    it = it->second.empty() ? surfaces_.erase(it) : std::next(it);
  }
  return static_cast<int>(busiest);
}

bool FrameMeter::Demanded(std::uint64_t now_ns) const {
  std::lock_guard<std::mutex> lock(mutex_);
  return read_ns_ && now_ns < *read_ns_ + kDemandNs;
}

}  // namespace fas
}  // namespace encore
