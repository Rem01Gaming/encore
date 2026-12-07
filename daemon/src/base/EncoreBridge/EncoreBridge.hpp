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

#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

/**
 * @brief Client for the command bridge hosted on Zygisk.
 *
 * Wire format is one UTF-8 line per message:
 *   request: "<COMMAND>[ <args>]\n"
 *   reply:   "OK[ <payload>]\n" or "ERR <message>\n"
 *
 * The connection is persistent and re-established on demand, so a SystemUI restart is invisible to
 * callers. All methods are thread-safe; calls are serialized.
 */
class EncoreBridge {
public:
    /**
     * @brief Returns the process-wide singleton.
     */
    static EncoreBridge &get();
    EncoreBridge(const EncoreBridge &) = delete;
    EncoreBridge &operator=(const EncoreBridge &) = delete;
    ~EncoreBridge();

    /**
     * @brief Blocks until the bridge accepts a connection.
     *
     * @param timeout Maximum time to keep retrying.
     * @return true if connected.
     */
    bool waitUntilReady(std::chrono::milliseconds timeout);

    /**
     * @brief Sends one command and waits for its reply.
     *
     * @param command Command name, e.g. "TOAST".
     * @param args Raw argument string; newlines are replaced by spaces.
     * @return The reply payload (possibly empty) on OK, std::nullopt on any error.
     */
    std::optional<std::string> call(std::string_view command, std::string_view args = {});

private:
    EncoreBridge() = default;

    enum class ReadResult { Ok, Closed, Timeout };

    int connectLocked();
    void disconnectLocked();
    bool sendAllLocked(std::string_view data);
    ReadResult readLineLocked(std::string &line);

    std::mutex mutex_;
    int fd_ = -1;
    std::string rxBuffer_;
};
