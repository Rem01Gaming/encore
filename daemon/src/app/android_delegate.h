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

#ifndef ENCORE_APP_ANDROID_DELEGATE_H_
#define ENCORE_APP_ANDROID_DELEGATE_H_

#include <string>

#include "app/profile_controller.h"
#include "fas/collector.h"
#include "platform/binder/binder_monitor.h"
#include "tweaks/profile_applier.h"

namespace encore {

class AndroidDelegate : public ProfileController::Delegate {
 public:
  AndroidDelegate(const ProfileApplier* applier, BinderMonitor* binder,
                  fas::Collector* collector)
      : applier_(applier), binder_(binder), collector_(collector) {}

  void ApplyProfile(const Profile& profile) override;
  bool IsDoNotDisturbEnabled() override;
  void SetDoNotDisturb(bool enabled) override;
  void ShowBoostToast(const std::string& package) override;
  void SetFasTarget(pid_t pid, const std::string& package,
                    bool record) override;

 private:
  const ProfileApplier* const applier_;
  BinderMonitor* const binder_;
  fas::Collector* const collector_;
};

}  // namespace encore

#endif  // ENCORE_APP_ANDROID_DELEGATE_H_
