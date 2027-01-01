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

#include "fas/collector.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace encore {
namespace fas {
namespace {

namespace fs = std::filesystem;

class FasData : public testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(testing::TempDir()) / "fas_data_test";
    fs::remove_all(dir_);
    fs::create_directories(dir_);
  }
  void TearDown() override { fs::remove_all(dir_); }

  fs::path Touch(const std::string& name, int days_old) {
    const fs::path path = dir_ / name;
    std::ofstream(path) << "x";
    fs::last_write_time(path, fs::file_time_type::clock::now() -
                                  std::chrono::hours(24 * days_old));
    return path;
  }

  fs::path dir_;
};

TEST_F(FasData, PrunesOnlyExpiredRecordings) {
  const auto old = Touch("com.example.app_verbose_old.csv", 8);
  const auto recent = Touch("com.example.app_verbose_new.csv", 6);
  const auto other = Touch("notes.csv", 30);

  PruneData(dir_.string(), 0, std::time(nullptr));
  EXPECT_TRUE(fs::exists(old));

  PruneData(dir_.string(), 7, std::time(nullptr));
  EXPECT_FALSE(fs::exists(old));
  EXPECT_TRUE(fs::exists(recent));
  EXPECT_TRUE(fs::exists(other));
}

TEST_F(FasData, DoesNotReuseFileNames) {
  const std::time_t now = std::time(nullptr);
  const std::string first =
      NewDataPath(dir_.string(), "com.example.app", now);
  EXPECT_TRUE(first.ends_with(".csv"));
  EXPECT_TRUE(first.find("com.example.app_verbose_") != std::string::npos);
  std::ofstream(first) << "x";
  EXPECT_TRUE(NewDataPath(dir_.string(), "com.example.app", now)
                  .ends_with("_2.csv"));
}

TEST(FrameMeterTest, ReportsBusiestSurfaceAfterOneWindow) {
  constexpr std::uint64_t kSecond = FrameMeter::kWindowNs;
  FrameMeter meter;
  EXPECT_FALSE(meter.Demanded(0));
  EXPECT_FALSE(meter.ReadFps(0));
  EXPECT_TRUE(meter.Demanded(0));
  EXPECT_FALSE(meter.Demanded(FrameMeter::kDemandNs));

  meter.Start(0);
  for (int i = 0; i < 120; ++i) meter.AddFrame(1, i * kSecond / 60);
  meter.AddFrame(2, 2 * kSecond - 1);
  EXPECT_EQ(meter.ReadFps(2 * kSecond - 1), 60);
  EXPECT_EQ(meter.ReadFps(5 * kSecond), 0);

  meter.Stop();
  EXPECT_FALSE(meter.ReadFps(6 * kSecond));
}

}  // namespace
}  // namespace fas
}  // namespace encore
