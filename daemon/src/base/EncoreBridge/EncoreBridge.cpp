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

#include "EncoreBridge.hpp"
#include "EncoreLog.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <thread>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace {

constexpr char kTag[] = "EncoreBridge";
constexpr char kSocketName[] = "encore_bridge";
constexpr int kIoTimeoutMs = 1000;
constexpr auto kRetryInterval = std::chrono::milliseconds(250);

std::optional<std::string> parseReply(std::string_view command, const std::string &reply) {
    if (reply == "OK") return std::string();
    if (reply.starts_with("OK ")) return reply.substr(3);

    LOGW_TAG(kTag, "{} failed: {}", command, reply.starts_with("ERR ") ? reply.substr(4) : reply);
    return std::nullopt;
}

} // namespace

EncoreBridge &EncoreBridge::get() {
    static EncoreBridge instance;
    return instance;
}

EncoreBridge::~EncoreBridge() {
    disconnectLocked();
}

int EncoreBridge::connectLocked() {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return errno;

    timeval timeout{};
    timeout.tv_sec = kIoTimeoutMs / 1000;
    timeout.tv_usec = (kIoTimeoutMs % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    // Abstract namespace: sun_path[0] stays '\0'
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path + 1, kSocketName, sizeof(kSocketName) - 1);
    const auto length = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + 1 + sizeof(kSocketName) - 1);

    if (connect(fd, reinterpret_cast<sockaddr *>(&address), length) != 0) {
        const int error = errno;
        close(fd);
        return error;
    }

    fd_ = fd;
    rxBuffer_.clear();
    return 0;
}

void EncoreBridge::disconnectLocked() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}

bool EncoreBridge::sendAllLocked(std::string_view data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t result = send(fd_, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (result < 0 && errno == EINTR) continue;
        if (result <= 0) return false;
        sent += static_cast<size_t>(result);
    }
    return true;
}

EncoreBridge::ReadResult EncoreBridge::readLineLocked(std::string &line) {
    while (true) {
        if (auto newline = rxBuffer_.find('\n'); newline != std::string::npos) {
            line.assign(rxBuffer_, 0, newline);
            rxBuffer_.erase(0, newline + 1);
            return ReadResult::Ok;
        }

        char chunk[512];
        ssize_t received = recv(fd_, chunk, sizeof(chunk), 0);
        if (received > 0) {
            rxBuffer_.append(chunk, static_cast<size_t>(received));
        } else if (received < 0 && errno == EINTR) {
            continue;
        } else if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return ReadResult::Timeout;
        } else {
            return ReadResult::Closed;
        }
    }
}

bool EncoreBridge::waitUntilReady(std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::lock_guard<std::mutex> lock(mutex_);

    while (fd_ < 0) {
        const int error = connectLocked();
        if (error == 0) break;

        const bool transient = error == ENOENT || error == ECONNREFUSED || error == EINTR;
        if (!transient || std::chrono::steady_clock::now() >= deadline) {
            LOGE_TAG(kTag, "Failed to connect to the SystemUI bridge: {}", strerror(error));
            return false;
        }
        std::this_thread::sleep_for(kRetryInterval);
    }
    return true;
}

std::optional<std::string> EncoreBridge::call(std::string_view command, std::string_view args) {
    std::string request(command);
    if (!args.empty()) {
        request += ' ';
        request += args;
    }
    std::ranges::replace(request, '\n', ' ');
    request += '\n';

    std::lock_guard<std::mutex> lock(mutex_);
    std::string reply;

    // Second attempt only happens after a stale connection (send failed or EOF), never after a timeout.
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (fd_ < 0) {
            if (const int error = connectLocked(); error != 0) {
                LOGW_TAG(kTag, "{}: cannot connect to the SystemUI bridge: {}", command, strerror(error));
                return std::nullopt;
            }
        }

        if (sendAllLocked(request)) {
            switch (readLineLocked(reply)) {
                case ReadResult::Ok:
                    return parseReply(command, reply);
                case ReadResult::Timeout:
                    LOGW_TAG(kTag, "{}: timed out waiting for reply", command);
                    disconnectLocked(); // a late reply would desynchronize the stream
                    return std::nullopt;
                case ReadResult::Closed:
                    break;
            }
        }
        disconnectLocked();
    }

    LOGW_TAG(kTag, "{}: connection lost", command);
    return std::nullopt;
}
