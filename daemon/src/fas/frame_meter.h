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

#ifndef ENCORE_FAS_FRAME_METER_H_
#define ENCORE_FAS_FRAME_METER_H_

#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>

namespace encore {
namespace fas {

class FrameMeter {
 public:
  static constexpr std::uint64_t kWindowNs = 1'000'000'000;
  static constexpr std::uint64_t kDemandNs = 3'000'000'000;

  static std::uint64_t Now();

  void Start(std::uint64_t now_ns);

  void Stop();

  void AddFrame(std::uint64_t surface, std::uint64_t ts_ns);

  std::optional<int> ReadFps(std::uint64_t now_ns);

  bool Demanded(std::uint64_t now_ns) const;

 private:
  mutable std::mutex mutex_;
  std::map<std::uint64_t, std::deque<std::uint64_t>> surfaces_;
  std::optional<std::uint64_t> started_ns_;
  std::optional<std::uint64_t> read_ns_;
};

}  // namespace fas
}  // namespace encore

#endif  // ENCORE_FAS_FRAME_METER_H_
