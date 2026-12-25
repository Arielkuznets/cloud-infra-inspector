// Reads one JSON file of the input.
#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>

#include "cii/util/limits.hpp"

namespace cii::io {

// Reads the file and returns the tree of values that is written in it.
// Throws LimitExceeded if the file is over one of the limits, and InputError
// if it cannot be opened, is not UTF-8, or is not correct JSON. The message
// starts with the path of the file.
nlohmann::json read_json_file(const std::filesystem::path& path, const util::Limits& limits);

}  // namespace cii::io
