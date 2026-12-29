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

#include "cli/fas_commands.h"

#include <sys/utsname.h>
#include <unistd.h>

#include <cctype>
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <string_view>

#include "fas/recorder.h"
#include "platform/cpu/cpu_control.h"
#include "platform/gpu/gpu_control.h"
#include "platform/thermal/thermal_monitor.h"
#include "util/paths.h"

namespace encore {
namespace cli {
namespace {

volatile std::sig_atomic_t g_stop = 0;

void HandleStop(int) { g_stop = 1; }

void PrintHelp(const std::string& program) {
  std::cout
      << "Usage: " << program << " fas <SUBCOMMAND>\n\n"
      << "Subcommands:\n"
      << "  status               Check the FAS kernel module\n"
      << "  record <pid> [-o <file>] [-d <seconds>]\n"
      << "                       Attach to a game and save FAS data to CSV\n\n"
      << "Arguments:\n"
      << "  <pid>                PID of a running game process\n"
      << "  -o <file>            Output file (default: /sdcard/Download/...)\n"
      << "  -d <seconds>         Stop after this long (default: until CTRL+C "
         "or game exit)\n";
}

int Status() {
  utsname info{};
  const std::string ko = std::string(kModulePath) + "/encore_fas.ko";
  std::cout << "Kernel:      " << (uname(&info) == 0 ? info.release : "unknown")
            << '\n'
            << "Module file: "
            << (access(ko.c_str(), F_OK) == 0 ? ko : "not installed") << '\n'
            << "Loaded:      "
            << (access("/sys/module/encore_fas", F_OK) == 0 ? "yes" : "no")
            << '\n';

  fas_version version{};
  std::string error;
  const int fd = fas::OpenDevice(version, error);
  if (fd < 0) {
    std::cout << "Device:      unavailable (" << error << ")\n";
    return EXIT_FAILURE;
  }
  close(fd);
  std::cout << "Device:      ready (version " << version.version << ", ABI "
            << version.abi << ", " << version.queue_records << " records)\n"
            << "Sched stats: "
            << ((version.caps & FAS_CAP_SCHED_COUNTERS) != 0 ? "yes" : "no")
            << '\n';
  return EXIT_SUCCESS;
}

std::string DefaultOutput(const std::string& target) {
  std::string name;
  for (const char c : target) {
    name += (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '.')
                ? c
                : '_';
  }
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_r(&now, &tm);
  char stamp[32] = {};
  std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &tm);
  return "/sdcard/Download/encore_fas_" + name + "_" + stamp + ".csv";
}

int Record(const std::string& program, int argc, char* argv[]) {
  std::string target;
  std::string output;
  unsigned seconds = 0;
  for (int i = 0; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "-o" && i + 1 < argc) {
      output = argv[++i];
    } else if (arg == "-d" && i + 1 < argc) {
      const std::string_view value = argv[++i];
      const char* end = value.data() + value.size();
      const auto [ptr, ec] = std::from_chars(value.data(), end, seconds);
      if (ec != std::errc{} || ptr != end || seconds == 0) {
        std::cerr << "ERROR: Invalid duration: " << value << '\n';
        return EXIT_FAILURE;
      }
    } else if (target.empty() && !arg.starts_with('-')) {
      target = arg;
    } else {
      PrintHelp(program);
      return EXIT_FAILURE;
    }
  }
  if (target.empty()) {
    PrintHelp(program);
    return EXIT_FAILURE;
  }

  pid_t pid = -1;
  const char* end = target.data() + target.size();
  const auto [ptr, ec] = std::from_chars(target.data(), end, pid);
  if (ec != std::errc{} || ptr != end || pid <= 0) {
    std::cerr << "ERROR: Invalid PID: " << target << '\n';
    return EXIT_FAILURE;
  }
  if (output.empty()) output = DefaultOutput(target);

  fas_version version{};
  std::string error;
  const int fd = fas::OpenDevice(version, error);
  if (fd < 0) {
    std::cerr << "ERROR: " << error << ". Run '" << program
              << " fas status'.\n";
    return EXIT_FAILURE;
  }
  close(fd);

  std::ofstream out(output, std::ios::trunc);
  if (!out) {
    std::cerr << "ERROR: Cannot write " << output << '\n';
    return EXIT_FAILURE;
  }

  struct sigaction action{};
  action.sa_handler = HandleStop;
  sigemptyset(&action.sa_mask);
  sigaction(SIGINT, &action, nullptr);
  sigaction(SIGTERM, &action, nullptr);
  sigaction(SIGHUP, &action, nullptr);

  std::cout << "Recording PID " << pid << " to " << output
            << "\nPress CTRL+C to stop." << std::endl;

  // This is a separate process from the daemon, so it opens its own nodes.
  if (!ThermalMonitor::Get().initialize()) {
    std::cerr << "WARNING: Temperatures are unavailable.\n";
  }
  if (!CpuControl::Get().initialize(CpuControl::Access::kReadOnly)) {
    std::cerr << "WARNING: CPU frequencies are unavailable.\n";
  }
  if (!GpuControl::Get().initialize(GpuControl::Access::kReadOnly)) {
    std::cerr << "WARNING: GPU data is unavailable.\n";
  }

  fas::Stats stats;
  const bool ok = fas::Record(pid, out, seconds, g_stop, stats, error);
  if (!ok) std::cerr << "ERROR: " << error << '\n';
  if (stats.target_exited) std::cout << "Target exited.\n";
  std::cout << "Saved " << stats.events << " events (" << stats.frames
            << " frames, " << stats.lost << " lost)\n";
  if (ok && stats.frames == 0) {
    std::cerr << "WARNING: No frames captured. Keep the game in the "
                 "foreground while recording.\n";
  }
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

}  // namespace

int RunFas(const std::string& program, int argc, char* argv[]) {
  const std::string_view sub = argc >= 2 ? argv[1] : "";
  if (sub == "-h" || sub == "--help") {
    PrintHelp(program);
    return EXIT_SUCCESS;
  }
  if (sub == "status" && argc == 2) return Status();
  if (sub == "record") return Record(program, argc - 2, argv + 2);
  PrintHelp(program);
  return EXIT_FAILURE;
}

}  // namespace cli
}  // namespace encore
