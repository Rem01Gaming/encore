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

#ifndef ENCORE_PLATFORM_SYSFS_H_
#define ENCORE_PLATFORM_SYSFS_H_

#include <fcntl.h>
#include <sys/stat.h>

#include <cerrno>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "platform/unique_fd.h"

// Kernel node access through cached file descriptors, shared by CPU and GPU
// control.
namespace encore {
namespace sysfs {

inline UniqueFd OpenRead(const std::string& path) {
  return UniqueFd(open(path.c_str(), O_RDONLY | O_CLOEXEC));
}

inline UniqueFd OpenWrite(const std::string& path) {
  int fd = open(path.c_str(), O_WRONLY | O_CLOEXEC);
  struct stat info{};
  if (fd < 0 && errno == EACCES && stat(path.c_str(), &info) == 0 &&
      chmod(path.c_str(), (info.st_mode & 07777) | S_IWUSR) == 0) {
    fd = open(path.c_str(), O_WRONLY | O_CLOEXEC);
    chmod(path.c_str(), info.st_mode & 07777);
  }
  return UniqueFd(fd);
}

inline std::string Read(const UniqueFd& fd) {
  if (fd.get() < 0) return {};
  char buffer[8192];
  ssize_t size;
  do {
    size = pread(fd.get(), buffer, sizeof(buffer), 0);
  } while (size < 0 && errno == EINTR);
  return size > 0 ? std::string(buffer, static_cast<std::size_t>(size))
                  : std::string();
}

inline bool Write(const UniqueFd& fd, std::string_view value) {
  if (fd.get() < 0) return false;
  const std::string line = std::string(value) + '\n';
  ssize_t size;
  do {
    size = pwrite(fd.get(), line.data(), line.size(), 0);
  } while (size < 0 && errno == EINTR);
  return size == static_cast<ssize_t>(line.size());
}

template <typename T>
std::vector<T> ReadList(const UniqueFd& fd) {
  const std::string text = Read(fd);
  std::istringstream line(text.substr(0, text.find('\n')));
  std::vector<T> values;
  for (T value; line >> value;) values.push_back(value);
  return values;
}

}  // namespace sysfs
}  // namespace encore

#endif  // ENCORE_PLATFORM_SYSFS_H_
