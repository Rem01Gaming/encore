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

#include "tweaks/overlay_layout.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "rapidjson/document.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"

namespace encore {
namespace {

size_t DisplayWidth(const std::string& s) {
  return static_cast<size_t>(std::count_if(
      s.begin(), s.end(),
      [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

bool IsBlank(const OverlayRow& row) {
  return row.label.empty() &&
         std::all_of(row.cells.begin(), row.cells.end(),
                     [](const std::string& c) { return c.empty(); });
}

void PadLeft(std::string& s, size_t width) {
  const size_t w = DisplayWidth(s);
  if (w < width) s.insert(0, width - w, ' ');
}

void PadRight(std::string& s, size_t width) {
  const size_t w = DisplayWidth(s);
  if (w < width) s.append(width - w, ' ');
}

}  // namespace

std::vector<OverlayLine> AlignRows(std::vector<OverlayRow> rows,
                                   const OverlayMinWidths& min_widths) {
  std::erase_if(rows, IsBlank);

  size_t label_width = min_widths.label;
  size_t columns = min_widths.cells.size();
  for (const OverlayRow& row : rows) {
    label_width = std::max(label_width, DisplayWidth(row.label));
    columns = std::max(columns, row.cells.size());
  }

  std::vector<size_t> widths(columns, 0);
  for (size_t i = 0; i < min_widths.cells.size(); ++i) {
    widths[i] = min_widths.cells[i];
  }
  for (const OverlayRow& row : rows) {
    for (size_t i = 0; i < row.cells.size(); ++i) {
      widths[i] = std::max(widths[i], DisplayWidth(row.cells[i]));
    }
  }

  std::vector<OverlayLine> lines;
  lines.reserve(rows.size());
  for (OverlayRow& row : rows) {
    OverlayLine line;
    line.label = std::move(row.label);
    PadRight(line.label, label_width);
    line.label.push_back(' ');

    row.cells.resize(columns);
    for (size_t i = 0; i < columns; ++i) {
      if (i > 0) line.value.push_back(' ');
      PadLeft(row.cells[i], widths[i]);
      line.value += row.cells[i];
    }
    lines.push_back(std::move(line));
  }
  return lines;
}

std::string SerializeLines(const std::vector<OverlayLine>& lines) {
  rapidjson::Document doc;
  doc.SetObject();
  rapidjson::Document::AllocatorType& alloc = doc.GetAllocator();

  rapidjson::Value array(rapidjson::kArrayType);
  for (const OverlayLine& line : lines) {
    rapidjson::Value item(rapidjson::kObjectType);
    item.AddMember(
        "label",
        rapidjson::Value(line.label.c_str(),
                         static_cast<rapidjson::SizeType>(line.label.size()),
                         alloc),
        alloc);
    item.AddMember(
        "value",
        rapidjson::Value(line.value.c_str(),
                         static_cast<rapidjson::SizeType>(line.value.size()),
                         alloc),
        alloc);
    array.PushBack(item, alloc);
  }
  doc.AddMember("rows", array, alloc);

  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  doc.Accept(writer);
  return std::string(buffer.GetString(), buffer.GetSize());
}

}  // namespace encore
