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

#include "app/android_delegate.h"

#include "platform/binder/daemon_service.h"
#include "platform/system/system_util.h"

namespace encore {

void AndroidDelegate::ApplyProfile(const Profile& profile) {
  applier_->Apply(profile);
}

bool AndroidDelegate::IsDoNotDisturbEnabled() {
  return binder_->GetZenMode() != 0;
}

void AndroidDelegate::SetDoNotDisturb(bool enabled) {
  ::encore::SetDoNotDisturb(enabled);
}

void AndroidDelegate::ShowBoostToast(const std::string& package) {
  constexpr int kToastLengthShort = 0;
  DaemonService::Get().ShowToast(kToastLengthShort, "Boosting " + package);
}

void AndroidDelegate::SetFasTarget(pid_t pid, const std::string& package,
                                   bool record) {
  collector_->SetTarget(pid, package, record);
}

}  // namespace encore
