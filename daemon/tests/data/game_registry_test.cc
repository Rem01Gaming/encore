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

#include "data/game_registry.h"

#include <fstream>
#include <string>

#include <gtest/gtest.h>

namespace encore {
namespace {

GameEntry Entry(const std::string& package, Preset preset = Preset::kBalance) {
  GameEntry entry;
  entry.package_name = package;
  entry.preset = preset;
  return entry;
}

std::string WriteTempFile(const std::string& name, const std::string& body) {
  const std::string path = testing::TempDir() + name;
  std::ofstream(path) << body;
  return path;
}

TEST(GameRegistryTest, FindsRegisteredGamesAfterUpdate) {
  GameRegistry registry;
  registry.UpdateGamelist(
      {Entry("com.b", Preset::kPerformance), Entry("com.a")});

  EXPECT_EQ(registry.Size(), 2u);
  EXPECT_TRUE(registry.IsGameRegistered("com.a"));
  ASSERT_TRUE(registry.FindGame("com.b").has_value());
  EXPECT_EQ(registry.FindGame("com.b")->preset, Preset::kPerformance);
  EXPECT_FALSE(registry.FindGame("com.missing").has_value());
}

TEST(GameRegistryTest, UpdateReplacesThePreviousList) {
  GameRegistry registry;
  registry.UpdateGamelist({Entry("com.old")});
  registry.UpdateGamelist({Entry("com.new")});

  EXPECT_FALSE(registry.IsGameRegistered("com.old"));
  EXPECT_TRUE(registry.IsGameRegistered("com.new"));
}

TEST(GameRegistryTest, SkipsEntriesWithoutPackageName) {
  GameRegistry registry;
  registry.UpdateGamelist({Entry(""), Entry("com.ok")});
  EXPECT_EQ(registry.Size(), 1u);
}

TEST(GameRegistryTest, LoadsEntriesFromJson) {
  const std::string path = WriteTempFile("gamelist_ok.json", R"({
    "com.fast": {"preset": "performance", "lite_mode": true, "enable_dnd": true},
    "com.slow": {"preset": "powersave"}
  })");

  GameRegistry registry;
  ASSERT_TRUE(registry.LoadFromJson(path));

  const auto fast = registry.FindGame("com.fast");
  ASSERT_TRUE(fast.has_value());
  EXPECT_EQ(fast->preset, Preset::kPerformance);
  EXPECT_TRUE(fast->lite_mode);
  EXPECT_TRUE(fast->enable_dnd);
  EXPECT_EQ(registry.FindGame("com.slow")->preset, Preset::kPowersave);
}

TEST(GameRegistryTest, MissingOrInvalidPresetFallsBackToPerformance) {
  const std::string path = WriteTempFile("gamelist_preset.json", R"({
    "com.legacy": {"lite_mode": false},
    "com.typo": {"preset": "ludicrous"}
  })");

  GameRegistry registry;
  ASSERT_TRUE(registry.LoadFromJson(path));
  EXPECT_EQ(registry.FindGame("com.legacy")->preset, Preset::kPerformance);
  EXPECT_EQ(registry.FindGame("com.typo")->preset, Preset::kPerformance);
}

TEST(GameRegistryTest, RejectsBrokenFilesAndKeepsTheOldList) {
  GameRegistry registry;
  registry.UpdateGamelist({Entry("com.keep")});

  EXPECT_FALSE(registry.LoadFromJson(testing::TempDir() + "does_not_exist"));
  EXPECT_FALSE(
      registry.LoadFromJson(WriteTempFile("gamelist_bad.json", "{ not json")));
  EXPECT_FALSE(registry.LoadFromJson(WriteTempFile("gamelist_arr.json", "[]")));

  EXPECT_TRUE(registry.IsGameRegistered("com.keep"));
}

}  // namespace
}  // namespace encore
