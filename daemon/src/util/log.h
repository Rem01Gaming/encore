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

#ifndef ENCORE_UTIL_LOG_H_
#define ENCORE_UTIL_LOG_H_

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include "util/paths.h"

namespace encore {
namespace logging {

// Initializes the process-wide file logger. Exits the process if the log file
// cannot be opened.
inline std::shared_ptr<spdlog::logger>& MutableLogger() {
  static std::shared_ptr<spdlog::logger> logger;
  return logger;
}

inline void Init(const std::string& log_path = kLogFile) {
  try {
    auto logger = spdlog::basic_logger_mt("Encore", log_path);
    logger->set_pattern("%Y-%m-%d %H:%M:%S.%e %L %v");
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::info);
    MutableLogger() = std::move(logger);
  } catch (const spdlog::spdlog_ex& ex) {
    std::fprintf(stderr, "logging init failed: %s\n", ex.what());
    std::exit(EXIT_FAILURE);
  }
}

// Returns the logger, initializing it with the default path on first use.
inline std::shared_ptr<spdlog::logger> Get() {
  if (!MutableLogger()) Init();
  return MutableLogger();
}

// Forces buffered messages to disk.
inline void Flush() {
  if (MutableLogger()) MutableLogger()->flush();
}

}  // namespace logging
}  // namespace encore

#define ENCORE_LOG_IMPL(LEVEL, TAG, ...)                              \
  ::encore::logging::Get()->log(                                      \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, LEVEL, \
      "{}: {}", TAG, fmt::format(__VA_ARGS__))

#define LOGT_TAG(TAG, ...) \
  ENCORE_LOG_IMPL(spdlog::level::trace, TAG, __VA_ARGS__)
#define LOGD_TAG(TAG, ...) \
  ENCORE_LOG_IMPL(spdlog::level::debug, TAG, __VA_ARGS__)
#define LOGI_TAG(TAG, ...) \
  ENCORE_LOG_IMPL(spdlog::level::info, TAG, __VA_ARGS__)
#define LOGW_TAG(TAG, ...) \
  ENCORE_LOG_IMPL(spdlog::level::warn, TAG, __VA_ARGS__)
#define LOGE_TAG(TAG, ...) ENCORE_LOG_IMPL(spdlog::level::err, TAG, __VA_ARGS__)
#define LOGC_TAG(TAG, ...) \
  ENCORE_LOG_IMPL(spdlog::level::critical, TAG, __VA_ARGS__)

#define LOGT(...) LOGT_TAG(::encore::kLogTag, __VA_ARGS__)
#define LOGD(...) LOGD_TAG(::encore::kLogTag, __VA_ARGS__)
#define LOGI(...) LOGI_TAG(::encore::kLogTag, __VA_ARGS__)
#define LOGW(...) LOGW_TAG(::encore::kLogTag, __VA_ARGS__)
#define LOGE(...) LOGE_TAG(::encore::kLogTag, __VA_ARGS__)
#define LOGC(...) LOGC_TAG(::encore::kLogTag, __VA_ARGS__)

namespace encore {
namespace logging {

// Maps the config's 0-5 verbosity (0 = critical ... 5 = trace) to a spdlog
// level. Unknown values map to info.
inline spdlog::level::level_enum LevelFromConfig(int level) {
  switch (level) {
    case 0:
      return spdlog::level::critical;
    case 1:
      return spdlog::level::err;
    case 2:
      return spdlog::level::warn;
    case 3:
      return spdlog::level::info;
    case 4:
      return spdlog::level::debug;
    case 5:
      return spdlog::level::trace;
    default:
      return spdlog::level::info;
  }
}

// Applies a config verbosity level. No-op if it is already in effect.
inline void SetLevel(int level) {
  static int previous_level = 3;
  if (previous_level == level) return;
  previous_level = level;
  const auto spdlog_level = LevelFromConfig(level);
  Get()->set_level(spdlog_level);
  LOGI_TAG("logging", "Log level changed to {}",
           spdlog::level::to_string_view(spdlog_level));
}

}  // namespace logging
}  // namespace encore

#endif  // ENCORE_UTIL_LOG_H_
