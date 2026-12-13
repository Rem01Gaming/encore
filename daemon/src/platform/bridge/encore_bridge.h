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

#ifndef ENCORE_PLATFORM_BRIDGE_ENCORE_BRIDGE_H_
#define ENCORE_PLATFORM_BRIDGE_ENCORE_BRIDGE_H_

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace encore {

/**
 * @brief Client for the command bridge hosted on Zygisk.
 *
 * Wire format is one UTF-8 line per message:
 *   request: "<COMMAND>[ <args>]\n"
 *   reply:   "OK[ <payload>]\n" or "ERR <message>\n"
 *
 * The connection is persistent and re-established on demand, so a SystemUI
 * restart is invisible to callers. All methods are thread-safe; calls are
 * serialized.
 */
class EncoreBridge {
 public:
  /**
   * @brief Returns the process-wide singleton.
   */
  static EncoreBridge& Get();
  EncoreBridge(const EncoreBridge&) = delete;
  EncoreBridge& operator=(const EncoreBridge&) = delete;
  ~EncoreBridge();

  /**
   * @brief Blocks until the bridge accepts a connection.
   *
   * @param timeout Maximum time to keep retrying.
   * @return true if connected.
   */
  bool WaitUntilReady(std::chrono::milliseconds timeout);

  /**
   * @brief Sends one command and waits for its reply.
   *
   * @param command Command name, e.g. "TOAST".
   * @param args Raw argument string; newlines are replaced by spaces.
   * @return The reply payload (possibly empty) on OK, std::nullopt on any
   * error.
   */
  std::optional<std::string> Call(std::string_view command,
                                  std::string_view args = {});

 private:
  EncoreBridge() = default;

  enum class ReadResult { kOk, kClosed, kTimeout };

  int ConnectLocked();
  void DisconnectLocked();
  bool SendAllLocked(std::string_view data);
  ReadResult ReadLineLocked(std::string& line);

  std::mutex mutex_;
  int fd_ = -1;
  std::string rx_buffer_;
};

}  // namespace encore

#endif  // ENCORE_PLATFORM_BRIDGE_ENCORE_BRIDGE_H_
