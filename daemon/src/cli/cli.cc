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

#include "cli/cli.h"

#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "app/daemon.h"
#include "cli/fas_commands.h"
#include "cli/log_commands.h"
#include "data/game_registry.h"
#include "platform/input/volume_key.h"
#include "util/paths.h"

namespace encore {
namespace cli {
namespace {

constexpr char kRed[] = "\033[31m";
constexpr char kYellow[] = "\033[33m";
constexpr char kReset[] = "\033[0m";

std::string GetModuleVersion() {
  std::ifstream prop_file(kModulePropFile);
  std::string version = "unknown";
  if (!prop_file.is_open()) {
    std::cerr << kYellow << "ERROR:" << kReset << " Could not open "
              << kModulePropFile << '\n';
    return version;
  }

  constexpr char kPrefix[] = "version=";
  std::string line;
  while (std::getline(prop_file, line)) {
    if (line.rfind(kPrefix, 0) != 0) continue;
    version = line.substr(sizeof(kPrefix) - 1);
    // Remove quotes if present.
    if (version.size() >= 2 && version.front() == '"' &&
        version.back() == '"') {
      version = version.substr(1, version.size() - 2);
    }
    break;
  }
  return version;
}

int RunVersion() {
  std::cout << "Encore Tweaks " << GetModuleVersion() << '\n';
  std::cout << "Built on " << __TIME__ << " " << __DATE__ << '\n';
  return EXIT_SUCCESS;
}

int RunSetupGamelist(const std::string& base_file_path) {
  if (!GameRegistry::PopulateFromBase(kGamelistFile, base_file_path)) {
    std::cerr << kRed << "ERROR:" << kReset << " Failed to setup gamelist from "
              << base_file_path << '\n';
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int RunCheckGamelist() {
  if (access(kGamelistFile, F_OK) != 0) {
    std::cerr << kYellow << "ERROR:" << kReset << " " << kGamelistFile
              << " does not exist\n";
    return EXIT_FAILURE;
  }

  GameRegistry registry;
  if (!registry.LoadFromJson(kGamelistFile)) {
    std::cerr << kRed << "ERROR:" << kReset << " Failed to parse "
              << kGamelistFile << '\n';
    return EXIT_FAILURE;
  }

  // stderr output is intentional for module installation
  std::cerr << kGamelistFile << " is valid\n";
  std::cerr << "Registered games: " << registry.Size() << '\n';
  return EXIT_SUCCESS;
}

int RunVolumeKeySelector() {
  switch (WaitForVolumeKey()) {
    case VolumeKey::kVolumeUp:
      return 0;
    case VolumeKey::kVolumeDown:
      return 1;
    case VolumeKey::kNone:
    default:
      return EXIT_FAILURE;
  }
}

void PrintUsage(const std::string& program) {
  std::cout
      << "Encore Tweaks CLI\n\n"
      << "Usage: " << program << " <COMMAND> [OPTIONS]\n\n"
      << "Commands:\n"
      << "  daemon               Start Encore Tweaks daemon\n"
      << "  setup_gamelist       Setup initial gamelist from base file\n"
      << "  check_gamelist       Validate gamelist file\n"
      << "  volume_key_selector  Wait for a volume key press (0=up, 1=down)\n"
      << "  save_logs            Save logs and logcat to /sdcard/Download\n"
      << "  view_log             Follow the daemon log\n"
      << "  fas                  Check the FAS module and record frame data\n"
      << "  version              Show version information\n"
      << "\nGlobal Options:\n"
      << "  -h, --help           Show this help message\n"
      << "  -V, --version        Show version information\n"
      << "\nRun '" << program
      << " <COMMAND> --help' for more information on a command.\n";
}

void PrintDaemonHelp(const std::string& program) {
  std::cout << "Usage: " << program << " daemon\n\n"
            << "Start the Encore Tweaks background daemon.\n";
}

void PrintSetupGamelistHelp(const std::string& program) {
  std::cout << "Usage: " << program << " setup_gamelist <base_file_path>\n\n"
            << "Setup initial gamelist from a base file.\n\n"
            << "Arguments:\n"
            << "  <base_file_path>     Path to the base gamelist JSON file\n";
}

void PrintCheckGamelistHelp(const std::string& program) {
  std::cout << "Usage: " << program << " check_gamelist\n\n"
            << "Validate the gamelist file and print registered games count.\n";
}

void PrintVolumeKeySelectorHelp(const std::string& program) {
  std::cout << "Usage: " << program << " volume_key_selector\n\n"
            << "Wait for a volume key press and return its selection.\n\n"
            << "Exit codes:\n"
            << "  0    Volume Up pressed\n"
            << "  1    Volume Down pressed\n"
            << "  >1   Failed to read input devices\n";
}

void PrintSaveLogsHelp(const std::string& program) {
  std::cout << "Usage: " << program << " save_logs\n\n"
            << "Save the daemon log, logcat and pstore to an archive in\n"
            << "/sdcard/Download and print its path.\n";
}

void PrintViewLogHelp(const std::string& program) {
  std::cout << "Usage: " << program << " view_log\n\n"
            << "Follow the daemon log. Press CTRL+C to exit.\n";
}

}  // namespace

int Main(int argc, char* argv[]) {
  if (getuid() != 0) {
    std::cerr << kRed << "ERROR:" << kReset
              << " Please run this program as root\n";
    return EXIT_FAILURE;
  }
  if (argc == 0 || argv[0] == nullptr) return EXIT_FAILURE;

  const std::string program = std::filesystem::path(argv[0]).stem().string();
  if (argc < 2) {
    PrintUsage(program);
    return EXIT_FAILURE;
  }

  const std::string command = argv[1];
  const bool wants_help = argc >= 3 && (std::string(argv[2]) == "-h" ||
                                        std::string(argv[2]) == "--help");

  if (command == "-h" || command == "--help") {
    PrintUsage(program);
    return EXIT_SUCCESS;
  }

  if (command == "-V" || command == "--version" || command == "version") {
    return RunVersion();
  }

  if (command == "daemon") {
    if (wants_help) {
      PrintDaemonHelp(program);
      return EXIT_SUCCESS;
    }
    Daemon daemon;
    return daemon.Run();
  }

  if (command == "setup_gamelist") {
    if (wants_help) {
      PrintSetupGamelistHelp(program);
      return EXIT_SUCCESS;
    }
    if (argc != 3) {
      std::cerr << kRed << "ERROR:" << kReset << " Invalid arguments.\n";
      PrintSetupGamelistHelp(program);
      return EXIT_FAILURE;
    }

    return RunSetupGamelist(argv[2]);
  }

  if (command == "volume_key_selector") {
    if (wants_help) {
      PrintVolumeKeySelectorHelp(program);
      return EXIT_SUCCESS;
    }
    return RunVolumeKeySelector();
  }

  if (command == "save_logs") {
    if (wants_help) {
      PrintSaveLogsHelp(program);
      return EXIT_SUCCESS;
    }
    return SaveLogs(GetModuleVersion());
  }

  if (command == "view_log") {
    if (wants_help) {
      PrintViewLogHelp(program);
      return EXIT_SUCCESS;
    }
    return ViewLog(GetModuleVersion());
  }

  if (command == "fas") {
    return RunFas(program, argc - 1, argv + 1);
  }

  if (command == "check_gamelist") {
    if (wants_help) {
      PrintCheckGamelistHelp(program);
      return EXIT_SUCCESS;
    }
    return RunCheckGamelist();
  }

  std::cerr << kRed << "ERROR:" << kReset << " Unknown command: " << command
            << '\n';
  std::cerr << "See '" << program << " --help' for available commands.\n";
  return EXIT_FAILURE;
}

}  // namespace cli
}  // namespace encore
