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

#ifndef ENCORE_PLATFORM_SYSTEM_SYSTEM_UTIL_H_
#define ENCORE_PLATFORM_SYSTEM_SYSTEM_UTIL_H_

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "util/log.h"
#include "util/paths.h"

namespace encore {

/**
 * @brief  Fetches PID of a process.
 * @param  target_name: The package name.
 * @param  strict: Strict matching mode. If true, "com.mobile.legends" will NOT
 * match "com.mobile.legends:UnityKillsMe"
 * @return The PID of the package if found, otherwise 0.
 */
[[nodiscard]] pid_t Pidof(std::string_view target_name, bool strict = true);

/**
 * @brief Retrieves the UID of a given package name by checking its data
 * directory.
 *
 * @param package_name The package name of the application (e.g., "com.termux").
 * @return The UID of the package if found, otherwise 0.
 */
[[nodiscard]] uid_t GetUidByPackageName(const std::string& package_name);

/**
 * @brief Posts a notification via shell.
 *
 * @param message The message content of the notification.
 * @note It is only intended for use in an Android environment.
 */
void Notify(const char* message);

/**
 * @brief Sets the do not disturb mode via shell.
 *
 * @param do_not_disturb True to enable DND mode, false to disable.
 * @note It is only intended for use in an Android environment.
 */
void SetDoNotDisturb(bool do_not_disturb);

}  // namespace encore

#endif  // ENCORE_PLATFORM_SYSTEM_SYSTEM_UTIL_H_
