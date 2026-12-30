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

#include <cstdlib>
#include <iostream>
#include <string_view>

#include "fas/recorder.h"
#include "util/paths.h"

namespace encore {
namespace cli {
namespace {

void PrintHelp(const std::string& program) {
  std::cout << "Usage: " << program << " fas <SUBCOMMAND>\n\n"
            << "Subcommands:\n"
            << "  info                 Show FAS kernel module information\n";
}

int Info() {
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

}  // namespace

int RunFas(const std::string& program, int argc, char* argv[]) {
  const std::string_view sub = argc >= 2 ? argv[1] : "";
  if (sub == "-h" || sub == "--help") {
    PrintHelp(program);
    return EXIT_SUCCESS;
  }
  if (sub == "info" && argc == 2) return Info();
  PrintHelp(program);
  return EXIT_FAILURE;
}

}  // namespace cli
}  // namespace encore
