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

#include "fas/collector.h"

#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "fas/recorder.h"
#include "util/log.h"

namespace encore {
namespace fas {
namespace {

namespace fs = std::filesystem;

constexpr auto kPruneInterval = std::chrono::hours(1);
constexpr auto kRetryDelay = std::chrono::seconds(5);
constexpr int kMaxAttempts = 3;

}  // namespace

void PruneData(const std::string& dir, int retention_days, std::time_t now) {
  if (retention_days <= 0) return;
  const auto age = std::chrono::hours(24) * retention_days;
  const auto cutoff = std::chrono::system_clock::from_time_t(now) - age;

  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end;
       it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (!name.contains("_verbose_") || !name.ends_with(".csv")) continue;

    std::error_code file_ec;
    const auto written = it->last_write_time(file_ec);
    if (file_ec) continue;
    if (std::chrono::file_clock::to_sys(written) < cutoff) {
      fs::remove(it->path(), file_ec);
    }
  }
}

std::string NewDataPath(const std::string& dir, const std::string& package,
                        std::time_t now) {
  std::tm local{};
  localtime_r(&now, &local);
  char stamp[48] = {};
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H_%M", &local);

  const std::string base = dir + "/" + package + "_verbose_" + stamp;
  std::string path = base + ".csv";
  for (int i = 2; access(path.c_str(), F_OK) == 0; ++i) {
    path = base + "_" + std::to_string(i) + ".csv";
  }
  return path;
}

Collector::Collector(const ConfigStore* config, std::string dir)
    : config_(config), dir_(std::move(dir)) {}

Collector::~Collector() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    quit_ = true;
    cancel_ = true;
  }
  changed_.notify_all();
  if (thread_.joinable()) thread_.join();
}

void Collector::Start() {
  if (!thread_.joinable()) thread_ = std::thread([this] { Loop(); });
}

void Collector::SetTarget(pid_t pid, const std::string& package, bool record) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pid == target_ && record == target_record_) return;
    target_ = pid;
    target_package_ = package;
    target_record_ = record;
    ++generation_;
    cancel_ = true;
  }
  changed_.notify_all();
}

std::optional<int> Collector::ReadFps() {
  const auto fps = meter_.ReadFps(FrameMeter::Now());
  {
    // Pairs with the predicate in Loop() so the wakeup is not lost.
    std::lock_guard<std::mutex> lock(mutex_);
  }
  changed_.notify_all();
  return fps;
}

bool Collector::FpsWanted() const {
  return meter_.Demanded(FrameMeter::Now()) && access(kDevicePath, F_OK) == 0;
}

void Collector::Loop() {
  std::unique_lock<std::mutex> lock(mutex_);
  pid_t last = 0;
  int attempts = 0;
  while (!quit_) {
    const pid_t pid = target_;
    const std::string package = target_package_;
    const bool record = target_record_;
    const unsigned generation = generation_;
    cancel_ = false;
    if (pid != last) attempts = 0;
    last = pid;

    lock.unlock();
    PruneData(dir_, config_->GetPreferences().fas_verbose_data_retention_days,
              std::time(nullptr));
    const bool failed = pid != 0 && (record || FpsWanted()) &&
                        !RunSession(pid, package, record);
    lock.lock();

    const auto changed = [this, generation] {
      return quit_ || generation_ != generation;
    };
    if (failed && ++attempts < kMaxAttempts) {
      changed_.wait_for(lock, kRetryDelay, changed);
    } else {
      const bool on_demand = pid != 0 && !record && !failed;
      const auto woken = [this, changed, on_demand] {
        return changed() || (on_demand && FpsWanted());
      };
      changed_.wait_for(lock, kPruneInterval, woken);
      while (pid != 0 && !woken()) changed_.wait(lock, woken);
    }
  }
}

bool Collector::RunSession(pid_t pid, const std::string& package, bool record) {
  fas_version version{};
  std::string error;
  const int fd = OpenDevice(version, error);
  if (fd < 0) {
    LOGW_TAG("FasCollector", "{}", error);
    return false;
  }
  close(fd);

  std::error_code ec;
  std::string path;
  std::ofstream out;
  if (record) {
    fs::create_directories(dir_, ec);
    path = NewDataPath(dir_, package, std::time(nullptr));
    out.open(path, std::ios::trunc);
    if (!out) {
      LOGE_TAG("FasCollector", "Cannot write {}", path);
      return false;
    }
  }

  Stats stats;
  const bool ok = Record(pid, record ? &out : nullptr, cancel_, stats, error,
                         &meter_);
  meter_.Stop();
  if (!ok) LOGW_TAG("FasCollector", "Tracing PID {} failed: {}", pid, error);
  if (!record) return ok;

  out.close();
  if (stats.events == 0) {
    fs::remove(path, ec);
  } else {
    LOGI_TAG("FasCollector", "Saved {} frames ({} cancels, {} lost) to {}",
             stats.frames, stats.cancels, stats.lost, path);
  }
  return ok;
}

}  // namespace fas
}  // namespace encore
