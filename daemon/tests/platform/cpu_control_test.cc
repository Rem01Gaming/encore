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

#include "platform/cpu/cpu_control.h"

#include <sys/stat.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

namespace encore {
namespace {

class CpuControlTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char path[] = "/tmp/encore_cpu_XXXXXX";
    ASSERT_NE(mkdtemp(path), nullptr);
    root_ = path;
    AddPolicy(10, "7");
    AddPolicy(0, "0 1");
    Write(root_ + "/stat", "cpu  0 0 0 0\ncpu0 10 0 0 90\ncpu1 10 0 0 90\n");
  }
  void TearDown() override { std::filesystem::remove_all(root_); }

  static void Write(const std::string& path, const std::string& text) {
    std::ofstream(path) << text << '\n';
  }
  static std::string FirstLine(const std::string& path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    return line;
  }
  std::string Node(int id, const std::string& name) const {
    return root_ + "/policy" + std::to_string(id) + "/" + name;
  }
  void AddPolicy(int id, const std::string& cpus) {
    std::filesystem::create_directory(root_ + "/policy" + std::to_string(id));
    Write(Node(id, "related_cpus"), cpus);
    Write(Node(id, "scaling_available_frequencies"), "1800000 300000 900000 ");
    Write(Node(id, "scaling_cur_freq"), "900000");
    Write(Node(id, "scaling_min_freq"), "300000");
    Write(Node(id, "scaling_max_freq"), "1800000");
    Write(Node(id, "scaling_governor"), "schedutil");
    Write(Node(id, "scaling_available_governors"), "schedutil performance");
  }
  bool Init(CpuControl::Access access = CpuControl::Access::kReadWrite) {
    return cpu_.initialize(access, root_, root_ + "/stat");
  }

  std::string root_;
  CpuControl cpu_;
};

TEST_F(CpuControlTest, ReadsPoliciesInNumericOrder) {
  ASSERT_TRUE(Init());
  ASSERT_EQ(cpu_.policies().size(), 2u);
  EXPECT_EQ(cpu_.policies()[0].id, 0);
  EXPECT_EQ(cpu_.policies()[1].id, 10);
  EXPECT_EQ(cpu_.policies()[0].frequencies,
            (std::vector<std::uint32_t>{300000, 900000, 1800000}));
  EXPECT_EQ(cpu_.get_current_freq(0), 900000u);
  EXPECT_EQ(cpu_.get_governor(0), "schedutil");
  EXPECT_EQ(cpu_.get_available_governors(0).size(), 2u);
  EXPECT_FALSE(cpu_.get_current_freq(4).has_value());

  Write(Node(0, "scaling_cur_freq"), "1800000");
  EXPECT_EQ(cpu_.get_current_freq(0), 1800000u);
}

TEST_F(CpuControlTest, WritesOnePolicyAndKeepsLockedMode) {
  const std::string max = Node(0, "scaling_max_freq");
  chmod(max.c_str(), 0444);
  ASSERT_TRUE(Init());
  EXPECT_TRUE(cpu_.set_max_freq(0, 900000));
  EXPECT_TRUE(cpu_.set_min_freq(0, 900000));
  EXPECT_TRUE(cpu_.set_governor(0, "performance"));
  EXPECT_EQ(cpu_.get_max_freq(0), 900000u);
  EXPECT_EQ(cpu_.get_min_freq(0), 900000u);
  EXPECT_EQ(cpu_.get_governor(0), "performance");
  EXPECT_EQ(FirstLine(Node(10, "scaling_max_freq")), "1800000");
  EXPECT_FALSE(cpu_.set_governor(0, "bad value"));
  EXPECT_FALSE(cpu_.set_max_freq(4, 900000));

  struct stat info{};
  ASSERT_EQ(stat(max.c_str(), &info), 0);
  EXPECT_EQ(info.st_mode & 0777, 0444u);
}

TEST_F(CpuControlTest, ReadOnlyRejectsWrites) {
  ASSERT_TRUE(Init(CpuControl::Access::kReadOnly));
  EXPECT_FALSE(cpu_.set_max_freq(0, 900000));
  EXPECT_EQ(cpu_.get_max_freq(0), 1800000u);
}

TEST_F(CpuControlTest, UtilizationSkipsOfflineCpus) {
  ASSERT_TRUE(Init());
  const auto prev = cpu_.read_cpu_times();
  Write(root_ + "/stat", "cpu  0 0 0 0\ncpu0 85 0 0 115\nintr 1");
  const auto now = cpu_.read_cpu_times();
  EXPECT_EQ(cpu_.get_utilization(0, prev, now), 75);
  EXPECT_FALSE(cpu_.get_utilization(10, prev, now).has_value());
  EXPECT_FALSE(cpu_.get_utilization(0, now, now).has_value());
}

TEST_F(CpuControlTest, MissingRootFails) {
  EXPECT_FALSE(cpu_.initialize(CpuControl::Access::kReadOnly, root_ + "/none"));
  EXPECT_TRUE(cpu_.policies().empty());
}

}  // namespace
}  // namespace encore
