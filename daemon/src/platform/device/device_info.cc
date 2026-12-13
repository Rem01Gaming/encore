/*
 * Copyright (C) 2026 Rem01Gaming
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

#include "platform/device/device_info.h"

#include <sys/system_properties.h>
#include <sys/utsname.h>

#include <fstream>

#include "util/log.h"

namespace encore {

// --- Public API ---

const std::string& DeviceInfo::GetKernelUname() {
  static const std::string kCached = FetchKernelUname();
  return kCached;
}

const std::string& DeviceInfo::GetSocModel() {
  static const std::string kCached = FetchSocModel();
  return kCached;
}

const std::string& DeviceInfo::GetDeviceModel() {
  static const std::string kCached = FetchDeviceModel();
  return kCached;
}

// --- Private ---

std::string DeviceInfo::FetchKernelUname() {
  struct utsname buffer;
  if (uname(&buffer) != 0) {
    LOGE_TAG("DeviceInfo", "uname failed: {}", strerror(errno));
    return "Unknown";
  }
  return std::string(buffer.release);
}

std::string DeviceInfo::FetchSocModel() {
  std::ifstream file("/proc/device-tree/model");
  if (!file.is_open()) {
    return "Unknown";
  }

  std::string model;
  std::getline(file, model);

  size_t null_pos = model.find('\0');
  if (null_pos != std::string::npos) {
    model = model.substr(0, null_pos);
  }

  model.erase(model.find_last_not_of(" \t\n\r\f\v") + 1);
  return model.empty() ? "Unknown" : model;
}

std::string DeviceInfo::FetchDeviceModel() {
  char prop_value[PROP_VALUE_MAX];
  int len = __system_property_get("ro.product.model", prop_value);

  if (len <= 0) {
    return "Unknown";
  }

  std::string result(prop_value, len);
  size_t end = result.find_last_not_of(" \t\r\n");
  if (end != std::string::npos) {
    result = result.substr(0, end + 1);
  }

  return result.empty() ? "Unknown" : result;
}

}  // namespace encore
