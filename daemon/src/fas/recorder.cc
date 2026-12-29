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

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

#include "fas/elf_symbols.h"
#include "platform/cpu/cpu_control.h"
#include "platform/gpu/gpu_control.h"
#include "platform/thermal/thermal_monitor.h"

namespace encore {
namespace fas {
namespace {

constexpr int kPollMs = 100;
constexpr std::size_t kBatch = 1024;

const char* EventName(std::uint16_t type) {
  switch (type) {
    case FAS_EVENT_DEQUEUE_ENTER:
      return "dequeue_enter";
    case FAS_EVENT_DEQUEUE_RET:
      return "dequeue_ret";
    case FAS_EVENT_QUEUE_ENTER:
      return "queue_enter";
    case FAS_EVENT_LOST:
      return "lost";
    default:
      return "unknown";
  }
}

std::string Errno(const std::string& what) {
  return what + ": " + std::strerror(errno);
}

class Fd {
 public:
  explicit Fd(int fd) : fd_(fd) {}
  ~Fd() {
    if (fd_ >= 0) close(fd_);
  }
  Fd(const Fd&) = delete;
  Fd& operator=(const Fd&) = delete;
  int get() const { return fd_; }

 private:
  int fd_;
};

bool Drain(int fd, std::ostream& out, Stats& stats, bool& end,
           std::string& error) {
  std::optional<int> soc_temp_c;
  std::optional<int> batt_temp_c;
  if (const auto temp = ThermalMonitor::Get().get_temp_socmax()) {
    soc_temp_c = static_cast<int>(*temp);
  }
  if (const auto temp = ThermalMonitor::Get().get_temp_battery()) {
    batt_temp_c = static_cast<int>(*temp);
  }

  // Sampled once per drain, like the temperatures.
  std::vector<std::optional<std::uint32_t>> cpu_freqs_khz;
  for (const auto& policy : CpuControl::Get().policies()) {
    cpu_freqs_khz.push_back(CpuControl::Get().get_current_freq(policy.id));
  }

  std::optional<GpuSample> gpu;
  if (GpuControl::Get().available()) {
    gpu = GpuSample{GpuControl::Get().get_current_freq(),
                    GpuControl::Get().get_utilization()};
  }

  std::array<fas_event, kBatch> events;
  for (;;) {
    const ssize_t bytes = read(fd, events.data(), sizeof(events));
    if (bytes < 0) {
      if (errno == EAGAIN || errno == EINTR) return true;
      error = Errno("read");
      return false;
    }
    if (bytes == 0) {
      end = true;
      return true;
    }
    const std::size_t count =
        static_cast<std::size_t>(bytes) / sizeof(fas_event);
    for (std::size_t i = 0; i < count; ++i) {
      WriteCsvRow(out, events[i], soc_temp_c, batt_temp_c, cpu_freqs_khz, gpu);
      ++stats.events;
      if (events[i].type == FAS_EVENT_QUEUE_ENTER) ++stats.frames;
      if (events[i].type == FAS_EVENT_LOST) {
        stats.lost += static_cast<std::uint32_t>(events[i].arg);
      }
    }

    if (count < events.size()) return true;
  }
}

}  // namespace

void WriteCsvHeader(std::ostream& out, const std::vector<int>& cpu_policies,
                    bool gpu) {
  out << "ts_ns,event,tid,cpu,surface,buffer,status,lost,exec_ns,delay_ns,"
         "ctx_vol,ctx_invol,soc_temp,batt_temp";
  for (int id : cpu_policies) out << ",cpu_freq_policy" << id << "_khz";
  if (gpu) out << ",gpu_freq_khz,gpu_load_pct";
  out << '\n';
}

void WriteCsvRow(std::ostream& out, const fas_event& ev,
                 std::optional<int> soc_temp_c, std::optional<int> batt_temp_c,
                 const std::vector<std::optional<std::uint32_t>>& cpu_freqs_khz,
                 const std::optional<GpuSample>& gpu) {
  const bool lost = ev.type == FAS_EVENT_LOST;
  auto hex = [&](std::uint64_t value) {
    if (value != 0) out << "0x" << std::hex << value << std::dec;
  };

  out << ev.ts_ns << ',' << EventName(ev.type) << ',' << ev.tid << ','
      << static_cast<unsigned>(ev.cpu) << ',';
  hex(ev.surface);
  out << ',';
  hex(ev.buffer);
  out << ',';
  if (ev.type == FAS_EVENT_DEQUEUE_RET) out << ev.arg;
  out << ',';
  if (lost) out << ev.arg;
  out << ',';
  const bool sched = (ev.flags & FAS_EVF_NO_SCHED) == 0;
  if (sched) out << ev.exec_ns;
  out << ',';
  if (sched) out << ev.delay_ns;
  out << ',';
  if (!lost) out << ev.ctx_vol;
  out << ',';
  if (!lost) out << ev.ctx_invol;
  out << ',';
  if (soc_temp_c) out << *soc_temp_c;
  out << ',';
  if (batt_temp_c) out << *batt_temp_c;
  for (const auto& khz : cpu_freqs_khz) {
    out << ',';
    if (khz) out << *khz;
  }
  if (gpu) {
    out << ',';
    if (gpu->freq_khz) out << *gpu->freq_khz;
    out << ',';
    if (gpu->load_pct) out << *gpu->load_pct;
  }
  out << '\n';
}

pid_t FindProcess(const std::string& target, const std::string& proc_dir) {
  auto parse = [](const std::string& text) {
    pid_t pid = -1;
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, pid);
    return ec == std::errc{} && ptr == end && pid > 0 ? pid : -1;
  };
  if (const pid_t pid = parse(target); pid > 0) return pid;
  if (target.empty()) return -1;

