// A check of a JSON text before it is parsed.
#pragma once

#include <string>

#include "cii/util/limits.hpp"

namespace cii::io {

// text is everything that is written in one JSON file, as one long string:
// text[0] is the first character in the file.
// Throws LimitExceeded if more than limits.json_depth brackets are open at
// once, or if one string inside the JSON is longer than limits.string_bytes.
// It does not check that the JSON is correct: the parser does that.
void check_json_limits(const std::string& text, const util::Limits& limits);

}  // namespace cii::io
