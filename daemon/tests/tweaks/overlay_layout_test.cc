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

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "rapidjson/document.h"

namespace encore {
namespace {

TEST(OverlayLayoutTest, LeftAlignsLabelsAndRightAlignsColumns) {
  const auto lines = AlignRows({{"policy0", {"804MHz", "5%"}},
                                {"battery", {"-1200mA", "77%"}},
                                {"gpu", {"1MHz", "100%"}}});
  ASSERT_EQ(lines.size(), 3u);
  EXPECT_EQ(lines[0].label, "policy0 ");
  EXPECT_EQ(lines[2].label, "gpu     ");
  EXPECT_EQ(lines[0].value, " 804MHz   5%");
  EXPECT_EQ(lines[1].value, "-1200mA  77%");
  EXPECT_EQ(lines[2].value, "   1MHz 100%");
}

TEST(OverlayLayoutTest, EveryLineHasTheSameWidth) {
  const auto lines = AlignRows({{"a", {"x"}}, {"bbbbb", {"yy", "z"}}, {"cc", {}}});
  for (const auto& line : lines) {
    EXPECT_EQ(line.label.size(), lines[0].label.size());
    EXPECT_EQ(line.value.size(), lines[0].value.size());
  }
}

TEST(OverlayLayoutTest, MinimumWidthsKeepColumnsStable) {
  OverlayMinWidths min;
  min.label = 7;
  min.cells = {7, 4};
  const auto lines = AlignRows({{"cpu", {"9MHz"}}}, min);
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0].label, "cpu     ");
  EXPECT_EQ(lines[0].value, "   9MHz     ");
}

TEST(OverlayLayoutTest, MissingCellsBecomeBlankColumns) {
  const auto lines = AlignRows({{"battery", {"", "77%"}}, {"x", {"5mA"}}});
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[0].value, "    77%");
  EXPECT_EQ(lines[1].value, "5mA    ");
}

TEST(OverlayLayoutTest, CountsCodePointsNotBytes) {
  const auto lines = AlignRows({{"Temp", {"1"}}, {"°C", {"2"}}});
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[1].label, "°C   ");
}

TEST(OverlayLayoutTest, DropsFullyEmptyRowsButKeepsPartialOnes) {
  const auto lines = AlignRows({{"", {}}, {"", {""}}, {"A", {}}, {"", {"v"}}});
  ASSERT_EQ(lines.size(), 2u);
}

TEST(OverlayLayoutTest, HandlesNoRows) {
  EXPECT_TRUE(AlignRows({}).empty());
  EXPECT_EQ(SerializeLines({}), R"({"rows":[]})");
}

TEST(OverlayLayoutTest, SerializesLinesInOrderWithEscaping) {
  const std::string json =
      SerializeLines({{"a ", "1\"q\""}, {"b ", "line\nbreak"}});
  rapidjson::Document doc;
  ASSERT_FALSE(doc.Parse(json.c_str()).HasParseError());
  const auto& rows = doc["rows"];
  ASSERT_TRUE(rows.IsArray());
  ASSERT_EQ(rows.Size(), 2u);
  EXPECT_STREQ(rows[0]["label"].GetString(), "a ");
  EXPECT_STREQ(rows[0]["value"].GetString(), "1\"q\"");
  EXPECT_STREQ(rows[1]["value"].GetString(), "line\nbreak");
}

}  // namespace
}  // namespace encore
