// Unit tests for io/json_limits.hpp: the check of a JSON text before parsing.
#include <gtest/gtest.h>

#include <string>

#include "cii/io/json_limits.hpp"
#include "cii/util/error.hpp"
#include "cii/util/limits.hpp"

namespace {

using cii::io::check_json_limits;
using cii::util::LimitExceeded;
using cii::util::LimitId;
using cii::util::Limits;

// A small limit, so the texts in the tests stay short.
constexpr Limits kLimits{.json_depth = 3};

// 3 brackets open at once: exactly the limit.
TEST(JsonLimits, DepthAtTheLimitPasses) {
  EXPECT_NO_THROW(check_json_limits("[{[]}]", kLimits));
}

// 4 brackets open at once: one too many.
TEST(JsonLimits, DepthOverTheLimitIsStopped) {
  try {
    check_json_limits("[{[{}]}]", kLimits);
    FAIL() << "nothing was thrown";
  } catch (const LimitExceeded& e) {
    EXPECT_EQ(e.limit, LimitId::JsonDepth);
  }
}

// Many brackets, but never more than 2 open at once.
TEST(JsonLimits, ManyPairsSideBySidePass) {
  EXPECT_NO_THROW(check_json_limits("[[],{},[],{},[]]", kLimits));
}

// The JSON is broken here, but only the parser reports that.
TEST(JsonLimits, ClosingBracketFirstPasses) {
  EXPECT_NO_THROW(check_json_limits("]", kLimits));
}

// Brackets inside a string are only text, so they do not count.
TEST(JsonLimits, BracketsInsideAStringDoNotCount) {
  const std::string text = R"([{"a":"[["},{"a":"[["},{"a":"[["}])";
  EXPECT_NO_THROW(check_json_limits(text, kLimits));
}

// 4 real brackets are open. A ] inside a string does not close any of them.
TEST(JsonLimits, ClosingBracketInsideAStringClosesNothing) {
  const std::string text = R"(["]",["]",["]",["]"]]]])";
  EXPECT_THROW(check_json_limits(text, kLimits), LimitExceeded);
}

// \" is a quote inside the text, and \\ is a backslash inside the text.
TEST(JsonLimits, BackslashGoesWithTheNextCharacter) {
  EXPECT_NO_THROW(check_json_limits(R"(["\"[[["])", kLimits));
  EXPECT_THROW(check_json_limits(R"(["\\",[[[]]]])", kLimits), LimitExceeded);
}

// A file that was cut in the middle of a string: only the parser reports it.
TEST(JsonLimits, StringThatNeverClosesPasses) {
  EXPECT_NO_THROW(check_json_limits(R"(["abc\)", kLimits));
}

// A small limit for the length only, so nothing else can stop these texts.
constexpr Limits kShortStrings{.string_bytes = 8};

// 8 characters between the quotes: exactly the limit.
TEST(JsonLimits, StringAtTheLimitPasses) {
  EXPECT_NO_THROW(check_json_limits(R"(["12345678"])", kShortStrings));
}

// 9 characters between the quotes: one too many.
TEST(JsonLimits, StringOverTheLimitIsStopped) {
  try {
    check_json_limits(R"(["123456789"])", kShortStrings);
    FAIL() << "nothing was thrown";
  } catch (const LimitExceeded& e) {
    EXPECT_EQ(e.limit, LimitId::StringBytes);
  }
}

}  // namespace
