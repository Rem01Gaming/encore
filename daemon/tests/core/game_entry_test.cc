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

#include "core/game_entry.h"

#include <gtest/gtest.h>

namespace encore {
namespace {

TEST(PresetTest, RoundTripsEveryPreset) {
  for (Preset preset :
       {Preset::kPowersave, Preset::kBalance, Preset::kPerformance}) {
    Preset parsed = Preset::kPowersave;
    ASSERT_TRUE(PresetFromString(PresetToString(preset), &parsed));
    EXPECT_EQ(parsed, preset);
  }
}

TEST(PresetTest, RejectsUnknownNamesAndLeavesOutputUntouched) {
  Preset out = Preset::kBalance;
  EXPECT_FALSE(PresetFromString("turbo", &out));
  EXPECT_FALSE(PresetFromString("", &out));
  EXPECT_FALSE(PresetFromString("Performance", &out));  // Case sensitive.
  EXPECT_EQ(out, Preset::kBalance);
}

TEST(PresetTest, OrderingMatchesPerformanceLevel) {
  EXPECT_LT(Preset::kPowersave, Preset::kBalance);
  EXPECT_LT(Preset::kBalance, Preset::kPerformance);
}

TEST(GameEntryTest, DefaultsToPerformanceWithNoExtras) {
  const GameEntry entry;
  EXPECT_EQ(entry.preset, Preset::kPerformance);
  EXPECT_FALSE(entry.lite_mode);
  EXPECT_FALSE(entry.enable_dnd);
}

}  // namespace
}  // namespace encore
