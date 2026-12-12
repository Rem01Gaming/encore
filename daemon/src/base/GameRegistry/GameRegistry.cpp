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

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

#include "GameRegistry.hpp"

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

namespace fs = std::filesystem;

bool GameRegistry::load_from_json(const std::string &filename) {
    if (!fs::exists(filename)) {
        LOGE_TAG("GameRegistry", "{}: File not found", filename);
        return false;
    }

    FILE *fp = fopen(filename.c_str(), "rb");
    if (!fp) {
        LOGE_TAG("GameRegistry", "{}: {}", filename, strerror(errno));
        return false;
    }

    char readBuffer[65536];
    rapidjson::FileReadStream is(fp, readBuffer, sizeof(readBuffer));

    rapidjson::Document doc;
    doc.ParseStream(is);
    fclose(fp);

    if (doc.HasParseError()) {
        LOGE_TAG("GameRegistry", "{}: parse error: {} (Offset: {})",
                 filename, rapidjson::GetParseError_En(doc.GetParseError()), doc.GetErrorOffset());
        return false;
    }

    if (!doc.IsObject()) {
        LOGE_TAG("GameRegistry", "{}: root is not an object", filename);
        return false;
    }

    std::vector <EncoreGameList> new_list;
    new_list.reserve(doc.MemberCount());

    for (auto it = doc.MemberBegin(); it != doc.MemberEnd(); ++it) {
        if (!it->name.IsString()) {
            LOGE_TAG("GameRegistry", "Skipping non-string key in gamelist");
            continue;
        }

        if (!it->value.IsObject()) {
            LOGE_TAG("GameRegistry", "Value for {} is not an object, skipping", it->name.GetString());
            continue;
        }

        const rapidjson::Value &game_obj = it->value;
        EncoreGameList game;
        game.package_name = it->name.GetString();

        if (game.package_name.empty()) {
            LOGE_TAG("GameRegistry", "Empty package name found, skipping");
            continue;
        }

        // Missing or invalid preset falls back to performance, which is what entries
        // written before presets existed (lite_mode/enable_dnd only) always meant.
        game.preset = Preset::Performance;
        if (game_obj.HasMember("preset")) {
            if (!game_obj["preset"].IsString() ||
                !preset_from_string(game_obj["preset"].GetString(), game.preset)) {
                LOGW_TAG("GameRegistry", "Invalid preset for {}, using performance", game.package_name);
                game.preset = Preset::Performance;
            }
        }

        if (game_obj.HasMember("lite_mode") && game_obj["lite_mode"].IsBool()) {
            game.lite_mode = game_obj["lite_mode"].GetBool();
        } else {
            game.lite_mode = false;
        }

        if (game_obj.HasMember("enable_dnd") && game_obj["enable_dnd"].IsBool()) {
            game.enable_dnd = game_obj["enable_dnd"].GetBool();
        } else {
            game.enable_dnd = false;
        }

        new_list.push_back(std::move(game));
    }

    update_gamelist(new_list);
    LOGI_TAG("GameRegistry", "Loaded gamelist from {}", filename);
    return true;
}

bool GameRegistry::populate_from_base(const std::string &gamelist, const std::string &baselist) {
    auto IsAppInstalled = [](const std::string &package_name) -> bool {
        std::string path = "/data/data/";
        path += package_name;
        return (access(path.c_str(), F_OK) == 0);
    };

    std::ifstream base_file(baselist);
    if (!base_file.is_open()) {
        LOGE_TAG("GameRegistry", "Failed to open base gamelist: {}", baselist);
        return false;
    }

    std::vector <EncoreGameList> game_list;
    std::string package_name;

    while (std::getline(base_file, package_name)) {
        package_name.erase(package_name.find_last_not_of(" \t\r\n") + 1);
        if (package_name.empty()) continue;

        if (IsAppInstalled(package_name)) {
            EncoreGameList game;
            game.package_name = std::move(package_name);
            game.preset = Preset::Performance;
            game.lite_mode = false;
            game.enable_dnd = false;
            game_list.push_back(std::move(game));
        }
    }

    base_file.close();

    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType &allocator = doc.GetAllocator();

    for (const auto &game: game_list) {
        rapidjson::Value game_obj(rapidjson::kObjectType);
        game_obj.AddMember("preset", rapidjson::StringRef(preset_to_string(game.preset)), allocator);
        game_obj.AddMember("lite_mode", game.lite_mode, allocator);
        game_obj.AddMember("enable_dnd", game.enable_dnd, allocator);

        rapidjson::Value key(game.package_name.c_str(), allocator);
        doc.AddMember(key, game_obj, allocator);
    }

    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter <rapidjson::StringBuffer> writer(buffer);
    writer.SetIndent(' ', 2);
    doc.Accept(writer);

    std::ofstream output_file(gamelist);
    if (!output_file.is_open()) {
        LOGE_TAG("GameRegistry", "Failed to create gamelist: {}", gamelist);
        return false;
    }

    output_file << buffer.GetString();
    output_file.close();

    LOGI_TAG("GameRegistry", "Populated gamelist JSON with {} games", game_list.size());
    return true;
}

void GameRegistry::update_gamelist(const std::vector <EncoreGameList> &new_list) {
    std::lock_guard <std::mutex> lock(mutex_);

    game_packages_.clear();
    game_packages_.reserve(new_list.size());

    for (const auto &game: new_list) {
        if (validate_game_entry(game)) {
            game_packages_.push_back(game);
        }
    }

    std::sort(game_packages_.begin(), game_packages_.end(),
              [](const EncoreGameList &a, const EncoreGameList &b) {
                  return a.package_name < b.package_name;
              });

    LOGI_TAG("GameRegistry", "Updated registry with {} games", game_packages_.size());
}

std::optional <EncoreGameList> GameRegistry::find_game(const std::string &package_name) const {
    std::lock_guard <std::mutex> lock(mutex_);

    auto it = std::lower_bound(game_packages_.begin(), game_packages_.end(), package_name,
                               [](const EncoreGameList &game, const std::string &name) {
                                   return game.package_name < name;
                               });

    if (it != game_packages_.end() && it->package_name == package_name) {
        return *it; // copied while the lock is held, safe against concurrent reloads
    }

    return std::nullopt;
}

bool GameRegistry::is_game_registered(const std::string &package_name) const {
    return find_game(package_name).has_value();
}

size_t GameRegistry::size() const {
    std::lock_guard <std::mutex> lock(mutex_);
    return game_packages_.size();
}

std::vector <std::string> GameRegistry::get_all_package_names() const {
    std::lock_guard <std::mutex> lock(mutex_);
    std::vector <std::string> packages;
    packages.reserve(game_packages_.size());

    for (const auto &game: game_packages_) {
        packages.push_back(game.package_name);
    }

    return packages;
}

bool GameRegistry::validate_game_entry(const EncoreGameList &game) const {
    if (game.package_name.empty()) {
        LOGW_TAG("GameRegistry", "Skipping game with empty package name");
        return false;
    }

    return true;
}
