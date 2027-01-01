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

#ifndef ENCORE_FAS_RECORDER_H_
#define ENCORE_FAS_RECORDER_H_

#include <encore_fas_uapi.h>
#include <sys/types.h>

#include <atomic>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "fas/frame_meter.h"

namespace encore {
namespace fas {

inline constexpr char kDevicePath[] = "/dev/encore_fas";

struct Stats {
  std::uint64_t events = 0;
  std::uint64_t frames = 0;
  std::uint64_t cancels = 0;
  std::uint64_t lost = 0;
  bool target_exited = false;
};

struct GpuSample {
  std::optional<std::uint32_t> freq_khz;
  std::optional<int> load_pct;
};

void WriteCsvHeader(std::ostream& out,
                    const std::vector<int>& cpu_policies = {},
                    bool gpu = false);
void WriteCsvRow(
    std::ostream& out, const fas_event& event,
    std::optional<int> soc_temp_c = std::nullopt,
    std::optional<int> batt_temp_c = std::nullopt,
    const std::vector<std::optional<std::uint32_t>>& cpu_freqs_khz = {},
    const std::optional<GpuSample>& gpu = std::nullopt);

std::string FindLibgui(const std::string& maps_file);

int OpenDevice(fas_version& version, std::string& error);

/**
 * Traces the frames of a process until it exits or the caller stops it.
 *
 * @param pid   process to trace
 * @param out   CSV destination, or null to only feed the meter, in which case
 *              tracing also ends once the meter is no longer read
 * @param stop  set to end the session
 * @param stats receives the event counters
 * @param error receives the failure reason
 * @param meter receives queued frames, may be null
 * @return false on failure
 */
bool Record(pid_t pid, std::ostream* out, const std::atomic<bool>& stop,
            Stats& stats, std::string& error, FrameMeter* meter = nullptr);

}  // namespace fas
}  // namespace encore

#endif  // ENCORE_FAS_RECORDER_H_
