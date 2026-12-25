// The engine's limits on its input: the only place where the values are
// written.
#pragma once

#include <cstdint>

namespace cii::util {

// The name of each limit. An error uses it to say which limit was exceeded.
enum class LimitId : std::uint8_t {
  JsonDepth,
  SnapshotFiles,
  FileBytes,
  SnapshotBytes,
  StringBytes,
};

// The largest value each limit allows, unless the caller asks for less. A
// snapshot is the whole input folder.
struct Limits {
  std::uint32_t json_depth = 32;               // brackets open at once
  std::uint32_t snapshot_files = 1024;         // files in the folder
  std::uint64_t file_bytes = 16ull << 20;      // one file: 16 MiB
  std::uint64_t snapshot_bytes = 64ull << 20;  // all the files: 64 MiB
  std::uint32_t string_bytes = 64u << 10;      // one JSON string: 64 KiB
};

}  // namespace cii::util
