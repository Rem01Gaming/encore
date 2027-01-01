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

#include "app/profile_controller.h"

#include <chrono>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace encore {
namespace {

using std::chrono::seconds;

constexpr char kGame[] = "com.example.game";
constexpr char kOtherGame[] = "com.example.other";
constexpr char kApp[] = "com.example.notes";

// Records every side effect the controller asks for.
class FakeDelegate : public ProfileController::Delegate {
 public:
  void ApplyProfile(const Profile& profile) override {
    applied.push_back(profile);
  }
  bool IsDoNotDisturbEnabled() override { return user_dnd; }
  void SetDoNotDisturb(bool enabled) override { dnd_calls.push_back(enabled); }
  void ShowBoostToast(const std::string& package) override {
    toasts.push_back(package);
  }

  void SetFasTarget(pid_t pid, const std::string& package,
                    bool record) override {
    fas_record = record;
    fas_target = pid;
    fas_package = package;
  }

  pid_t fas_target = 0;
  std::string fas_package;
  bool fas_record = false;
  bool user_dnd = false;
  std::vector<Profile> applied;
  std::vector<bool> dnd_calls;
  std::vector<std::string> toasts;
};

GameEntry Game(const std::string& package, Preset preset = Preset::kPerformance,
               bool dnd = false) {
  GameEntry game;
  game.package_name = package;
  game.preset = preset;
  game.enable_dnd = dnd;
  return game;
}

class ProfileControllerTest : public testing::Test {
 protected:
  ProfileControllerTest()
      : controller_(&games_, &config_, &delegate_, [this] { return now_; }) {
    games_.UpdateGamelist({Game(kGame), Game(kOtherGame)});
  }

  void Start(bool battery_saver = false) {
    controller_.Initialize(battery_saver);
    controller_.Reevaluate();
  }

  void SetPreferences(bool disable_tweaks, bool enforce_lite) {
    ConfigStore::Preferences prefs;
    prefs.disable_tweaks = disable_tweaks;
    prefs.enforce_lite_mode = enforce_lite;
    config_.SetPreferences(prefs);
  }

  GameRegistry games_;
  ConfigStore config_;
  FakeDelegate delegate_;
  std::chrono::steady_clock::time_point now_{};
  ProfileController controller_;
};

TEST_F(ProfileControllerTest, TargetsVisibleGameForFasCollection) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_EQ(delegate_.fas_target, 100);
  EXPECT_FALSE(delegate_.fas_record);

  ConfigStore::Preferences prefs;
  prefs.fas_verbose_data_collection = true;
  config_.SetPreferences(prefs);
  controller_.Reevaluate();
  EXPECT_EQ(delegate_.fas_target, 100);
  EXPECT_TRUE(delegate_.fas_record);

  controller_.OnScreenChanged(false);
  EXPECT_EQ(delegate_.fas_target, 0);
  controller_.OnScreenChanged(true);
  EXPECT_EQ(delegate_.fas_target, 100);

  controller_.OnForegroundChanged(100, 1000, "", false);
  EXPECT_EQ(delegate_.fas_target, 0);
}

TEST_F(ProfileControllerTest, DoesNothingBeforeInitialize) {
  controller_.Reevaluate();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_TRUE(delegate_.applied.empty());
}

// The initial screen state and foreground app arrive before Initialize().
TEST_F(ProfileControllerTest, KeepsEventsReceivedBeforeInitialize) {
  controller_.OnScreenChanged(false);
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  Start();
  ASSERT_EQ(delegate_.applied.size(), 1u);
  EXPECT_NE(delegate_.applied[0].mode, Mode::kPerformance);

  controller_.OnScreenChanged(true);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kPerformance);
}

TEST_F(ProfileControllerTest, AppliesBalanceOnStart) {
  Start();
  ASSERT_EQ(delegate_.applied.size(), 1u);
  EXPECT_EQ(delegate_.applied[0].mode, Mode::kBalance);
}

TEST_F(ProfileControllerTest, StartsInPowersaveWhenBatterySaverIsOn) {
  Start(/*battery_saver=*/true);
  ASSERT_EQ(delegate_.applied.size(), 1u);
  EXPECT_EQ(delegate_.applied[0].mode, Mode::kPowersave);
}

TEST_F(ProfileControllerTest, GameInForegroundSwitchesToPerformanceAndBack) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kPerformance);

  controller_.OnForegroundChanged(100, 1000, "", false);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kBalance);
}

TEST_F(ProfileControllerTest, IgnoresAppsThatAreNotGames) {
  Start();
  const size_t before = delegate_.applied.size();
  controller_.OnForegroundChanged(200, 2000, kApp, true);
  EXPECT_EQ(delegate_.applied.size(), before);  // Still balance: no re-apply.
  EXPECT_TRUE(delegate_.toasts.empty());
}

