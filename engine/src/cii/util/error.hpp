// The engine's error types: the only exceptions it throws on purpose. Each one
// has its own exit code.
#pragma once

#include <stdexcept>
#include <string>

#include "cii/util/limits.hpp"

namespace cii::util {

// Something in the input is wrong, such as a missing file or broken JSON.
// Exit code 2.
struct InputError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// The input is over one of the limits. Exit code 3.
struct LimitExceeded : std::runtime_error {
  LimitId limit;

  LimitExceeded(LimitId id, const std::string& detail)
      : std::runtime_error(detail), limit(id) {}
};

// A bug in the engine: a state that should never happen. Exit code 4.
struct InternalError : std::logic_error {
  using std::logic_error::logic_error;
};

}  // namespace cii::util
