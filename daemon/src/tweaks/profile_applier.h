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

#ifndef ENCORE_TWEAKS_PROFILE_APPLIER_H_
#define ENCORE_TWEAKS_PROFILE_APPLIER_H_

#include "core/profile.h"
#include "data/config_store.h"
#include "tweaks/device_mitigation_store.h"

namespace encore {

// Applies profiles to the device by running the module's encore_profiler
// script with the right environment.
class ProfileApplier {
 public:
  // |config| and |mitigations| must outlive the applier.
  ProfileApplier(const ConfigStore& config,
                 const DeviceMitigationStore& mitigations)
      : config_(config), mitigations_(mitigations) {}

  ProfileApplier(const ProfileApplier&) = delete;
  ProfileApplier& operator=(const ProfileApplier&) = delete;

  // Runs the one-time common tweaks at daemon startup.
  void RunPerfCommon() const;

  // Applies |profile|.
  void Apply(const Profile& profile) const;

 private:
  // Exports the ENCORE_* environment consumed by the profiler script.
  void SetProfilerEnv() const;

  const ConfigStore& config_;
  const DeviceMitigationStore& mitigations_;
};

}  // namespace encore

#endif  // ENCORE_TWEAKS_PROFILE_APPLIER_H_
