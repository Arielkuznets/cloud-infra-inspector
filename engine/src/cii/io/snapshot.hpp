// Reads the whole input folder: the files that AWS exports for each region.
#pragma once

#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "cii/util/limits.hpp"

namespace cii::io {

// The files of one region. The key is the file's name without .json: "Vpcs". The
// value is the list that is in the file.
using RegionFiles = std::map<std::string, nlohmann::json>;

// Everything that was read from the input folder.
struct Snapshot {
  std::map<std::string, RegionFiles> regions;  // the key is a region: "us-east-2"
  std::vector<std::string> warnings;           // the files that were not read
};

// Reads the input folder, which has one sub-folder for each region. Throws
// InputError if it has no regions, or if a file that every region must have is
// missing or not correct, and LimitExceeded if the input is over a limit.
Snapshot read_snapshot(const std::filesystem::path& folder, const util::Limits& limits);

}  // namespace cii::io
