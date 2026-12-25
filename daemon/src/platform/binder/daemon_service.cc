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

#include "platform/binder/daemon_service.h"

#include <sys/stat.h>

#include <atomic>
#include <string>
#include <utility>

#include "platform/binder/binder_ndk.h"
#include "util/log.h"

namespace encore {
namespace {

constexpr char kTag[] = "DaemonService";
constexpr char kServiceName[] = "encore_daemon";

constexpr char kInterfaceDescriptor[] = "com.rem01gaming.encore.IEncoreDaemon";

constexpr char kZygiskCallbackDescriptor[] =
    "com.rem01gaming.encore.IEncoreZygiskCallback";

enum class Code : uint32_t {
  kPing = FIRST_CALL_TRANSACTION,
  kRegisterZygiskCallback,
  kGetStatusJson,
  kGetOverlayData,
  kReloadConfig,
  kOnPowerSaveChanged,
};

enum class ZygiskCallbackCode : uint32_t {
  kResolveBinderTxCode = FIRST_CALL_TRANSACTION,
  kShowToast,
  kGetSettingValue,
  kSetSettingValue,
};

constexpr uid_t kAidSystem = 1000;
constexpr uid_t kFirstApplicationUid = 10000;
constexpr uid_t kUnknownUid = static_cast<uid_t>(-1);
constexpr char kSystemUiPackage[] = "com.android.systemui";
constexpr char kDataDir[] = "/data/user_de/0/";

uid_t LookupPackageUid(const std::string& package) {
  struct stat st;
  if (stat((kDataDir + package).c_str(), &st) != 0) return kUnknownUid;
  return st.st_uid;
}


bool CallerAllowed() {
  static std::atomic<uid_t> system_ui_uid{kUnknownUid};

  const uid_t uid = AIBinder_getCallingUid();
  if (uid == 0 || uid == kAidSystem) return true;
  if (uid < kFirstApplicationUid) return false;
  if (uid == system_ui_uid.load()) return true;

  const uid_t resolved = LookupPackageUid(kSystemUiPackage);
  system_ui_uid.store(resolved);
  return resolved != kUnknownUid && uid == resolved;
}

void WriteStatusOk(AParcel* out) {
  AStatus* status = AStatus_newOk();
  AParcel_writeStatusHeader(out, status);
  AStatus_delete(status);
}

void WriteStatusSecurityException(AParcel* out) {
  AStatus* status = AStatus_fromExceptionCode(EX_SECURITY);
  AParcel_writeStatusHeader(out, status);
  AStatus_delete(status);
}

bool StringAllocator(void* data, int32_t size, char** out) {
  if (size < 0) return false;
  auto* str = static_cast<std::string*>(data);
  str->resize(size > 0 ? static_cast<size_t>(size) - 1 : 0);
  *out = str->data();
  return true;
}

void* OnCreate(void* args) { return args; }
void OnDestroy(void*) {}

binder_status_t CallbackTransact(AIBinder*, transaction_code_t, const AParcel*,
                                 AParcel*) {
  return STATUS_UNKNOWN_TRANSACTION;
}

AIBinder_Class* ZygiskCallbackClass() {
  static AIBinder_Class* clazz = AIBinder_Class_define(
      kZygiskCallbackDescriptor, OnCreate, OnDestroy, CallbackTransact);
  return clazz;
}

binder_status_t OnTransact(AIBinder* binder, transaction_code_t code,
                           const AParcel* in, AParcel* out) {
  if (!CallerAllowed()) {
    LOGW_TAG(kTag, "Rejected transaction {} from uid {}", code,
             AIBinder_getCallingUid());
    WriteStatusSecurityException(out);
    return STATUS_OK;
  }

  auto* self = static_cast<DaemonService*>(AIBinder_getUserData(binder));
  const DaemonService::Callbacks& callbacks = self->callbacks();

  switch (static_cast<Code>(code)) {
    case Code::kPing: {
      WriteStatusOk(out);
      AParcel_writeBool(out, true);
      return STATUS_OK;
    }
    case Code::kGetStatusJson: {
      const std::string json =
          callbacks.get_status_json ? callbacks.get_status_json() : "{}";
      WriteStatusOk(out);
      AParcel_writeString(out, json.c_str(), static_cast<int32_t>(json.size()));
      return STATUS_OK;
    }
    case Code::kReloadConfig: {
      const bool reloaded =
          callbacks.reload_config ? callbacks.reload_config() : false;
      if (!reloaded) {
        LOGE_TAG(kTag, "ReloadConfig: callback reported failure");
      }
      WriteStatusOk(out);
      return STATUS_OK;
    }
    case Code::kOnPowerSaveChanged: {
      bool enabled = false;
      if (AParcel_readBool(in, &enabled) != STATUS_OK) return STATUS_BAD_VALUE;
      if (callbacks.on_power_save_changed) {
        callbacks.on_power_save_changed(enabled);
      }
      return STATUS_OK;
    }
    case Code::kRegisterZygiskCallback: {
      AIBinder* callback = nullptr;
      if (AParcel_readStrongBinder(in, &callback) != STATUS_OK || !callback ||
          !self->SetZygiskCallback(callback)) {
        AStatus* status = AStatus_fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        AParcel_writeStatusHeader(out, status);
        AStatus_delete(status);
        return STATUS_OK;
      }
      LOGI_TAG(kTag, "Zygisk callback registered");
      WriteStatusOk(out);
      return STATUS_OK;
    }
    case Code::kGetOverlayData: {
      const std::string json =
          callbacks.get_overlay_data ? callbacks.get_overlay_data() : "{}";
      WriteStatusOk(out);
      AParcel_writeString(out, json.c_str(), static_cast<int32_t>(json.size()));
      return STATUS_OK;
    }
  }

  LOGW_TAG(kTag, "Unknown transaction code {}", code);
  return STATUS_UNKNOWN_TRANSACTION;
}

}  // namespace

void* DaemonService::CookieFor(uintptr_t generation) {
  return reinterpret_cast<void*>(generation);
}

DaemonService& DaemonService::Get() {
  static DaemonService instance;
  return instance;
}

DaemonService::~DaemonService() {
  std::lock_guard<std::mutex> lock(callback_mutex_);
  if (callback_) {
    AIBinder_unlinkToDeath(callback_, callback_death_recipient_,
                           CookieFor(callback_generation_));
    AIBinder_decStrong(callback_);
    callback_ = nullptr;
  }
  if (callback_death_recipient_) {
    AIBinder_DeathRecipient_delete(callback_death_recipient_);
  }
}

void DaemonService::SetCallbacks(Callbacks callbacks) {
  callbacks_ = std::move(callbacks);
}

bool DaemonService::Start() {
  if (!ABinderProcess_isThreadPoolStarted()) {
    ABinderProcess_startThreadPool();
  }

  AIBinder_Class* clazz = AIBinder_Class_define(kInterfaceDescriptor, OnCreate,
                                                OnDestroy, OnTransact);
  if (!clazz) {
    LOGE_TAG(kTag, "AIBinder_Class_define failed");
    return false;
  }

  binder_ = AIBinder_new(clazz, this);
  if (!binder_) {
    LOGE_TAG(kTag, "AIBinder_new failed");
    return false;
  }

  callback_death_recipient_ =
      AIBinder_DeathRecipient_new(&DaemonService::OnCallbackDied);
  if (!callback_death_recipient_) {
    LOGE_TAG(kTag, "AIBinder_DeathRecipient_new failed");
    return false;
  }

  const binder_status_t status =
      AServiceManager_addService(binder_, kServiceName);
  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "AServiceManager_addService(\"{}\") failed, status={}",
             kServiceName, status);
    return false;
  }

  LOGI_TAG(kTag, "Registered '{}' with servicemanager", kServiceName);
  return true;
}

