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

#include "app/daemon.h"

#include <unistd.h>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "platform/binder/binder_monitor.h"
#include "platform/binder/daemon_service.h"
#include "platform/cpu/cpu_control.h"
#include "platform/gpu/gpu_control.h"
#include "platform/system/signal_handler.h"
#include "platform/system/system_util.h"
#include "platform/thermal/thermal_monitor.h"
#include "tweaks/overlay_data_store.h"
#include "util/log.h"
#include "util/module_property.h"
#include "util/paths.h"

namespace encore {
namespace {

std::string RemoveNullChar(std::string raw) {
  if (auto null_pos = raw.find('\0'); null_pos != std::string::npos) {
    raw.resize(null_pos);
  }
  return raw;
}

}  // namespace

Daemon::Daemon()
    : applier_(config_, mitigations_),
      collector_(&config_),
      delegate_(&applier_, &BinderMonitor::Get(), &collector_),
      controller_(&games_, &config_, &delegate_) {
  DaemonService::Get().SetCallbacks(DaemonService::Callbacks{
      .get_status_json = [this] { return controller_.GetStatusJson(); },
      .reload_config = [this] { return config_.Reload(); },
      .get_overlay_data =
          [this] {
            return OverlayDataStore::GetOverlayJson(collector_.ReadFps());
          },
      .on_power_save_changed =
          [](bool enabled) { BinderMonitor::Get().UpdatePowerSave(enabled); },
  });
}

void Daemon::SetModuleDescriptionStatus(const std::string& status) {
  const std::string description =
      "[" + status + "] Special performance module for your Device.";
  const std::vector<ModuleProperties> props{{"description", description}};
  try {
    module_property::Change(kModulePropFile, props);
  } catch (const std::runtime_error& e) {
    LOGE("Failed to apply module properties: {}", e.what());
  }
}

int Daemon::Fail(const std::string& detail, const std::string& short_message) {
  std::cerr << "\033[31mERROR:\033[0m " << detail << '\n';
  LOGC("{}", detail);
  Notify(("ERROR: " + short_message).c_str());
  SetModuleDescriptionStatus("\xE2\x9D\x8C " + short_message);
  return EXIT_FAILURE;
}

void Daemon::RequestStop() {
  stop_requested_.store(true, std::memory_order_relaxed);
  _exit(0);
}

bool Daemon::LoadStartupFiles() {
  if (access(kGamelistFile, F_OK) != 0) {
    Fail(std::string(kGamelistFile) + " is missing",
         "gamelist.json is missing");
    return false;
  }
  if (!games_.LoadFromJson(kGamelistFile)) {
    Fail(std::string("Failed to parse ") + kGamelistFile,
         "Failed to parse gamelist.json");
    return false;
  }
  if (!mitigations_.LoadConfig()) {
    Fail(std::string("Failed to parse ") + kDeviceMitigationFile,
         "Failed to parse device_mitigation.json");
    return false;
  }
  return true;
}

void Daemon::RunMainLoop() {
  applier_.RunPerfCommon();

  if (!DaemonService::Get().Start()) {
    Fail("Failed to start DaemonService", "Failed to start DaemonService");
    return;
  }

  BinderMonitor& binder = BinderMonitor::Get();

  // Handlers must be set before Initialize() registers the observers: the
  // thread pool is already running, so events can arrive immediately.
  ProcessObserverCallbacks callbacks;
  callbacks.on_foreground_activities_changed =
      [this, &binder](int32_t pid, int32_t uid, bool foreground) {
        std::string package;
        if (foreground) {
          package = RemoveNullChar(binder.GetPackageNameForUid(uid));
        }
        controller_.OnForegroundChanged(pid, uid, package, foreground);
      };
  callbacks.on_process_died = [this](int32_t pid, int32_t) {
    controller_.OnProcessDied(pid);
  };
  binder.SetProcessObserverCallbacks(std::move(callbacks));
  binder.SetDisplayStateCallback(
      [this](bool interactive) { controller_.OnScreenChanged(interactive); });

  if (!binder.Initialize()) {
    Fail("Failed to initialize BinderMonitor",
         "Failed to initialize BinderMonitor");
    return;
  }

  controller_.Initialize(binder.IsPowerSave());

  binder.SetPowerSaveCallback([this](bool power_save) {
    controller_.OnBatterySaverChanged(power_save);
  });

  // Initial profile evaluation
  controller_.Reevaluate();
  LOGI("Encore Tweaks daemon started");
  SetModuleDescriptionStatus("\xF0\x9F\x98\x8B Tweaks applied successfully");

  // Blocks the main thread until the daemon is stopped
  binder.JoinThreadPool();
}

int Daemon::Run() {
  std::atexit([]() { signal_handler::CleanupBeforeExit(); });
  signal_handler::SetupSignalHandlers();

  if (access(kModuleUpdateFile, F_OK) == 0) {
    Notify("Please reboot your device to complete module update.");
    return EXIT_FAILURE;
  }

  if (!LoadStartupFiles()) return EXIT_FAILURE;

  if (!ThermalMonitor::Get().initialize()) {
    LOGW("Failed to initialize ThermalMonitor");
  }

  if (!CpuControl::Get().initialize()) {
    LOGW("Failed to initialize CpuControl");
  }

  if (!GpuControl::Get().initialize()) {
    LOGW("Failed to initialize GpuControl");
  }

  if (daemon(0, 0) != 0)
    return Fail("Failed to daemonize service", "Failed to daemonize service");

  try {
    watcher_ = std::make_unique<ConfigWatcher>(&games_, &config_, &mitigations_,
                                               &controller_,
                                               [this]() { RequestStop(); });
  } catch (const std::runtime_error& e) {
    return Fail(e.what(), "Failed to initialize file watcher");
  }
  if (!watcher_->Start()) {
    return Fail("Failed to initialize file watcher",
                "Failed to initialize file watcher");
  }

  collector_.Start();
  RunMainLoop();

  LOGW("Encore Tweaks daemon exited");
  signal_handler::CleanupBeforeExit();
  return EXIT_SUCCESS;
}

}  // namespace encore
