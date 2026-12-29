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

#ifndef ENCORE_PLATFORM_GPU_ADRENO_BACKEND_H_
#define ENCORE_PLATFORM_GPU_ADRENO_BACKEND_H_

#include <memory>
#include <string>

#include "platform/gpu/gpu_backend.h"

namespace encore {

std::unique_ptr<GpuBackend> CreateAdrenoBackend(const std::string& root,
                                                bool writable);

}  // namespace encore

#endif  // ENCORE_PLATFORM_GPU_ADRENO_BACKEND_H_
