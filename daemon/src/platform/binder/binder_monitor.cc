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

#include "platform/binder/binder_monitor.h"

#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>

#include "platform/binder/binder_ndk.h"
#include "platform/binder/daemon_service.h"
#include "util/log.h"
#include "util/paths.h"

namespace encore {

// =============================================================================
// Transaction Codes Enum & Resolver Metadata
// =============================================================================

enum class TxCode {
  kIsPowerSaveMode,
  kIsInteractive,
  kGetZenMode,
  kRegisterProcessObserver,
  kRegisterDisplayCallback,
  kOnForegroundActivitiesChanged,
  kOnForegroundServicesChanged,
  kOnProcessDied,
  kOnProcessStarted,
  kOnDisplayEvent,
  kGetPackageNameForUid
};

struct ResolverQuery {
  const char* query;
  bool is_required;
  uint32_t fallback;
};

static const std::unordered_map<TxCode, ResolverQuery> kResolverQueries = {
    {TxCode::kIsPowerSaveMode,
     {"android.os.IPowerManager.Stub::TRANSACTION_isPowerSaveMode", true, 0}},
    {TxCode::kIsInteractive,
     {"android.os.IPowerManager.Stub::TRANSACTION_isInteractive", true, 0}},
    {TxCode::kGetZenMode,
     {"android.app.INotificationManager.Stub::TRANSACTION_getZenMode", true,
      0}},
    {TxCode::kRegisterProcessObserver,
     {"android.app.IActivityManager.Stub::TRANSACTION_registerProcessObserver",
      true, 0}},
    {TxCode::kRegisterDisplayCallback,
     {"android.hardware.display.IDisplayManager.Stub::TRANSACTION_"
      "registerCallback",
      true, 0}},
    {TxCode::kOnForegroundActivitiesChanged,
     {"android.app.IProcessObserver.Stub::TRANSACTION_"
      "onForegroundActivitiesChanged",
      true, 0}},
    {TxCode::kOnForegroundServicesChanged,
     {"android.app.IProcessObserver.Stub::TRANSACTION_"
      "onForegroundServicesChanged",
      true, 0}},
    {TxCode::kOnProcessDied,
     {"android.app.IProcessObserver.Stub::TRANSACTION_onProcessDied", true, 0}},
    {TxCode::kOnProcessStarted,
     {"android.app.IProcessObserver.Stub::TRANSACTION_onProcessStarted", false,
      0}},
    {TxCode::kOnDisplayEvent,
     {"android.hardware.display.IDisplayManagerCallback.Stub::TRANSACTION_"
      "onDisplayEvent",
      false, 1}},
    {TxCode::kGetPackageNameForUid,
     {"android.content.pm.IPackageManager.Stub::TRANSACTION_getNameForUid",
      true, 0}},
};

// =============================================================================
// Internal state
// =============================================================================

struct BinderMonitorState {
  AIBinder* power_binder = nullptr;
  AIBinder* notification_binder = nullptr;
  AIBinder* activity_binder = nullptr;
  AIBinder* display_binder = nullptr;
  AIBinder* package_binder = nullptr;

  // Held alive so the remote services keep strong refs to our callbacks
  AIBinder* process_observer_binder = nullptr;
  AIBinder* display_callback_binder = nullptr;

  std::unordered_map<TxCode, uint32_t> tx_codes;

  ProcessObserverCallbacks process_callbacks;
  DisplayStateCallback display_callback;
  PowerSaveCallback power_save_callback;

  bool display_last_state = false;
  bool power_save_last_state = false;
  bool is_miui = false;

  std::thread power_save_poll_thread;
  std::atomic<bool> stop_power_save_polling{false};
  std::atomic<bool> screen_interactive{true};

