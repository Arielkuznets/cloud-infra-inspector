#include "cii/io/json_limits.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "cii/util/error.hpp"

namespace cii::io {

using util::check_limit;
using util::LimitExceeded;
using util::LimitId;

namespace {

// text[open] is the quote that opens a string. Returns the index of the quote
// that closes it, or an index past the end of the text if nothing closes it.
// Throws LimitExceeded if the string is longer than limits.string_bytes.
std::size_t end_of_string(const std::string& text, std::size_t open, const util::Limits& limits) {
  std::size_t i = open + 1;
  while (i < text.size() && text[i] != '"') {
    // A backslash goes together with the next character: \" closes nothing.
    i += (text[i] == '\\') ? 2u : 1u;
  }
  const std::size_t length = i - open - 1;  // without the two quotes
  check_limit(length, limits.string_bytes, LimitId::StringBytes, "a string is too long");
  return i;
}

}  // namespace

// Time: O(n) for n characters, in one pass. Memory: O(1).
void check_json_limits(const std::string& text, const util::Limits& limits) {
  // How each character changes the number of open brackets. Any other character
  // changes nothing: [] gives 0 for a key that is not in the map.
  std::unordered_map<char, int> depth_change{{'[', 1}, {'{', 1}, {']', -1}, {'}', -1}};
  std::int64_t depth = 0;  // how many brackets are open now

  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '"') {
      // Jump over the string: the brackets inside it do not count.
      i = end_of_string(text, i, limits);
      continue;
    }
    depth += depth_change[text[i]];
    if (depth > limits.json_depth) {
      throw LimitExceeded(LimitId::JsonDepth, "too many brackets open at once");
    }
  }
}

}  // namespace cii::io
