// Unit tests for io/snapshot.hpp: reading a whole export folder.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "cii/io/snapshot.hpp"
#include "cii/util/error.hpp"
#include "cii/util/limits.hpp"

namespace {

namespace fs = std::filesystem;

using cii::io::read_snapshot;
using cii::io::Snapshot;
using cii::util::InputError;
using cii::util::LimitExceeded;
using cii::util::Limits;

// Makes an input folder with one region, which has all nine files.
fs::path make_folder(const std::string& name) {
  const fs::path region = fs::path(testing::TempDir() + name) / "us-east-2";
  fs::create_directories(region);
  for (const std::string file :
       {"Vpcs", "Subnets", "RouteTables", "InternetGateways", "NetworkAcls", "SecurityGroups",
        "Reservations", "NetworkInterfaces", "Addresses"}) {
    std::ofstream(region / (file + ".json")) << "{\"" << file << "\": []}";
  }
  return region.parent_path();
}

TEST(Snapshot, RegionIsRead) {
  const Snapshot snapshot = read_snapshot(make_folder("good"), Limits{});
  EXPECT_EQ(snapshot.regions.at("us-east-2").size(), 9u);
  EXPECT_TRUE(snapshot.warnings.empty());
}

TEST(Snapshot, MissingFileIsStopped) {
  const fs::path folder = make_folder("missing");
  fs::remove(folder / "us-east-2" / "Vpcs.json");
  EXPECT_THROW(read_snapshot(folder, Limits{}), InputError);
}

TEST(Snapshot, WrongContentIsStopped) {
  const fs::path folder = make_folder("content");
  for (const std::string text : {"{}", R"({"Vpcs": 5})", R"({"Vpcs": [], "NextToken": "x"})"}) {
    std::ofstream(folder / "us-east-2" / "Vpcs.json") << text;
    EXPECT_THROW(read_snapshot(folder, Limits{}), InputError) << text;
  }
}

TEST(Snapshot, FolderWithoutRegionsIsStopped) {
  EXPECT_THROW(read_snapshot(testing::TempDir() + "no-such-folder", Limits{}), InputError);
}

TEST(Snapshot, OtherFileGivesAWarning) {
  const fs::path folder = make_folder("warning");
  const fs::path other = folder / "us-east-2" / "NatGateways.json";
  std::ofstream(other) << "{}";
  const Snapshot snapshot = read_snapshot(folder, Limits{});
  ASSERT_EQ(snapshot.warnings.size(), 1u);
  EXPECT_EQ(snapshot.warnings[0], other.string() + ": this file is not analyzed");
}

TEST(Snapshot, FolderOverALimitIsStopped) {
  const fs::path folder = make_folder("large");
  EXPECT_THROW(read_snapshot(folder, {.snapshot_files = 8}), LimitExceeded);
  EXPECT_THROW(read_snapshot(folder, {.snapshot_bytes = 100}), LimitExceeded);
}

}  // namespace