  std::error_code ec;
  std::filesystem::directory_iterator it(proc_dir, ec);
  for (; !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
    const pid_t pid = parse(it->path().filename().string());
    if (pid <= 0) continue;
    std::ifstream file(it->path() / "cmdline", std::ios::binary);
    std::string name;
    if (std::getline(file, name, '\0') && name == target) return pid;
  }
  return -1;
}

std::string FindLibgui(const std::string& maps_file) {
  std::ifstream maps(maps_file);
  std::string line;
  std::string fallback;
  while (std::getline(maps, line)) {
    const std::size_t slash = line.find('/');
    if (slash == std::string::npos) continue;
    std::string path = line.substr(slash);
    if (!path.ends_with("/libgui.so")) continue;
    if (path == "/system/lib64/libgui.so") return path;
    if (fallback.empty() || path.find("/lib64/") != std::string::npos) {
      fallback = std::move(path);
    }
  }
  return fallback;
}

int OpenDevice(fas_version& version, std::string& error) {
  const int fd = open(kDevicePath, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0) {
    error = Errno(std::string("cannot open ") + kDevicePath);
    return -1;
  }
  if (ioctl(fd, FAS_IOC_GET_VERSION, &version) != 0) {
    error = Errno("FAS_IOC_GET_VERSION");
  } else if (version.abi != FAS_ABI_VERSION ||
             version.rec_size != sizeof(fas_event)) {
    error = "LKM ABI " + std::to_string(version.abi) + " does not match " +
            std::to_string(FAS_ABI_VERSION);
  } else {
    return fd;
  }
  close(fd);
  return -1;
}

bool Record(pid_t pid, std::ostream& out, unsigned seconds,
            const volatile std::sig_atomic_t& stop, Stats& stats,
            std::string& error) {
  const std::string proc = "/proc/" + std::to_string(pid);
  const std::string mapped = FindLibgui(proc + "/maps");
  if (mapped.empty()) {
    error = "process " + std::to_string(pid) +
            " does not exist or has not loaded libgui.so";
    return false;
  }

  const std::string library = proc + "/root" + mapped;
  std::vector<Probe> probes;
  if (!FindSurfaceProbes(library, probes, error)) return false;

  fas_register_args args{};
  if (library.size() >= sizeof(args.path)) {
    error = "library path is too long: " + library;
    return false;
  }
  args.pid = pid;
  args.probe_count = static_cast<std::uint32_t>(probes.size());
  for (std::size_t i = 0; i < probes.size(); ++i) {
    args.probes[i].kind = probes[i].kind;
    args.probes[i].offset = probes[i].offset;
  }
  library.copy(args.path, library.size());

  fas_version version{};
  const Fd device(OpenDevice(version, error));
  if (device.get() < 0) return false;
  if (ioctl(device.get(), FAS_IOC_REGISTER, &args) != 0) {
    error = Errno("FAS_IOC_REGISTER");
    return false;
  }

  std::vector<int> cpu_policies;
  for (const auto& policy : CpuControl::Get().policies()) {
    cpu_policies.push_back(policy.id);
  }
  WriteCsvHeader(out, cpu_policies, GpuControl::Get().available());
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::seconds(seconds);
  bool end = false;
  while (!end && !stop && (seconds == 0 || Clock::now() < deadline)) {
    pollfd event{device.get(), POLLIN, 0};
    if (poll(&event, 1, kPollMs) < 0 && errno != EINTR) {
      error = Errno("poll");
      return false;
    }
    stats.target_exited = (event.revents & POLLHUP) != 0;
    if (!Drain(device.get(), out, stats, end, error)) return false;
    if (!out.flush()) {
      error = "failed to write the CSV file";
      return false;
    }
  }

  if (!end) {
    if (ioctl(device.get(), FAS_IOC_UNREGISTER) != 0) {
      error = Errno("FAS_IOC_UNREGISTER");
      return false;
    }
    while (!end) {
      const std::uint64_t before = stats.events;
      if (!Drain(device.get(), out, stats, end, error)) return false;
      if (stats.events == before) break;
    }
  }
  if (!out.flush()) {
    error = "failed to write the CSV file";
    return false;
  }
  return true;
}

}  // namespace fas
}  // namespace encore