  uint32_t GetCode(TxCode code) const {
    auto it = tx_codes.find(code);
    return it != tx_codes.end() ? it->second : 0;
  }
};

static BinderMonitorState g_state;

// =============================================================================
// Runtime transaction code resolver
// =============================================================================

static std::unordered_map<std::string, uint32_t> RunResolver() {
  std::unordered_map<std::string, uint32_t> result;

  auto& daemon_service = DaemonService::Get();
  LOGI_TAG("BinderMonitor", "Waiting for Zygisk's callback registration...");
  if (!daemon_service.WaitForZygiskCallback(std::chrono::seconds(60))) {
    LOGE_TAG("BinderMonitor",
             "Zygisk callback never registered, does Zygisk loaded?");
    return result;
  }

  for (const auto& [code, query] : kResolverQueries) {
    auto reply = daemon_service.Resolve(query.query);
    if (!reply) continue;

    try {
      size_t parsed = 0;
      unsigned long value = std::stoul(*reply, &parsed);
      if (parsed != reply->size() || value > UINT32_MAX) {
        throw std::out_of_range("invalid transaction code");
      }
      result[query.query] = static_cast<uint32_t>(value);
    } catch (...) {
      LOGW_TAG("BinderMonitor", "Invalid resolver reply for {}: {}",
               query.query, *reply);
    }
  }
  return result;
}

// =============================================================================
// Binder helpers
// =============================================================================

static void* NoopCreate(void* args) { return args; }

static void NoopDestroy(void*) {}

static binder_status_t NoopTransact(AIBinder*, uint32_t, const AParcel*,
                                    AParcel*) {
  return STATUS_UNKNOWN_ERROR;
}

static bool StringAllocator(void* data, int32_t size, char** out) {
  if (size < 0) return false;
  auto* str = static_cast<std::string*>(data);
  str->resize(size > 0 ? static_cast<size_t>(size) - 1 : 0);
  *out = str->data();
  return true;
}

/**
 * @brief Executes a binder transaction and reads back a single int32 reply
 * value.
 */
static int32_t TransactReadInt32(AIBinder* binder, uint32_t tx,
                                 const char* if_token, int32_t on_error = -1) {
  AParcel *in = nullptr, *out = nullptr;
  if (AIBinder_prepareTransaction(binder, &in) != STATUS_OK) {
    LOGE_TAG("BinderMonitor", "prepareTransaction failed for tx={} iface={}",
             tx, if_token);
    return on_error;
  }
  AParcel_writeInterfaceToken(in, if_token);

  binder_status_t status = AIBinder_transact(binder, tx, &in, &out, 0);
  if (status != STATUS_OK) {
    LOGE_TAG("BinderMonitor", "transact failed for tx={} iface={} status={}",
             tx, if_token, status);
    if (out) AParcel_delete(out);
    return on_error;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  bool ok = st && AStatus_isOk(st);
  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGE_TAG("BinderMonitor", "Reply status error for tx={} iface={}: {}", tx,
             if_token, desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
    AParcel_delete(out);
    return on_error;
  }
  if (st) AStatus_delete(st);

  int32_t value = on_error;
  AParcel_readInt32(out, &value);
  AParcel_delete(out);
  return value;
}

/**
 * @brief Executes a binder transaction with a single int32 argument and reads
 * back a single string reply value.
 */
static std::string TransactReadString(AIBinder* binder, uint32_t tx,
                                      const char* if_token, int32_t arg,
                                      const std::string& on_error = "") {
  AParcel *in = nullptr, *out = nullptr;
  if (AIBinder_prepareTransaction(binder, &in) != STATUS_OK) {
    LOGE_TAG("BinderMonitor", "prepareTransaction failed for tx={} iface={}",
             tx, if_token);
    return on_error;
  }

  AParcel_writeInterfaceToken(in, if_token);
  AParcel_writeInt32(in, arg);
  binder_status_t status = AIBinder_transact(binder, tx, &in, &out, 0);

  if (status != STATUS_OK) {
    LOGE_TAG("BinderMonitor", "transact failed for tx={} iface={} status={}",
             tx, if_token, status);
    if (out) AParcel_delete(out);
    return on_error;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  bool ok = st && AStatus_isOk(st);

  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGE_TAG("BinderMonitor", "Reply status error for tx={} iface={}: {}", tx,
             if_token, desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
    AParcel_delete(out);
    return on_error;
  }
  if (st) AStatus_delete(st);

  std::string value;
  AParcel_readString(out, &value, StringAllocator);
  AParcel_delete(out);
  return value;
}

static AIBinder* WaitForServiceCompat(const char* name,
                                      int timeout_ms = 10000) {
  if (BinderNDK_hasSymbol("AServiceManager_waitForService")) {
    return AServiceManager_waitForService(name);
  }

  const int interval_ms = 100;
  int waited = 0;
  while (waited < timeout_ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    waited += interval_ms;
    AIBinder* binder = AServiceManager_getService(name);
    if (binder) return binder;
  }
  return nullptr;
}

static bool QueryIsInteractive() {
  return TransactReadInt32(g_state.power_binder,
                           g_state.GetCode(TxCode::kIsInteractive),
                           "android.os.IPowerManager", 0) != 0;
}

static bool QueryIsPowerSaveMode() {
  if (!g_state.is_miui) {
    // This will return false everytime on MIUI/HOS
    return TransactReadInt32(g_state.power_binder,
                             g_state.GetCode(TxCode::kIsPowerSaveMode),
                             "android.os.IPowerManager", 0) != 0;
  }

  auto value =
      DaemonService::Get().GetSettingValue("system", "POWER_SAVE_MODE_OPEN");
  if (!value) {
    LOGW_TAG("BinderMonitor",
             "Failed to read MIUI battery saver setting via Zygisk callback");
    return false;
  }
  return *value == "1";
}

// =============================================================================
// Binder onTransact callbacks
// =============================================================================

static binder_status_t ProcessObserverTransact(AIBinder*, uint32_t code,
                                               const AParcel* in, AParcel*) {
  if (code == g_state.GetCode(TxCode::kOnForegroundActivitiesChanged)) {
    int32_t pid = -1, uid = -1;
    bool foreground = false;
    AParcel_readInt32(in, &pid);
    AParcel_readInt32(in, &uid);
    AParcel_readBool(in, &foreground);
    if (g_state.process_callbacks.on_foreground_activities_changed) {
      g_state.process_callbacks.on_foreground_activities_changed(pid, uid,
                                                                 foreground);
    }
    return STATUS_OK;
  }
  if (code == g_state.GetCode(TxCode::kOnForegroundServicesChanged)) {
    int32_t pid = -1, uid = -1, service_types = 0;
    AParcel_readInt32(in, &pid);
    AParcel_readInt32(in, &uid);
    AParcel_readInt32(in, &service_types);
    if (g_state.process_callbacks.on_foreground_services_changed) {
      g_state.process_callbacks.on_foreground_services_changed(pid, uid,
                                                               service_types);
    }
    return STATUS_OK;
  }
  if (code == g_state.GetCode(TxCode::kOnProcessDied)) {
    int32_t pid = -1, uid = -1;
    AParcel_readInt32(in, &pid);
    AParcel_readInt32(in, &uid);
    if (g_state.process_callbacks.on_process_died) {
      g_state.process_callbacks.on_process_died(pid, uid);
    }
    return STATUS_OK;
  }
  uint32_t code_on_process_started = g_state.GetCode(TxCode::kOnProcessStarted);
  if (code_on_process_started != 0 && code == code_on_process_started) {
    int32_t pid = -1, process_uid = -1, package_uid = -1;
    std::string package_name, process_name;
    AParcel_readInt32(in, &pid);
    AParcel_readInt32(in, &process_uid);
    AParcel_readInt32(in, &package_uid);
    AParcel_readString(in, &package_name, StringAllocator);
    AParcel_readString(in, &process_name, StringAllocator);
    if (g_state.process_callbacks.on_process_started) {
      g_state.process_callbacks.on_process_started(
          pid, process_uid, package_uid, package_name, process_name);
    }
    return STATUS_OK;
  }
  return STATUS_UNKNOWN_ERROR;
}

static binder_status_t DisplayCallbackTransact(AIBinder*, uint32_t code,
                                               const AParcel*, AParcel*) {
  if (code != g_state.GetCode(TxCode::kOnDisplayEvent))
    return STATUS_UNKNOWN_ERROR;
  bool current = QueryIsInteractive();
  if (current != g_state.display_last_state) {
    g_state.display_last_state = current;
    g_state.screen_interactive = current;
    // Capture battery saver state at the moment of doze and refresh it on
    // wake so changes made while the screen was off are not missed.
    bool power_save = QueryIsPowerSaveMode();
    if (power_save != g_state.power_save_last_state) {
      g_state.power_save_last_state = power_save;
      if (g_state.power_save_callback) {
        g_state.power_save_callback(power_save);
      }
    }
    if (g_state.display_callback) g_state.display_callback(current);
  }
  return STATUS_OK;
}

static void PollPowerSave() {
  while (!g_state.stop_power_save_polling) {
    if (g_state.screen_interactive) {
      bool current = QueryIsPowerSaveMode();
      if (current != g_state.power_save_last_state) {
        g_state.power_save_last_state = current;
        if (g_state.power_save_callback) {
          g_state.power_save_callback(current);
        }
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }
}

// =============================================================================
// BinderMonitor
// =============================================================================

BinderMonitor& BinderMonitor::Get() {
  static BinderMonitor instance;
  return instance;
}

BinderMonitor::~BinderMonitor() {
  g_state.stop_power_save_polling = true;
  if (g_state.power_save_poll_thread.joinable()) {
    g_state.power_save_poll_thread.join();
  }
}

bool BinderMonitor::Initialize() {
  g_state.is_miui = access("/data/data/com.miui.system", F_OK) == 0;
  LOGI_TAG("BinderMonitor", "MIUI device detected: {}", g_state.is_miui);

  // Initialize fallbacks
  for (const auto& [code, q] : kResolverQueries) {
    g_state.tx_codes[code] = q.fallback;
  }

  LOGI_TAG("BinderMonitor", "Resolving transaction codes...");
  auto codes = RunResolver();
  bool missing_required = false;
  for (const auto& [code, q] : kResolverQueries) {
    auto it = codes.find(q.query);
    if (it != codes.end()) {
      g_state.tx_codes[code] = it->second;
    }
    if (q.is_required && g_state.tx_codes[code] == 0 &&
        !(g_state.is_miui && code == TxCode::kIsPowerSaveMode)) {
      LOGE_TAG("BinderMonitor",
               "Failed to resolve required transaction code: {}", q.query);
      missing_required = true;
    }
  }
  if (missing_required) return false;

  if (g_state.GetCode(TxCode::kOnProcessStarted) == 0) {
    LOGW_TAG("BinderMonitor",
             "TRANSACTION_onProcessStarted not resolved, onProcessStarted "
             "callback disabled");
  }
  LOGI_TAG("BinderMonitor", "All required transaction codes resolved");

  struct {
    const char* name;
    AIBinder** out;
  } services[] = {
      {"power", &g_state.power_binder},
      {"notification", &g_state.notification_binder},
      {"activity", &g_state.activity_binder},
      {"display", &g_state.display_binder},
      {"package", &g_state.package_binder},
  };

  for (auto& s : services) {
    *s.out = AServiceManager_getService(s.name);
    if (!*s.out) {
      LOGW_TAG("BinderMonitor",
               "Service '{}' not immediately available, waiting...", s.name);
      *s.out = WaitForServiceCompat(s.name);
    }
    if (!*s.out) {
      LOGE_TAG("BinderMonitor", "Failed to acquire service '{}'", s.name);
      return false;
    }
    LOGD_TAG("BinderMonitor", "Acquired service '{}'", s.name);
  }

  AIBinder_Class* power_clazz = AIBinder_Class_define(
      "android.os.IPowerManager", NoopCreate, NoopDestroy, NoopTransact);
  AIBinder_associateClass(g_state.power_binder, power_clazz);

  AIBinder_Class* nm_clazz =
      AIBinder_Class_define("android.app.INotificationManager", NoopCreate,
                            NoopDestroy, NoopTransact);
  AIBinder_associateClass(g_state.notification_binder, nm_clazz);

  AIBinder_Class* am_clazz = AIBinder_Class_define(
      "android.app.IActivityManager", NoopCreate, NoopDestroy, NoopTransact);
  AIBinder_associateClass(g_state.activity_binder, am_clazz);

  AIBinder_Class* dm_clazz =
      AIBinder_Class_define("android.hardware.display.IDisplayManager",
                            NoopCreate, NoopDestroy, NoopTransact);
  AIBinder_associateClass(g_state.display_binder, dm_clazz);

  AIBinder_Class* pm_clazz =
      AIBinder_Class_define("android.content.pm.IPackageManager", NoopCreate,
                            NoopDestroy, NoopTransact);
  AIBinder_associateClass(g_state.package_binder, pm_clazz);

  AIBinder_Class* process_observer_clazz =
      AIBinder_Class_define("android.app.IProcessObserver", NoopCreate,
                            NoopDestroy, ProcessObserverTransact);
  g_state.process_observer_binder =
      AIBinder_new(process_observer_clazz, nullptr);

  if (!g_state.process_observer_binder) {
    LOGE_TAG("BinderMonitor", "Failed to allocate IProcessObserver binder");
    return false;
  }

  {
    AParcel *in = nullptr, *out = nullptr;
    if (AIBinder_prepareTransaction(g_state.activity_binder, &in) ==
        STATUS_OK) {
      AParcel_writeInterfaceToken(in, "android.app.IActivityManager");
      AParcel_writeStrongBinder(in, g_state.process_observer_binder);
      binder_status_t status = AIBinder_transact(
          g_state.activity_binder,
          g_state.GetCode(TxCode::kRegisterProcessObserver), &in, &out, 0);
      if (status != STATUS_OK) {
        LOGE_TAG("BinderMonitor",
                 "registerProcessObserver transaction failed, status={}",
                 status);
      } else {
        LOGI_TAG("BinderMonitor", "Process observer registered successfully");
      }
      if (out) AParcel_delete(out);
    } else {
      LOGE_TAG("BinderMonitor",
               "prepareTransaction failed for registerProcessObserver");
    }
  }

  AIBinder_Class* display_callback_clazz =
      AIBinder_Class_define("android.hardware.display.IDisplayManagerCallback",
                            NoopCreate, NoopDestroy, DisplayCallbackTransact);
  g_state.display_callback_binder =
      AIBinder_new(display_callback_clazz, nullptr);
  if (!g_state.display_callback_binder) {
    LOGE_TAG("BinderMonitor",
             "Failed to allocate IDisplayManagerCallback binder");
    return false;
  }

  g_state.display_last_state = QueryIsInteractive();
  g_state.screen_interactive = g_state.display_last_state;
  if (g_state.display_callback)
    g_state.display_callback(g_state.display_last_state);

  {
    AParcel *in = nullptr, *out = nullptr;
    if (AIBinder_prepareTransaction(g_state.display_binder, &in) == STATUS_OK) {
      AParcel_writeInterfaceToken(in,
                                  "android.hardware.display.IDisplayManager");
      AParcel_writeStrongBinder(in, g_state.display_callback_binder);
      binder_status_t status = AIBinder_transact(
          g_state.display_binder,
          g_state.GetCode(TxCode::kRegisterDisplayCallback), &in, &out, 0);
      if (status != STATUS_OK) {
        LOGE_TAG("BinderMonitor",
                 "registerCallback (display) transaction failed, status={}",
                 status);
      } else {
        LOGI_TAG("BinderMonitor", "Display callback registered successfully");
      }
      if (out) AParcel_delete(out);
    } else {
      LOGE_TAG("BinderMonitor",
               "prepareTransaction failed for registerCallback (display)");
    }
  }

  // Initialize Power Save state and start polling thread
  g_state.power_save_last_state = QueryIsPowerSaveMode();
  if (g_state.power_save_callback) {
    g_state.power_save_callback(g_state.power_save_last_state);
  }

  g_state.stop_power_save_polling = false;
  g_state.power_save_poll_thread = std::thread(PollPowerSave);

  ABinderProcess_startThreadPool();
  LOGI_TAG("BinderMonitor", "BinderMonitor initialized");
  return true;
}

void BinderMonitor::SetProcessObserverCallbacks(
    ProcessObserverCallbacks callbacks) {
  g_state.process_callbacks = std::move(callbacks);
}

void BinderMonitor::SetDisplayStateCallback(DisplayStateCallback callback) {
  g_state.display_callback = std::move(callback);
}

void BinderMonitor::SetPowerSaveCallback(PowerSaveCallback callback) {
  g_state.power_save_callback = std::move(callback);
}

bool BinderMonitor::IsPowerSave() {
  if (!g_state.power_binder) {
    LOGE_TAG("BinderMonitor",
             "isPowerSave called before successful initialize()");
    return false;
  }
  uint32_t tx = g_state.GetCode(TxCode::kIsPowerSaveMode);
  if (!tx) return false;
  return TransactReadInt32(g_state.power_binder, tx, "android.os.IPowerManager",
                           0) != 0;
}

int32_t BinderMonitor::GetZenMode() {
  if (!g_state.notification_binder) {
    LOGE_TAG("BinderMonitor",
             "getZenMode called before successful initialize()");
    return -1;
  }
  uint32_t tx = g_state.GetCode(TxCode::kGetZenMode);
  if (!tx) return -1;
  return TransactReadInt32(g_state.notification_binder, tx,
                           "android.app.INotificationManager");
}

std::string BinderMonitor::GetPackageNameForUid(int32_t uid) {
  if (!g_state.package_binder) {
    LOGE_TAG("BinderMonitor",
             "getPackageNameForUid called before successful initialize()");
    return "";
  }
  uint32_t tx = g_state.GetCode(TxCode::kGetPackageNameForUid);
  if (!tx) return "";
  return TransactReadString(g_state.package_binder, tx,
                            "android.content.pm.IPackageManager", uid);
}

void BinderMonitor::JoinThreadPool() { ABinderProcess_joinThreadPool(); }

}  // namespace encore
