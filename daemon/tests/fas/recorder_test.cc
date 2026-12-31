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

#include "fas/recorder.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include <gtest/gtest.h>

#include "fas/elf_symbols.h"

namespace encore::fas {
namespace {

std::string Row(const fas_event& event) {
  std::ostringstream out;
  WriteCsvRow(out, event);
  return out.str();
}

TEST(FasCsv, DequeueReturn) {
  fas_event ev{};
  ev.ts_ns = 100;
  ev.type = FAS_EVENT_DEQUEUE_RET;
  ev.tid = 7;
  ev.cpu = 3;
  ev.surface = 0xabc;
  ev.buffer = 0xdef;
  ev.exec_ns = 5;
  ev.delay_ns = 6;
  ev.ctx_vol = 1;
  ev.ctx_invol = 2;
  EXPECT_EQ(Row(ev), "100,dequeue_ret,7,3,0xabc,0xdef,0,,5,6,1,2,,\n");
}

TEST(FasCsv, CancelEnter) {
  fas_event ev{};
  ev.ts_ns = 100;
  ev.type = FAS_EVENT_CANCEL_ENTER;
  ev.tid = 7;
  ev.cpu = 3;
  ev.surface = 0xabc;
  ev.buffer = 0xdef;
  ev.exec_ns = 5;
  ev.delay_ns = 6;
  ev.ctx_vol = 1;
  ev.ctx_invol = 2;
  EXPECT_EQ(Row(ev), "100,cancel_enter,7,3,0xabc,0xdef,,,5,6,1,2,,\n");
}

TEST(FasCsv, LostWithoutSchedStats) {
  fas_event ev{};
  ev.ts_ns = 100;
  ev.type = FAS_EVENT_LOST;
  ev.flags = FAS_EVF_NO_SCHED;
  ev.arg = 9;
  EXPECT_EQ(Row(ev), "100,lost,0,0,,,,9,,,,,,\n");
}

TEST(FasCsv, ThermalColumns) {
  fas_event ev{};
  ev.ts_ns = 100;
  ev.type = FAS_EVENT_QUEUE_ENTER;
  std::ostringstream out;
  WriteCsvRow(out, ev, 42, 31);
  EXPECT_EQ(out.str(), "100,queue_enter,0,0,,,,,0,0,0,0,42,31\n");
}

TEST(FasCsv, CpuFrequencyColumns) {
  std::ostringstream header;
  WriteCsvHeader(header, {0, 4});
  EXPECT_TRUE(header.str().ends_with(
      ",batt_temp,cpu_freq_policy0_khz,cpu_freq_policy4_khz\n"));

  fas_event ev{};
  ev.type = FAS_EVENT_QUEUE_ENTER;
  std::ostringstream out;
  WriteCsvRow(out, ev, 42, 31, {1800000, std::nullopt});
  EXPECT_EQ(out.str(), "0,queue_enter,0,0,,,,,0,0,0,0,42,31,1800000,\n");
}

TEST(FasCsv, GpuColumns) {
  std::ostringstream header;
  WriteCsvHeader(header, {0}, true);
  EXPECT_TRUE(header.str().ends_with(
      ",cpu_freq_policy0_khz,gpu_freq_khz,gpu_load_pct\n"));

  fas_event ev{};
  ev.type = FAS_EVENT_QUEUE_ENTER;
  std::ostringstream out;
  WriteCsvRow(out, ev, 42, 31, {1800000}, GpuSample{585000, std::nullopt});
  EXPECT_EQ(out.str(), "0,queue_enter,0,0,,,,,0,0,0,0,42,31,1800000,585000,\n");
}

class FasFiles : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = std::filesystem::temp_directory_path() / "encore_fas_test";
    std::filesystem::remove_all(dir_);
    std::filesystem::create_directories(dir_);
  }
  void TearDown() override { std::filesystem::remove_all(dir_); }
  std::filesystem::path dir_;
};

TEST_F(FasFiles, PrefersSystemLibgui) {
  std::ofstream(dir_ / "maps") << "1-2 r-xp 0 0:0 1 /vendor/lib64/libgui.so\n"
                               << "3-4 r-xp 0 0:0 2 /system/lib64/libgui.so\n";
  EXPECT_EQ(FindLibgui(dir_ / "maps"), "/system/lib64/libgui.so");
}

TEST(FasElf, FindsWindowHooks) {
  std::vector<Probe> probes;
  std::string error;
  ASSERT_TRUE(FindSurfaceProbes(FAKE_GUI, probes, error)) << error;
  EXPECT_EQ(probes.size(), 3u);
}

TEST(FasElf, RejectsLibguiWithoutWindowHooks) {
  std::vector<Probe> probes;
  std::string error;
  EXPECT_FALSE(FindSurfaceProbes(FAKE_GUI_NO_HOOKS, probes, error));
}

TEST(FasElf, RejectsNonElf) {
  std::vector<Probe> probes;
  std::string error;
  EXPECT_FALSE(FindSurfaceProbes("/dev/null", probes, error));
}

}  // namespace
}  // namespace encore::fas
