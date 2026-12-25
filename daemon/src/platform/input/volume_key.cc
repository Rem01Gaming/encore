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

#include "platform/input/volume_key.h"

#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "util/log.h"

namespace encore {
namespace {

namespace fs = std::filesystem;

bool SupportsVolumeKeys(int fd) {
  uint8_t key_bits[(KEY_MAX + 7) / 8] = {};
  if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(key_bits)), key_bits) < 0) {
    return true;
  }

  auto has_key = [&key_bits](int code) {
    return (key_bits[code / 8] & (1u << (code % 8))) != 0;
  };
  return has_key(KEY_VOLUMEUP) || has_key(KEY_VOLUMEDOWN);
}

}  // namespace

VolumeKey WaitForVolumeKey() {
  std::vector<pollfd> pfds;

  std::error_code ec;
  for (const auto& entry : fs::directory_iterator("/dev/input", ec)) {
    if (ec) break;

    const std::string name = entry.path().filename().string();
    if (name.rfind("event", 0) != 0) continue;

    int fd = open(entry.path().c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;

    if (!SupportsVolumeKeys(fd)) {
      close(fd);
      continue;
    }

    pfds.push_back(pollfd{.fd = fd, .events = POLLIN, .revents = 0});
  }

  if (pfds.empty()) {
    LOGE_TAG("VolumeKey", "No input device with volume keys found");
    return VolumeKey::kNone;
  }

  VolumeKey result = VolumeKey::kNone;
  size_t active = pfds.size();

  while (result == VolumeKey::kNone && active > 0) {
    int ret = poll(pfds.data(), pfds.size(), -1);
    if (ret < 0) {
      if (errno == EINTR) continue;
      LOGE_TAG("VolumeKey", "poll failed: {}", strerror(errno));
      break;
    }

    for (auto& pfd : pfds) {
      if (pfd.fd < 0 || pfd.revents == 0) continue;

      if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        close(pfd.fd);
        pfd.fd = -1;
        --active;
        continue;
      }

      if (!(pfd.revents & POLLIN)) continue;

      struct input_event events[64];
      ssize_t bytes = read(pfd.fd, events, sizeof(events));
      if (bytes < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
        close(pfd.fd);
        pfd.fd = -1;
        --active;
        continue;
      }
      if (bytes == 0) continue;

      const size_t count = static_cast<size_t>(bytes) / sizeof(input_event);
      for (size_t i = 0; i < count; ++i) {
        const struct input_event& ev = events[i];
        if (ev.type != EV_KEY || ev.value != 1) continue;

        if (ev.code == KEY_VOLUMEUP) {
          result = VolumeKey::kVolumeUp;
          break;
        }
        if (ev.code == KEY_VOLUMEDOWN) {
          result = VolumeKey::kVolumeDown;
          break;
        }
      }

      if (result != VolumeKey::kNone) break;
    }
  }

  for (auto& pfd : pfds) {
    if (pfd.fd >= 0) close(pfd.fd);
  }

  return result;
}

}  // namespace encore
