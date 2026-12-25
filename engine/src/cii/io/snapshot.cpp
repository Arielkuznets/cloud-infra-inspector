#include "cii/io/snapshot.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <system_error>

#include "cii/io/json_file.hpp"
#include "cii/util/error.hpp"

namespace cii::io {

namespace fs = std::filesystem;

using util::check_limit;
using util::InputError;
using util::LimitId;

namespace {

// The files that every region must have: the parts of the network that the
// engine analyzes. AWS writes each of them, even when its list is empty.
constexpr std::array kRequiredFiles{
    "Vpcs",           "Subnets",      "RouteTables",       "InternetGateways", "NetworkAcls",
    "SecurityGroups", "Reservations", "NetworkInterfaces", "Addresses"};

using FileList = std::vector<fs::path>;

// Returns all the files in the folder and in its sub-folders. Stops as soon as
// there are too many of them, or they are too large together.
// Time: O(n) for n files. Memory: O(n).
FileList list_files(const fs::path& folder, const util::Limits& limits) {
  FileList files;
  std::uint64_t bytes = 0;
  std::error_code error;  // a folder that cannot be opened acts like an empty one
  for (const auto& entry : fs::recursive_directory_iterator(folder, error)) {
    if (entry.is_regular_file()) {
      files.push_back(entry.path());
      bytes += entry.file_size();
      check_limit(files.size(), limits.snapshot_files, LimitId::SnapshotFiles, "too many files");
      check_limit(bytes, limits.snapshot_bytes, LimitId::SnapshotBytes, "the folder is too large");
    }
  }
  return files;
}

// Reads one file of a region, and returns the list that is in it. AWS writes the
// list under the name of the file: Vpcs.json is {"Vpcs": [...]}.
nlohmann::json read_list(const fs::path& path, const util::Limits& limits) {
  const std::string name = path.stem().string();
  const nlohmann::json data = read_json_file(path, limits);
  if (!data.contains(name) || !data[name].is_array()) {
    throw InputError(path.string() + ": there is no list called " + name);
  }
  if (data.contains("NextToken")) {
    throw InputError(path.string() + ": the list is not complete (NextToken)");
  }
  return data[name];
}

// Reads the required files of one region into a RegionFiles table (map).
RegionFiles read_region(const fs::path& folder, const util::Limits& limits) {
  RegionFiles files;
  for (const std::string name : kRequiredFiles)  // for every file
  {
    files[name] = read_list(folder / (name + ".json"), limits);  // add file to region map
  }
  return files;
}

// True if the file is one of those that read_region read.
bool was_read(const fs::path& file, const Snapshot& snapshot) {
  const std::string region = file.parent_path().filename().string();
  const std::string name = file.stem().string();
  return file.extension() == ".json" && snapshot.regions.contains(region) &&
         snapshot.regions.at(region).contains(name);
}

// Returns a warning for every file that was not read.
// Time: O(n log n) for n files, because of the sort. Memory: O(n).
std::vector<std::string> find_unread_files(const FileList& files, const Snapshot& snapshot) {
  std::vector<std::string> warnings;
  for (const fs::path& file : files) {
    if (!was_read(file, snapshot)) {
      warnings.push_back(file.string() + ": this file is not analyzed");
    }
  }
  std::ranges::sort(warnings);  // a folder has no fixed order of files
  return warnings;
}

}  // namespace

Snapshot read_snapshot(const fs::path& folder, const util::Limits& limits) {
  const FileList files = list_files(folder, limits);
  Snapshot snapshot;
  std::error_code error;  // with it, a folder that cannot be opened acts like an empty one
  // for every folder, that is a region
  for (const auto& entry : fs::directory_iterator(folder, error)) {
    if (entry.is_directory()) {
      const std::string region = entry.path().filename().string();
      snapshot.regions[region] = read_region(entry.path(), limits);  // add to snapshot map
    }
  }
  if (snapshot.regions.empty()) {
    throw InputError(folder.string() + ": no such folder, or no region folders in it");
  }
  snapshot.warnings = find_unread_files(files, snapshot);
  return snapshot;
}

}  // namespace cii::io
