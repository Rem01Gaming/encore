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

#ifndef ENCORE_FAS_ELF_SYMBOLS_H_
#define ENCORE_FAS_ELF_SYMBOLS_H_

#include <cstdint>
#include <string>
#include <vector>

namespace encore {
namespace fas {

struct Probe {
  std::uint32_t kind;
  std::uint64_t offset;
  std::string symbol;
};

bool FindSurfaceProbes(const std::string& library, std::vector<Probe>& probes,
                       std::string& error);

}  // namespace fas
}  // namespace encore

#endif  // ENCORE_FAS_ELF_SYMBOLS_H_
