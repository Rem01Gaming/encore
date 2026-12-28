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

#include "fas/elf_symbols.h"

#include <elf.h>
#include <encore_fas_uapi.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string_view>

namespace encore {
namespace fas {
namespace {

constexpr std::string_view kDequeueSymbols[] = {
    "_ZN7android7Surface13dequeueBufferEPP19ANativeWindowBufferPi",
    "_ZN7android7Surface21dequeueBufferInternalEP13ANativeWindowPP19ANativeWindowBufferPi",
};

constexpr std::string_view kQueueSymbols[] = {
    "_ZN7android7Surface11queueBufferEP19ANativeWindowBufferi",
    "_ZN7android7Surface11queueBufferEP19ANativeWindowBufferiPNS_24SurfaceQueueBufferOutputE",
    "_ZN7android7Surface19queueBufferInternalEP13ANativeWindowP19ANativeWindowBufferi",
};

std::uint32_t KindOf(std::string_view name) {
  for (std::string_view dequeue : kDequeueSymbols) {
    if (name == dequeue) return FAS_PROBE_DEQUEUE;
  }
  for (std::string_view queue : kQueueSymbols) {
    if (name == queue) return FAS_PROBE_QUEUE;
  }
  return FAS_PROBE_NONE;
}

template <typename T>
bool ReadAt(const std::vector<char>& data, std::uint64_t offset, T& out) {
  if (offset > data.size() || data.size() - offset < sizeof(T)) return false;
  std::memcpy(&out, data.data() + offset, sizeof(T));
  return true;
}

}  // namespace

bool FindSurfaceProbes(const std::string& library, std::vector<Probe>& probes,
                       std::string& error) {
  probes.clear();
  std::ifstream file(library, std::ios::binary);
  if (!file) {
    error = "cannot open " + library;
    return false;
  }
  const std::vector<char> data{std::istreambuf_iterator<char>(file), {}};

  Elf64_Ehdr header{};
  if (!ReadAt(data, 0, header) ||
      std::memcmp(header.e_ident, ELFMAG, SELFMAG) != 0 ||
      header.e_ident[EI_CLASS] != ELFCLASS64) {
    error = library + " is not a 64-bit ELF file";
    return false;
  }

  std::vector<Elf64_Phdr> segments;
  for (unsigned i = 0; i < header.e_phnum; ++i) {
    Elf64_Phdr segment{};
    if (!ReadAt(data, header.e_phoff + i * sizeof(segment), segment)) break;
    if (segment.p_type == PT_LOAD) segments.push_back(segment);
  }

  auto section_at = [&](unsigned index, Elf64_Shdr& out) {
    return index < header.e_shnum &&
           ReadAt(data, header.e_shoff + index * sizeof(out), out);
  };

  for (unsigned i = 0; i < header.e_shnum; ++i) {
    Elf64_Shdr table{};
    Elf64_Shdr strings{};
    if (!section_at(i, table)) break;
    if (table.sh_type != SHT_DYNSYM && table.sh_type != SHT_SYMTAB) continue;
    if (!section_at(table.sh_link, strings) ||
        strings.sh_offset > data.size() ||
        data.size() - strings.sh_offset < strings.sh_size) {
      continue;
    }

    for (std::uint64_t n = 0; n < table.sh_size / sizeof(Elf64_Sym); ++n) {
      Elf64_Sym symbol{};
      if (!ReadAt(data, table.sh_offset + n * sizeof(symbol), symbol)) break;
      if (ELF64_ST_TYPE(symbol.st_info) != STT_FUNC ||
          symbol.st_shndx == SHN_UNDEF || symbol.st_name >= strings.sh_size) {
        continue;
      }
      const char* start = data.data() + strings.sh_offset + symbol.st_name;
      const std::string_view name(
          start, strnlen(start, strings.sh_size - symbol.st_name));
      const std::uint32_t kind = KindOf(name);
      if (kind == FAS_PROBE_NONE) continue;

      for (const Elf64_Phdr& segment : segments) {
        if (symbol.st_value < segment.p_vaddr ||
            symbol.st_value - segment.p_vaddr >= segment.p_filesz) {
          continue;
        }
        const std::uint64_t offset =
            symbol.st_value - segment.p_vaddr + segment.p_offset;
        const bool seen =
            std::any_of(probes.begin(), probes.end(),
                        [&](const Probe& p) { return p.offset == offset; });
        if (!seen && probes.size() < FAS_MAX_PROBES) {
          probes.push_back({kind, offset, std::string(name)});
        }
        break;
      }
    }
  }

  auto has = [&](std::uint32_t kind) {
    return std::any_of(probes.begin(), probes.end(),
                       [&](const Probe& p) { return p.kind == kind; });
  };
  if (!has(FAS_PROBE_DEQUEUE) || !has(FAS_PROBE_QUEUE)) {
    error = "Surface::dequeueBuffer/queueBuffer not found in " + library;
    return false;
  }
  return true;
}

}  // namespace fas
}  // namespace encore
