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

#pragma once

#include <Profile.hpp>

/**
 * @brief Sets all environment variables for the profiler
 */
void set_profiler_env_vars();

/**
 * @brief Runs the one-time common tweaks at daemon startup.
 */
void run_perfcommon(void);

/**
 * @brief Applies performance profile
 */
void apply_profile(const Profile &profile);