bool DaemonService::SetZygiskCallback(AIBinder* callback) {
  if (!AIBinder_associateClass(callback, ZygiskCallbackClass())) {
    LOGE_TAG(kTag, "Callback does not implement {}", kZygiskCallbackDescriptor);
    AIBinder_decStrong(callback);
    return false;
  }

  std::lock_guard<std::mutex> lock(callback_mutex_);
  if (callback_) {
    AIBinder_unlinkToDeath(callback_, callback_death_recipient_,
                           CookieFor(callback_generation_));
    AIBinder_decStrong(callback_);
    callback_ = nullptr;
  }

  ++callback_generation_;
  const binder_status_t status = AIBinder_linkToDeath(
      callback, callback_death_recipient_, CookieFor(callback_generation_));
  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "linkToDeath failed, status={}", status);
    AIBinder_decStrong(callback);
    return false;
  }
  callback_ = callback;
  callback_cv_.notify_all();
  return true;
}

void DaemonService::OnCallbackDied(void* cookie) {
  auto& self = DaemonService::Get();
  std::lock_guard<std::mutex> lock(self.callback_mutex_);
  if (cookie != CookieFor(self.callback_generation_)) {
    LOGD_TAG(kTag, "Ignoring death notice for a replaced Zygisk callback");
    return;
  }

  LOGW_TAG(kTag, "Zygisk callback died (does systemui restarted?)");
  if (self.callback_) {
    AIBinder_decStrong(self.callback_);
    self.callback_ = nullptr;
  }
}

