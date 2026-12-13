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

#ifndef ENCORE_DATA_GAME_REGISTRY_H_
#define ENCORE_DATA_GAME_REGISTRY_H_

#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "core/game_entry.h"
#include "util/log.h"

namespace encore {

class GameRegistry {
 private:
  std::vector<GameEntry> game_packages_;
  mutable std::mutex mutex_;

 public:
  bool LoadFromJson(const std::string& filename);
  static bool PopulateFromBase(const std::string& gamelist,
                               const std::string& baselist);
  void UpdateGamelist(const std::vector<GameEntry>& new_list);
  std::optional<GameEntry> FindGame(const std::string& package_name) const;
  bool IsGameRegistered(const std::string& package_name) const;
  size_t Size() const;
  std::vector<std::string> GetAllPackageNames() const;

 private:
  bool ValidateGameEntry(const GameEntry& game) const;
};

}  // namespace encore

#endif  // ENCORE_DATA_GAME_REGISTRY_H_
