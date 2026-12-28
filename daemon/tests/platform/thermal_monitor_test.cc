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
/**
 * @brief Writes formatted content to a file, truncating it if it exists.
 *
 * This function formats a string using the provided arguments and writes it to
 * the specified file. The file is always truncated before writing. No file
 * locking is performed.
 * @tparam Args The types of the arguments for formatting.
 * @param filename The path to the file to write to.
 * @param args The arguments to format into the string.
 * @return true if the write operation was successful, false otherwise.
 */

#include "platform/thermal/thermal_monitor.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

namespace encore {
namespace {

class ThermalMonitorTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char path[] = "/tmp/encore_thermal_XXXXXX";
    ASSERT_NE(mkdtemp(path), nullptr);
    root_ = path;
  }
  void TearDown() override { std::filesystem::remove_all(root_); }

  static void Write(const std::string& path, const std::string& text) {
    std::ofstream(path) << text << '\n';
  }
  void Zone(int index, const std::string& type, const std::string& temp) {
    const std::string dir = root_ + "/thermal_zone" + std::to_string(index);
    std::filesystem::create_directory(dir);
    Write(dir + "/type", type);
    Write(dir + "/temp", temp);
  }
  bool Init() { return monitor_.initialize(root_, root_ + "/supply"); }

  std::string root_;
  ThermalMonitor monitor_;
};

TEST_F(ThermalMonitorTest, SocMaxIgnoresBoardAndPlaceholderSensors) {
  Zone(0, "cpu-0-0", "45000");
  Zone(1, "gpuss-0", "52500");
  Zone(2, "cpu_therm", "90000");
  Zone(3, "socd", "99");
  Zone(4, "apu-a0", "-273000");
  ASSERT_TRUE(Init());
  EXPECT_EQ(monitor_.get_temp_socmax(), 52.5f);
}

TEST_F(ThermalMonitorTest, PrefersVendorSocMaxAndFallsBack) {
  Zone(0, "soc_max", "61000");
  Zone(1, "gpu0", "55000");
  ASSERT_TRUE(Init());
  EXPECT_EQ(monitor_.get_temp_socmax(), 61.0f);
  Write(root_ + "/thermal_zone0/temp", "0");
  EXPECT_EQ(monitor_.get_temp_socmax(), 55.0f);
}

TEST_F(ThermalMonitorTest, ReadsFreshValuesByName) {
  Zone(0, "quiet_therm", "36000");
  ASSERT_TRUE(Init());
  EXPECT_EQ(monitor_.get_temp("quiet_therm"), 36.0f);
  Write(root_ + "/thermal_zone0/temp", "37500");
  EXPECT_EQ(monitor_.get_temp("quiet_therm"), 37.5f);
  EXPECT_FALSE(monitor_.get_temp("quiet").has_value());
}

TEST_F(ThermalMonitorTest, BatteryZoneThenPowerSupply) {
  Write(root_ + "/supply", "312");
  ASSERT_TRUE(Init());
  EXPECT_FLOAT_EQ(*monitor_.get_temp_battery(), 31.2f);
  Zone(0, "mtktsbattery", "33000");
  ASSERT_TRUE(Init());
  EXPECT_EQ(monitor_.get_temp_battery(), 33.0f);
}

TEST_F(ThermalMonitorTest, EmptyTreeFails) {
  EXPECT_FALSE(Init());
  EXPECT_FALSE(monitor_.get_temp_socmax().has_value());
  EXPECT_FALSE(monitor_.get_temp_battery().has_value());
}

}  // namespace
}  // namespace encore
