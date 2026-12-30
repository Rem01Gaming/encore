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

#ifndef ENCORE_FAS_COLLECTOR_H_
#define ENCORE_FAS_COLLECTOR_H_

#include <sys/types.h>

#include <atomic>
#include <condition_variable>
#include <ctime>
#include <mutex>
#include <string>
#include <thread>

#include "data/config_store.h"
#include "util/paths.h"

namespace encore {
namespace fas {

void PruneData(const std::string& dir, int retention_days, std::time_t now);

std::string NewDataPath(const std::string& dir, const std::string& package,
                        std::time_t now);

class Collector {
 public:
  explicit Collector(const ConfigStore* config, std::string dir = kFasDataDir);
  ~Collector();

  Collector(const Collector&) = delete;
  Collector& operator=(const Collector&) = delete;

  void Start();

  void SetTarget(pid_t pid, const std::string& package);

 private:
  void Loop();
  bool RecordSession(pid_t pid);

  const ConfigStore* const config_;
  const std::string dir_;

  std::mutex mutex_;
  std::condition_variable changed_;
  pid_t target_ = 0;
  std::string target_package_;
  unsigned generation_ = 0;
  bool quit_ = false;
  std::atomic<bool> cancel_{false};
  std::thread thread_;
};

}  // namespace fas
}  // namespace encore

#endif  // ENCORE_FAS_COLLECTOR_H_
