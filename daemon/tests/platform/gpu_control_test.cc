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

#include "platform/gpu/gpu_control.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

namespace encore {
namespace {

class GpuControlTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char path[] = "/tmp/encore_gpu_XXXXXX";
    ASSERT_NE(mkdtemp(path), nullptr);
    root_ = path;
    kgsl_ = root_ + "/sys/class/kgsl/kgsl-3d0/";
  }
  void TearDown() override { std::filesystem::remove_all(root_); }

  void Write(const std::string& node, const std::string& text) const {
    std::ofstream(kgsl_ + node) << text << '\n';
  }
  std::string FirstLine(const std::string& node) const {
    std::ifstream file(kgsl_ + node);
    std::string line;
    std::getline(file, line);
    return line;
  }
  void AddAdreno() const {
    std::filesystem::create_directories(kgsl_ + "devfreq");
    Write("gpuclk", "585000000");
    Write("gpu_busy_percentage", "45 %");
    Write("devfreq/available_frequencies", "585000000 266666666 ");
    Write("devfreq/cur_freq", "266666666");
    Write("devfreq/min_freq", "266666666");
    Write("devfreq/max_freq", "585000000");
    Write("devfreq/governor", "msm-adreno-tz");
    Write("devfreq/available_governors", "msm-adreno-tz performance");
  }
  bool Init(GpuControl::Access access = GpuControl::Access::kReadWrite) {
    return gpu_.initialize(access, root_);
  }

  std::string root_;
  std::string kgsl_;
  GpuControl gpu_;
};

TEST_F(GpuControlTest, ReadsAdrenoInKhz) {
  AddAdreno();
  ASSERT_TRUE(Init());
  EXPECT_EQ(gpu_.name(), "adreno");
  EXPECT_EQ(gpu_.get_current_freq(), 585000u);
  EXPECT_EQ(gpu_.get_utilization(), 45);
  EXPECT_EQ(gpu_.get_min_freq(), 266666u);
  EXPECT_EQ(gpu_.get_max_freq(), 585000u);
  EXPECT_EQ(gpu_.get_available_frequencies(),
            (std::vector<std::uint32_t>{266666, 585000}));
  EXPECT_EQ(gpu_.get_governor(), "msm-adreno-tz");
  EXPECT_EQ(gpu_.get_available_governors().size(), 2u);
}

TEST_F(GpuControlTest, FallsBackToDevfreqClock) {
  AddAdreno();
  std::filesystem::remove(kgsl_ + "gpuclk");
  std::filesystem::remove(kgsl_ + "gpu_busy_percentage");
  ASSERT_TRUE(Init());
  EXPECT_EQ(gpu_.get_current_freq(), 266666u);
  EXPECT_FALSE(gpu_.get_utilization().has_value());
}

TEST_F(GpuControlTest, WritesExactTableFrequency) {
  AddAdreno();
  ASSERT_TRUE(Init());
  EXPECT_TRUE(gpu_.set_max_freq(266666));
  EXPECT_EQ(FirstLine("devfreq/max_freq"), "266666666");
  EXPECT_TRUE(gpu_.set_min_freq(585000));
  EXPECT_EQ(FirstLine("devfreq/min_freq"), "585000000");
  EXPECT_TRUE(gpu_.set_governor("performance"));
  EXPECT_EQ(gpu_.get_governor(), "performance");
  EXPECT_FALSE(gpu_.set_governor("bad value"));
}

TEST_F(GpuControlTest, ReadOnlyRejectsWrites) {
  AddAdreno();
  ASSERT_TRUE(Init(GpuControl::Access::kReadOnly));
  EXPECT_FALSE(gpu_.set_max_freq(266666));
  EXPECT_EQ(gpu_.get_max_freq(), 585000u);
}

TEST_F(GpuControlTest, UnsupportedGpuIsInert) {
  EXPECT_FALSE(Init());
  EXPECT_FALSE(gpu_.available());
  EXPECT_TRUE(gpu_.name().empty());
  EXPECT_FALSE(gpu_.get_current_freq().has_value());
  EXPECT_FALSE(gpu_.get_utilization().has_value());
  EXPECT_TRUE(gpu_.get_available_frequencies().empty());
  EXPECT_FALSE(gpu_.set_max_freq(266666));
}

}  // namespace
}  // namespace encore
