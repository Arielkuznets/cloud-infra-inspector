#include "cii/io/json_file.hpp"

#include <fstream>
#include <sstream>
#include <string>

#include "cii/io/json_limits.hpp"
#include "cii/util/error.hpp"

namespace cii::io {

using util::check_limit;
using util::InputError;
using util::LimitExceeded;
using util::LimitId;

namespace {

// Windows PowerShell saves text as UTF-16 unless it is told otherwise. Such a
// file starts with the bytes FF FE or FE FF, which UTF-8 never uses.
void reject_utf16(const std::string& text) {
  if (text.starts_with("\xFF\xFE") || text.starts_with("\xFE\xFF")) {
    throw InputError(
        "the file is UTF-16, not UTF-8. In PowerShell save it with: "
        "Out-File -Encoding utf8");
  }
}

// Reads the whole file into one string.
std::string read_text(const std::filesystem::path& path, const util::Limits& limits) {
  std::ifstream file(path);
  if (!file) {
    throw InputError("cannot open the file");
  }
  const std::uint64_t bytes = std::filesystem::file_size(path);
  check_limit(bytes, limits.file_bytes, LimitId::FileBytes, "the file is too large");
  std::ostringstream buffer;
  buffer << file.rdbuf();  // copies everything that is in the file
  std::string text = buffer.str();
  reject_utf16(text);
  return text;
}

// Turns the text into a tree of values. The library does the work, and its
// errors become InputError, so the rest of the engine never meets them.
nlohmann::json parse_json(const std::string& text) {
  try {
    return nlohmann::json::parse(text);
  } catch (const nlohmann::json::exception& e) {
    // The message can quote a long string from the file: keep only its start.
    throw InputError(std::string(e.what()).substr(0, 200));
  }
}

}  // namespace

nlohmann::json read_json_file(const std::filesystem::path& path, const util::Limits& limits) {
  const std::string name = path.string() + ": ";
  try {
    const std::string text = read_text(path, limits);
    check_json_limits(text, limits);
    return parse_json(text);
  } catch (const LimitExceeded& e) {
    throw LimitExceeded(e.limit, name + e.what());
  } catch (const InputError& e) {
    throw InputError(name + e.what());
  }
}

}  // namespace cii::io
