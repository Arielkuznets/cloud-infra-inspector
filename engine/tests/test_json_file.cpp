// Unit tests for io/json_file.hpp: reading one JSON file from the disk.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "cii/io/json_file.hpp"
#include "cii/util/error.hpp"
#include "cii/util/limits.hpp"

namespace {

using cii::io::read_json_file;
using cii::util::InputError;
using cii::util::LimitExceeded;
using cii::util::LimitId;
using cii::util::Limits;

// Writes a file for one test and returns its path. Tests can run at the same
// time, so each one uses file names of its own.
std::filesystem::path write_file(const std::string& name, const std::string& text) {
  std::filesystem::path path = testing::TempDir() + name;
  std::ofstream file(path);
  file << text;
  return path;
}

TEST(JsonFile, GoodFileIsRead) {
  const auto path = write_file("Good.json", R"({"Vpcs": [{"CidrBlock": "10.0.0.0/16"}]})");
  const nlohmann::json doc = read_json_file(path, Limits{});
  EXPECT_EQ(doc["Vpcs"][0]["CidrBlock"], "10.0.0.0/16");
}

// PowerShell starts a UTF-8 file with the bytes EF BB BF.
TEST(JsonFile, Utf8FromPowerShellIsRead) {
  const auto path = write_file("Utf8.json", "\xEF\xBB\xBF[80, 443]");
  EXPECT_EQ(read_json_file(path, Limits{})[1], 443);
}

// Reads a file that must fail. Returns the type of the error and its message.
std::string error_from(const std::filesystem::path& path, const Limits& limits = {}) {
  try {
    read_json_file(path, limits);
  } catch (const LimitExceeded& e) {
    return std::string("LimitExceeded: ") + e.what();
  } catch (const InputError& e) {
    return std::string("InputError: ") + e.what();
  }
  return "no error";
}

TEST(JsonFile, MissingFileIsStopped) {
  const std::string path = testing::TempDir() + "Missing.json";
  EXPECT_EQ(error_from(path), "InputError: " + path + ": cannot open the file");
}

// The message says where the mistake is: here, a wrong bracket.
TEST(JsonFile, BrokenJsonIsStopped) {
  const auto path = write_file("Broken.json", R"({"Vpcs": [})");
  const std::string error = error_from(path);
  EXPECT_TRUE(error.starts_with("InputError: " + path.string() + ": ")) << error;
  EXPECT_NE(error.find("line 1, column 11"), std::string::npos) << error;
}

// The JSON is correct, but no number type can hold this value.
TEST(JsonFile, HugeNumberIsStopped) {
  const auto path = write_file("Number.json", "[1e999]");
  const std::string error = error_from(path);
  EXPECT_TRUE(error.starts_with("InputError: " + path.string() + ": ")) << error;
}

// The library quotes the broken string in its message: only the start is kept.
TEST(JsonFile, LongMessageIsCut) {
  const std::string never_closed = "\"" + std::string(5000, 'a');
  EXPECT_LT(error_from(write_file("Long.json", never_closed)).size(), 1000u);
}

// The text {} in UTF-16, which starts with FF FE or with FE FF.
TEST(JsonFile, Utf16IsStopped) {
  const std::string path = testing::TempDir() + "Utf16.json";
  const std::string message = "InputError: " + path + ": the file is UTF-16";
  const std::string low_byte_first("\xFF\xFE{\0}\0", 6);
  const std::string high_byte_first("\xFE\xFF\0{\0}", 6);
  EXPECT_TRUE(error_from(write_file("Utf16.json", low_byte_first)).starts_with(message));
  EXPECT_TRUE(error_from(write_file("Utf16.json", high_byte_first)).starts_with(message));
}

// 4 brackets open at once, with a limit of 3.
TEST(JsonFile, DeepJsonIsStopped) {
  const auto path = write_file("Deep.json", "[[[[]]]]");
  EXPECT_EQ(error_from(path, {.json_depth = 3}),
            "LimitExceeded: " + path.string() + ": too many brackets open at once");
}

// A small limit for the size only, so nothing else can stop these files.
constexpr Limits kTenBytes{.file_bytes = 10};

TEST(JsonFile, FileAtTheLimitPasses) {
  EXPECT_NO_THROW(read_json_file(write_file("AtLimit.json", "[12345678]"), kTenBytes));
}

// 11 bytes: one too many. The error still says which limit it was.
TEST(JsonFile, FileOverTheLimitIsStopped) {
  const auto path = write_file("Large.json", "[123456789]");
  try {
    read_json_file(path, kTenBytes);
    FAIL() << "nothing was thrown";
  } catch (const LimitExceeded& e) {
    EXPECT_EQ(e.limit, LimitId::FileBytes);
    EXPECT_EQ(e.what(), path.string() + ": the file is too large");
  }
}

}  // namespace
