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

#include <vector>

#include <gtest/gtest.h>

#include "core/profile.h"

namespace encore {
namespace {

GameEntry Game(Preset preset, bool lite = false, bool dnd = false) {
  GameEntry game;
  game.package_name = "com.example.game";
  game.preset = preset;
  game.lite_mode = lite;
  game.enable_dnd = dnd;
  return game;
}

TEST(ResolveProfileTest, NoGameIsBalance) {
  EXPECT_EQ(ResolveProfile({}, {}).mode, Mode::kBalance);
}

TEST(ResolveProfileTest, NoGameWithBatterySaverIsPowersave) {
  Policy policy;
  policy.battery_saver = true;
  EXPECT_EQ(ResolveProfile({}, policy).mode, Mode::kPowersave);
}

TEST(ResolveProfileTest, ScreenOffIgnoresForegroundGames) {
  Policy policy;
  policy.screen_awake = false;
  const Profile profile =
      ResolveProfile({Game(Preset::kPerformance, false, true)}, policy);
  EXPECT_EQ(profile.mode, Mode::kBalance);
  EXPECT_FALSE(profile.dnd);
}

TEST(ResolveProfileTest, ScreenOffWithBatterySaverIsPowersave) {
  Policy policy;
  policy.screen_awake = false;
  policy.battery_saver = true;
  EXPECT_EQ(ResolveProfile({Game(Preset::kPerformance)}, policy).mode,
            Mode::kPowersave);
}

TEST(ResolveProfileTest, GamePresetMapsToMode) {
  EXPECT_EQ(ResolveProfile({Game(Preset::kPowersave)}, {}).mode,
            Mode::kPowersave);
  EXPECT_EQ(ResolveProfile({Game(Preset::kBalance)}, {}).mode, Mode::kBalance);
  EXPECT_EQ(ResolveProfile({Game(Preset::kPerformance)}, {}).mode,
            Mode::kPerformance);
}

TEST(ResolveProfileTest, HighestPresetWins) {
  const std::vector<GameEntry> games = {Game(Preset::kPowersave),
                                        Game(Preset::kPerformance),
                                        Game(Preset::kBalance)};
  EXPECT_EQ(ResolveProfile(games, {}).mode, Mode::kPerformance);
}

TEST(ResolveProfileTest, LiteOnlyWhenEveryGameAsksForIt) {
  const Profile all = ResolveProfile(
      {Game(Preset::kPerformance, true), Game(Preset::kPerformance, true)}, {});
  const Profile some = ResolveProfile(
      {Game(Preset::kPerformance, true), Game(Preset::kPerformance, false)},
      {});
  EXPECT_TRUE(all.lite);
  EXPECT_FALSE(some.lite);
}

TEST(ResolveProfileTest, EnforcedLiteModeOverridesGames) {
  Policy policy;
  policy.enforce_lite_mode = true;
  EXPECT_TRUE(ResolveProfile({Game(Preset::kPerformance, false)}, policy).lite);
}

TEST(ResolveProfileTest, LiteNeverAppliesOutsidePerformance) {
  Policy policy;
  policy.enforce_lite_mode = true;
  EXPECT_FALSE(ResolveProfile({Game(Preset::kBalance, true)}, policy).lite);
  EXPECT_FALSE(ResolveProfile({}, policy).lite);
}

TEST(ResolveProfileTest, AnyGameCanRequestDnd) {
  const std::vector<GameEntry> games = {
      Game(Preset::kPerformance, false, false),
      Game(Preset::kBalance, false, true)};
  EXPECT_TRUE(ResolveProfile(games, {}).dnd);
}

TEST(ResolveProfileTest, TweaksEnabledFollowsPolicy) {
  Policy policy;
  policy.tweaks_enabled = false;
  EXPECT_FALSE(ResolveProfile({}, policy).tweaks_enabled);
  EXPECT_FALSE(
      ResolveProfile({Game(Preset::kPerformance)}, policy).tweaks_enabled);
}

}  // namespace
}  // namespace encore
