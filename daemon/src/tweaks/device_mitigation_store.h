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

#ifndef ENCORE_TWEAKS_DEVICE_MITIGATION_STORE_H_
#define ENCORE_TWEAKS_DEVICE_MITIGATION_STORE_H_

#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <rapidjson/document.h>

#include "util/log.h"
#include "util/paths.h"

namespace encore {

class DeviceMitigationStore {
 public:
  struct Condition {
    std::string op;  // "regex", "contains", "match"
    std::string value;
  };

  struct DeviceRule {
    std::string name;
    std::string description;
    std::string filter_type;  // "all" or "any"
    std::unordered_set<std::string> items;
    std::unordered_map<std::string, Condition> filter_condition;
  };

  struct DeviceMitigationData {
    std::unordered_set<std::string> default_items;
    std::unordered_map<std::string, DeviceRule> device_rules;
    std::unordered_set<std::string> cached_mitigation_items;
  };

  /**
   * @brief Load device mitigation rules from file
   * @param config_path Path to device mitigation config file
   * @return true if loaded successfully, false otherwise
   */
  bool LoadConfig(const std::string& config_path = kDeviceMitigationFile);

  /**
   * @brief Get all device mitigation items that should be applied
   * @param use_device_mitigation Whether to include default items
   * @return Set of mitigation items to apply
   */
  std::unordered_set<std::string> GetMitigationItems(
      bool use_device_mitigation) const;

  /**
   * @brief Get cached mitigation items
   * @param use_device_mitigation Whether to include default items
   * @return Set of cached mitigation items to apply
   */
  std::unordered_set<std::string> GetCachedMitigationItems(
      bool use_device_mitigation) const;

  /**
   * @brief Check if a device rule matches current device
   * @param rule The device rule to check
   * @return true if rule matches, false otherwise
   */
  bool MatchesRule(const DeviceRule& rule) const;

  /**
   * @brief Get device information for matching
   */
  std::unordered_map<std::string, std::string> GetDeviceInfo() const;

  DeviceMitigationStore() = default;
  DeviceMitigationStore(const DeviceMitigationStore&) = delete;
  DeviceMitigationStore& operator=(const DeviceMitigationStore&) = delete;

 private:
  /**
   * @brief Parse JSON document into device mitigation structure
   */
  bool ParseConfig(const rapidjson::Document& doc);

  /**
   * @brief Check if a condition matches a value
   */
  bool CheckCondition(const Condition& condition,
                      const std::string& value) const;

  mutable std::mutex mutex_;
  DeviceMitigationData data_;
};

}  // namespace encore

#endif  // ENCORE_TWEAKS_DEVICE_MITIGATION_STORE_H_