TEST_F(ProfileControllerTest, DoesNotReapplyAnUnchangedProfile) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  const size_t before = delegate_.applied.size();
  controller_.OnForegroundChanged(101, 1001, kOtherGame, true);
  EXPECT_EQ(delegate_.applied.size(), before);
}

TEST_F(ProfileControllerTest, ProcessDeathLeavesPerformance) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnProcessDied(100);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kBalance);
}

TEST_F(ProfileControllerTest, UntrackedBackgroundEventsAreIgnored) {
  Start();
  const size_t before = delegate_.applied.size();
  controller_.OnForegroundChanged(999, 9999, "", false);
  controller_.OnProcessDied(999);
  EXPECT_EQ(delegate_.applied.size(), before);
}

TEST_F(ProfileControllerTest, ScreenOffDropsToBalanceUntilItWakes) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnScreenChanged(false);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kBalance);
  controller_.OnScreenChanged(true);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kPerformance);
}

TEST_F(ProfileControllerTest, BatterySaverToggleChangesIdleProfile) {
  Start();
  controller_.OnBatterySaverChanged(true);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kPowersave);
  controller_.OnBatterySaverChanged(false);
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kBalance);
}

TEST_F(ProfileControllerTest, GamelistEditsApplyToRunningGames) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  games_.UpdateGamelist({Game(kGame, Preset::kPowersave)});
  controller_.Reevaluate();
  EXPECT_EQ(delegate_.applied.back().mode, Mode::kPowersave);
}

TEST_F(ProfileControllerTest, PreferencesDisableTweaksIsPassedThrough) {
  SetPreferences(/*disable_tweaks=*/true, /*enforce_lite=*/false);
  Start();
  EXPECT_FALSE(delegate_.applied.back().tweaks_enabled);
}

TEST_F(ProfileControllerTest, EnforcedLiteModeReachesTheProfile) {
  SetPreferences(/*disable_tweaks=*/false, /*enforce_lite=*/true);
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_TRUE(delegate_.applied.back().lite);
}

TEST_F(ProfileControllerTest, DndIsEnabledForTheGameThenRestoredToUsersState) {
  games_.UpdateGamelist({Game(kGame, Preset::kPerformance, /*dnd=*/true)});
  delegate_.user_dnd = true;  // The user already had DND on.
  Start();

  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnForegroundChanged(100, 1000, "", false);

  EXPECT_EQ(delegate_.dnd_calls, (std::vector<bool>{true, true}));
}

TEST_F(ProfileControllerTest, DndIsTurnedOffAgainWhenTheUserHadItOff) {
  games_.UpdateGamelist({Game(kGame, Preset::kPerformance, /*dnd=*/true)});
  delegate_.user_dnd = false;
  Start();

  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnForegroundChanged(100, 1000, "", false);

  EXPECT_EQ(delegate_.dnd_calls, (std::vector<bool>{true, false}));
}

TEST_F(ProfileControllerTest, DndIsNotTouchedWithoutADndGame) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnForegroundChanged(100, 1000, "", false);
  EXPECT_TRUE(delegate_.dnd_calls.empty());
}

TEST_F(ProfileControllerTest, ToastsOncePerProcess) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnForegroundChanged(100, 1000, "", false);
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_EQ(delegate_.toasts, std::vector<std::string>{kGame});
}

TEST_F(ProfileControllerTest, ToastsAreRateLimitedPerPackage) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnProcessDied(100);

  now_ += seconds(30);  // A new process, but within the cooldown.
  controller_.OnForegroundChanged(101, 1000, kGame, true);
  EXPECT_EQ(delegate_.toasts.size(), 1u);

  controller_.OnProcessDied(101);
  now_ += seconds(31);  // 61s after the first toast.
  controller_.OnForegroundChanged(102, 1000, kGame, true);
  EXPECT_EQ(delegate_.toasts.size(), 2u);
}

TEST_F(ProfileControllerTest, CooldownIsTrackedPerPackage) {
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  controller_.OnForegroundChanged(101, 1001, kOtherGame, true);
  EXPECT_EQ(delegate_.toasts, (std::vector<std::string>{kGame, kOtherGame}));
}

TEST_F(ProfileControllerTest, NoToastWhenTweaksAreDisabled) {
  SetPreferences(/*disable_tweaks=*/true, /*enforce_lite=*/false);
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_TRUE(delegate_.toasts.empty());
}

TEST_F(ProfileControllerTest, NoToastForPowersaveGames) {
  games_.UpdateGamelist({Game(kGame, Preset::kPowersave)});
  Start();
  controller_.OnForegroundChanged(100, 1000, kGame, true);
  EXPECT_TRUE(delegate_.toasts.empty());
}

}  // namespace
}  // namespace encore
