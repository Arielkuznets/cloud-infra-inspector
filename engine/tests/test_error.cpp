// Unit tests for util/error.hpp: the error types of the engine.
#include <gtest/gtest.h>

#include <exception>
#include <type_traits>

#include "cii/util/error.hpp"

namespace {

using cii::util::InputError;
using cii::util::LimitExceeded;
using cii::util::LimitId;

// checks that an InputError is not a parent of LimitExceeded and the opposite.
// The compiler checks this.
static_assert(!std::is_base_of_v<InputError, LimitExceeded>);
static_assert(!std::is_base_of_v<LimitExceeded, InputError>);

// LimitExceeded keeps which limit was exceeded, and the message.
TEST(Errors, LimitExceededKeepsTheLimitAndTheMessage) {
  const LimitExceeded error(LimitId::JsonDepth, "33 brackets open at once");
  EXPECT_EQ(error.limit, LimitId::JsonDepth);  // is error limit remembered?
  EXPECT_STREQ(error.what(),
               "33 brackets open at once");  // is the error message remembered?
}

// A catch of std::exception gets the message of an engine error.
TEST(Errors, CatchOfStdExceptionGetsTheMessage) {
  try {
    throw InputError("SecurityGroups.json is missing");
  } catch (const std::exception& e) {
    EXPECT_STREQ(e.what(), "SecurityGroups.json is missing");
  }
}

}  // namespace