bool DaemonService::WaitForZygiskCallback(std::chrono::milliseconds timeout) {
  std::unique_lock<std::mutex> lock(callback_mutex_);
  return callback_cv_.wait_for(lock, timeout,
                               [this] { return callback_ != nullptr; });
}

std::optional<std::string> DaemonService::Resolve(std::string_view query) {
  AIBinder* callback;
  {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    if (!callback_) return std::nullopt;
    callback = callback_;
    AIBinder_incStrong(callback);
  }

  AParcel* in = nullptr;
  if (AIBinder_prepareTransaction(callback, &in) != STATUS_OK) {
    LOGE_TAG(kTag, "Resolve: prepareTransaction failed");
    AIBinder_decStrong(callback);
    return std::nullopt;
  }
  AParcel_writeInterfaceToken(in, kZygiskCallbackDescriptor);
  AParcel_writeString(in, query.data(), static_cast<int32_t>(query.size()));

  AParcel* out = nullptr;
  const binder_status_t status = AIBinder_transact(
      callback, static_cast<transaction_code_t>(
            ZygiskCallbackCode::kResolveBinderTxCode),
      &in, &out, 0);
  AIBinder_decStrong(callback);

  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "Resolve(\"{}\"): transact failed, status={}", query,
             status);
    if (out) AParcel_delete(out);
    return std::nullopt;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  const bool ok = st && AStatus_isOk(st);
  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGW_TAG(kTag, "Resolve(\"{}\") failed: {}", query, desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
    AParcel_delete(out);
    return std::nullopt;
  }
  AStatus_delete(st);

  std::string value;
  AParcel_readString(out, &value, StringAllocator);
  AParcel_delete(out);
  return value;
}

std::optional<std::string> DaemonService::GetSettingValue(
    std::string_view table, std::string_view key) {
  AIBinder* callback;
  {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    if (!callback_) return std::nullopt;
    callback = callback_;
    AIBinder_incStrong(callback);
  }

  AParcel* in = nullptr;
  if (AIBinder_prepareTransaction(callback, &in) != STATUS_OK) {
    LOGE_TAG(kTag, "GetSettingValue: prepareTransaction failed");
    AIBinder_decStrong(callback);
    return std::nullopt;
  }
  AParcel_writeInterfaceToken(in, kZygiskCallbackDescriptor);
  AParcel_writeString(in, table.data(), static_cast<int32_t>(table.size()));
  AParcel_writeString(in, key.data(), static_cast<int32_t>(key.size()));

  AParcel* out = nullptr;
  const binder_status_t status = AIBinder_transact(
      callback,
      static_cast<transaction_code_t>(ZygiskCallbackCode::kGetSettingValue),
      &in, &out, 0);
  AIBinder_decStrong(callback);

  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "GetSettingValue(\"{}/{}\"): transact failed, status={}",
             table, key, status);
    if (out) AParcel_delete(out);
    return std::nullopt;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  const bool ok = st && AStatus_isOk(st);
  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGW_TAG(kTag, "GetSettingValue(\"{}/{}\") failed: {}", table, key, desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
    AParcel_delete(out);
    return std::nullopt;
  }
  AStatus_delete(st);

  std::string value;
  AParcel_readString(out, &value, StringAllocator);
  AParcel_delete(out);
  return value;
}

