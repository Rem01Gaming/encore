/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef ENCORE_TWEAKS_OVERLAY_LAYOUT_H_
#define ENCORE_TWEAKS_OVERLAY_LAYOUT_H_

#include <cstddef>
#include <string>
#include <vector>

namespace encore {

struct OverlayRow {
  std::string label;
  std::vector<std::string> cells;
};

struct OverlayLine {
  std::string label;
  std::string value;
};

struct OverlayMinWidths {
  size_t label = 0;
  std::vector<size_t> cells;
};

std::vector<OverlayLine> AlignRows(std::vector<OverlayRow> rows,
                                   const OverlayMinWidths& min_widths = {});

std::string SerializeLines(const std::vector<OverlayLine>& lines);

}  // namespace encore

#endif  // ENCORE_TWEAKS_OVERLAY_LAYOUT_H_
