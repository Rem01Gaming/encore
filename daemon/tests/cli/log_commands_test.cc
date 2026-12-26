#include "cli/log_commands.h"

#include <gtest/gtest.h>

namespace encore {
namespace cli {
namespace {

TEST(FormatLogLine, ColorsByLevel) {
  EXPECT_EQ(FormatLogLine("2026-12-25 10:00:00.000 E tag: boom"),
            "\033[1;32m2026-12-25 10:00:00.000\033[0m "
            "\033[1;31mE tag: boom\033[0m");
  EXPECT_NE(
      FormatLogLine("2026-12-25 10:00:00.000 W tag: hmm").find("\033[1;33mW"),
      std::string::npos);
}

TEST(FormatLogLine, LeavesOtherLinesAlone) {
  EXPECT_EQ(FormatLogLine(""), "");
  EXPECT_EQ(FormatLogLine("  continuation of a multi-line message"),
            "  continuation of a multi-line message");
}

}  // namespace
}  // namespace cli
}  // namespace encore