bool DaemonService::SetSettingValue(std::string_view table,
                                     std::string_view key,
                                     std::string_view value) {
  AIBinder* callback;
  {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    if (!callback_) {
      LOGW_TAG(kTag, "SetSettingValue: no Zygisk callback registered yet");
      return false;
    }
    callback = callback_;
    AIBinder_incStrong(callback);
  }

  AParcel* in = nullptr;
  if (AIBinder_prepareTransaction(callback, &in) != STATUS_OK) {
    LOGE_TAG(kTag, "SetSettingValue: prepareTransaction failed");
    AIBinder_decStrong(callback);
    return false;
  }
  AParcel_writeInterfaceToken(in, kZygiskCallbackDescriptor);
  AParcel_writeString(in, table.data(), static_cast<int32_t>(table.size()));
  AParcel_writeString(in, key.data(), static_cast<int32_t>(key.size()));
  AParcel_writeString(in, value.data(), static_cast<int32_t>(value.size()));

  AParcel* out = nullptr;
  const binder_status_t status = AIBinder_transact(
      callback,
      static_cast<transaction_code_t>(ZygiskCallbackCode::kSetSettingValue),
      &in, &out, 0);
  AIBinder_decStrong(callback);

  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "SetSettingValue(\"{}/{}\"): transact failed, status={}",
             table, key, status);
    if (out) AParcel_delete(out);
    return false;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  const bool ok = st && AStatus_isOk(st);
  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGW_TAG(kTag, "SetSettingValue(\"{}/{}\") failed: {}", table, key, desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
  } else if (st) {
    AStatus_delete(st);
  }
  AParcel_delete(out);
  return ok;
}

bool DaemonService::ShowToast(int duration, std::string_view message) {
  AIBinder* callback;
  {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    if (!callback_) {
      LOGW_TAG(kTag, "ShowToast: no Zygisk callback registered yet");
      return false;
    }
    callback = callback_;
    AIBinder_incStrong(callback);
  }

  AParcel* in = nullptr;
  if (AIBinder_prepareTransaction(callback, &in) != STATUS_OK) {
    LOGE_TAG(kTag, "ShowToast: prepareTransaction failed");
    AIBinder_decStrong(callback);
    return false;
  }
  AParcel_writeInterfaceToken(in, kZygiskCallbackDescriptor);
  AParcel_writeInt32(in, duration);
  AParcel_writeString(in, message.data(), static_cast<int32_t>(message.size()));

  AParcel* out = nullptr;
  const binder_status_t status =
      AIBinder_transact(callback,
                       static_cast<transaction_code_t>(ZygiskCallbackCode::kShowToast),
                       &in, &out, 0);
  AIBinder_decStrong(callback);

  if (status != STATUS_OK) {
    LOGE_TAG(kTag, "ShowToast: transact failed, status={}", status);
    if (out) AParcel_delete(out);
    return false;
  }

  AStatus* st = nullptr;
  AParcel_readStatusHeader(out, &st);
  const bool ok = st && AStatus_isOk(st);
  if (!ok) {
    const char* desc = st ? AStatus_getDescription(st) : "null status";
    LOGW_TAG(kTag, "ShowToast failed: {}", desc);
    if (st) {
      AStatus_deleteDescription(desc);
      AStatus_delete(st);
    }
  } else if (st) {
    AStatus_delete(st);
  }
  AParcel_delete(out);
  return ok;
}

}  // namespace encore
