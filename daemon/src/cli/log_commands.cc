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

#include "cli/log_commands.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>
#include <vector>

namespace encore {
namespace cli {
namespace {

namespace fs = std::filesystem;

constexpr char kClearScreen[] = "\033[H\033[2J\033[3J";
constexpr char kReset[] = "\033[0m";

std::string GetProperty(const char* name) {
  char value[PROP_VALUE_MAX] = {};
  __system_property_get(name, value);
  return value;
}

std::string SocName(const LogPaths& paths) {
  constexpr std::array kNames = {"MediaTek", "Snapdragon", "Exynos", "Unisoc",
                                 "Tensor",   "Intel",      "Tegra",  "Kirin"};
  std::ifstream file(paths.config_dir + "/soc_recognition");
  int id = 0;
  if (!(file >> id) || id < 1 || id > static_cast<int>(kNames.size())) {
    return "Unknown";
  }
  return kNames[id - 1];
}

std::string Kernel() {
  utsname info{};
  if (uname(&info) != 0) return "Unknown";
  return std::string(info.release) + " " + info.machine;
}

void AppendFile(const fs::path& from, std::ostream& out) {
  std::ifstream in(from, std::ios::binary);
  std::array<char, 4096> buffer;
  while (in.read(buffer.data(), buffer.size()) || in.gcount() > 0) {
    out.write(buffer.data(), in.gcount());
  }
}

void CopyIfExists(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  if (!fs::is_regular_file(from, ec)) return;
  std::ofstream out(to, std::ios::binary);
  AppendFile(from, out);
}

bool Run(const std::vector<std::string>& args,
         const std::string& stdout_path = "") {
  std::vector<char*> argv;
  for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
  argv.push_back(nullptr);

  const pid_t pid = fork();
  if (pid == -1) return false;
  if (pid == 0) {
    if (!stdout_path.empty()) {
      const int fd =
          open(stdout_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (fd == -1 || dup2(fd, STDOUT_FILENO) == -1) _exit(127);
      close(fd);
    }
    execvp(argv[0], argv.data());
    _exit(127);
  }

  int status = 0;
  while (waitpid(pid, &status, 0) == -1) {
    if (errno != EINTR) return false;
  }
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void WriteDaemonLog(const fs::path& to, const std::string& module_version,
                    const LogPaths& paths) {
  std::ofstream out(to, std::ios::binary);
  out << "*****************************************************\n"
      << "Encore Tweaks Log\n"
      << "Module Version: " << module_version << '\n'
      << "Chipset: " << SocName(paths) << ' '
      << GetProperty("ro.board.platform") << '\n'
      << "Fingerprint: " << GetProperty("ro.build.fingerprint") << '\n'
      << "Android SDK: " << GetProperty("ro.build.version.sdk") << '\n'
      << "Kernel: " << Kernel() << '\n'
      << "*****************************************************\n\n";
  AppendFile(paths.log_file, out);
}

void CopyDirectory(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  fs::create_directories(to, ec);
  for (fs::directory_iterator it(from, ec), end; !ec && it != end;
       it.increment(ec)) {
    CopyIfExists(it->path(), to / it->path().filename());
  }
}

std::string ArchiveName() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
  localtime_r(&now, &local);
  char name[64];
  std::strftime(name, sizeof(name), "encore_bugreport_%Y-%m-%d_%H_%M.tar.gz",
                &local);
  return name;
}

volatile std::sig_atomic_t g_interrupted = 0;

void OnInterrupt(int) { g_interrupted = 1; }

off_t TailOffset(int fd, int count) {
  const off_t size = lseek(fd, 0, SEEK_END);
  if (size <= 0) return 0;
  const off_t start = std::max<off_t>(0, size - 65536);
  std::string data(static_cast<size_t>(size - start), '\0');
  const ssize_t length = pread(fd, data.data(), data.size(), start);
  if (length <= 0) return size;
  data.resize(static_cast<size_t>(length));

  int seen = 0;
  for (size_t i = data.size() - 1; i > 0; --i) {
    if (data[i - 1] == '\n' && ++seen == count) {
      return start + static_cast<off_t>(i);
    }
  }
  return start;
}

void PrintNewLines(int fd, std::string& pending) {
  std::array<char, 4096> buffer;
  ssize_t length = 0;
  while (!g_interrupted &&
         (length = read(fd, buffer.data(), buffer.size())) > 0) {
    pending.append(buffer.data(), static_cast<size_t>(length));
    size_t begin = 0;
    for (size_t end; (end = pending.find('\n', begin)) != std::string::npos;
         begin = end + 1) {
      std::cout << FormatLogLine(
                       std::string_view(pending).substr(begin, end - begin))
                << '\n';
    }
    pending.erase(0, begin);
  }
  std::cout.flush();
}

}  // namespace

std::string FormatLogLine(std::string_view line) {
  // "YYYY-MM-DD HH:MM:SS.mmm L message"
  if (line.size() < 26 || line[4] != '-' || line[23] != ' ' ||
      line[25] != ' ') {
    return std::string(line);
  }

  const char level = line[24];
  const char* color = kReset;
  if (level == 'W') color = "\033[1;33m";
  if (level == 'E' || level == 'C') color = "\033[1;31m";

  std::string result = "\033[1;32m";
  result.append(line.substr(0, 23)).append(kReset).append(" ");
  result.append(color).append(line.substr(24)).append(kReset);
  return result;
}

int SaveLogs(const std::string& module_version, const LogPaths& paths) {
  std::error_code ec;
  fs::create_directories(paths.output_dir, ec);
  if (ec) {
    std::cerr << "ERROR: Could not create " << paths.output_dir << ": "
              << ec.message() << '\n';
    return EXIT_FAILURE;
  }

  std::string staging = paths.config_dir + "/encore_bugreport_XXXXXX";
  if (mkdtemp(staging.data()) == nullptr) {
    std::cerr << "ERROR: Could not create a temporary directory in "
              << paths.config_dir << '\n';
    return EXIT_FAILURE;
  }
  const fs::path dir = staging;

  WriteDaemonLog(dir / "encore.log", module_version, paths);
  CopyIfExists(paths.config_dir + "/sysmon.log", dir / "sysmon.log");
  CopyDirectory(paths.pstore_dir, dir / "pstore");
  CopyDirectory(paths.config_dir + "/fas_data", dir / "fas_data");

  if (!Run({"logcat", "-b", "main,system,crash", "-d", "-v", "threadtime", "-v",
            "year"},
           (dir / "logcat.log").string())) {
    std::cerr << "WARNING: Could not collect logcat\n";
  }

  const std::string archive = paths.output_dir + "/" + ArchiveName();
  const bool packed = Run({"tar", "-czf", archive, "-C", staging, "."});
  fs::remove_all(dir, ec);

  if (!packed) {
    fs::remove(archive, ec);
    std::cerr << "ERROR: Could not write " << archive << '\n';
    return EXIT_FAILURE;
  }

  std::cout << archive << '\n';
  return EXIT_SUCCESS;
}

int ViewLog(const std::string& module_version, const LogPaths& paths) {
  int fd = open(paths.log_file.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd == -1) {
    std::cerr << "ERROR: Could not open " << paths.log_file << '\n';
    return EXIT_FAILURE;
  }

  struct sigaction action{};
  action.sa_handler = OnInterrupt;
  sigemptyset(&action.sa_mask);
  sigaction(SIGINT, &action, nullptr);
  g_interrupted = 0;

  std::cout
      << kClearScreen
      << "\033[1;36m┌────────────────────────────────────────────┐\n"
      << "│          \033[1;37mEncore Tweaks Log Viewer\033[1;36m          │\n"
      << "└────────────────────────────────────────────┘\033[0m\n\n"
      << "\033[1;32mModule Version:\033[0m " << module_version << '\n'
      << "\033[1;32mChipset:\033[0m        " << SocName(paths) << ' '
      << GetProperty("ro.board.platform") << '\n'
      << "\033[1;32mFingerprint:\033[0m    "
      << GetProperty("ro.build.fingerprint") << '\n'
      << "\033[1;32mAndroid SDK:\033[0m    "
      << GetProperty("ro.build.version.sdk") << '\n'
      << "\033[1;32mKernel:\033[0m         " << Kernel() << "\n\n"
      << "\033[1;33m[Log Stream Started — press CTRL+C to exit]\033[0m\n\n";

  lseek(fd, TailOffset(fd, 10), SEEK_SET);
  std::string pending;
  while (!g_interrupted) {
    PrintNewLines(fd, pending);

    struct stat opened{};
    struct stat current{};
    if (fstat(fd, &opened) == 0 &&
        stat(paths.log_file.c_str(), &current) == 0) {
      if (opened.st_ino != current.st_ino || opened.st_dev != current.st_dev) {
        const int next = open(paths.log_file.c_str(), O_RDONLY | O_CLOEXEC);
        if (next != -1) {
          PrintNewLines(fd, pending);
          close(fd);
          fd = next;
          pending.clear();
          continue;
        }
      } else if (opened.st_size < lseek(fd, 0, SEEK_CUR)) {
        lseek(fd, 0, SEEK_SET);
        pending.clear();
        continue;
      }
    }
    usleep(250 * 1000);
  }

  close(fd);
  std::cout << kClearScreen << std::flush;
  return EXIT_SUCCESS;
}

}  // namespace cli
}  // namespace encore
