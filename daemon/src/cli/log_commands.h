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

#ifndef ENCORE_CLI_LOG_COMMANDS_H_
#define ENCORE_CLI_LOG_COMMANDS_H_

#include <string>
#include <string_view>

#include "util/paths.h"

namespace encore {
namespace cli {

struct LogPaths {
  std::string config_dir = kConfigDir;
  std::string log_file = kLogFile;
  std::string pstore_dir = "/sys/fs/pstore";
  std::string output_dir = "/sdcard/Download";
};

int SaveLogs(const std::string& module_version, const LogPaths& paths = {});

int ViewLog(const std::string& module_version, const LogPaths& paths = {});

std::string FormatLogLine(std::string_view line);

}  // namespace cli
}  // namespace encore

#endif  // ENCORE_CLI_LOG_COMMANDS_H_
