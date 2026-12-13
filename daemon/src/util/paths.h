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

#ifndef ENCORE_UTIL_PATHS_H_
#define ENCORE_UTIL_PATHS_H_

namespace encore {

inline constexpr char kNotifyTitle[] = "Encore Tweaks";
inline constexpr char kLogTag[] = "EncoreTweaks";

// Runtime state lives under kConfigDir; the module itself is installed in
// kModulePath by the root manager.
inline constexpr char kConfigDir[] = "/data/adb/.config/encore";
inline constexpr char kModulePath[] = "/data/adb/modules/encore";

inline constexpr char kLogFile[] = "/data/adb/.config/encore/encore.log";
inline constexpr char kProfileModeFile[] =
    "/data/adb/.config/encore/current_profile";
inline constexpr char kConfigFile[] = "/data/adb/.config/encore/config.json";
inline constexpr char kDeviceMitigationFile[] =
    "/data/adb/.config/encore/device_mitigation.json";
inline constexpr char kDefaultCpuGovFile[] =
    "/data/adb/.config/encore/default_cpu_gov";
inline constexpr char kGamelistFile[] =
    "/data/adb/.config/encore/gamelist.json";

inline constexpr char kModulePropFile[] =
    "/data/adb/modules/encore/module.prop";
inline constexpr char kModuleUpdateFile[] = "/data/adb/modules/encore/update";

}  // namespace encore

#endif  // ENCORE_UTIL_PATHS_H_
