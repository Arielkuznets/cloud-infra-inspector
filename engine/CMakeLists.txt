# Build description of the cii engine: the cii program and its tests.
cmake_minimum_required(VERSION 3.25...4.2)
project(cii VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)             # the code is C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # stop if the compiler cannot do C++20
set(CMAKE_CXX_EXTENSIONS OFF)          # standard C++ only, no compiler extensions
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)    # no C++20 modules here; the scan breaks on some paths
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # compile_commands.json, read by clang-tidy and the editor

# Switches, set on the command line, such as: cmake -DCII_WERROR=ON
option(CII_WERROR "Treat warnings as errors (CI)" OFF)
option(CII_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

# ASan stops the program on a memory error, UBSan on undefined behavior.
# Set before any target, so every target is built with them.
if(CII_SANITIZE)
  set(CII_SANITIZE_FLAGS
    -fsanitize=address,undefined
    -fno-sanitize-recover=all  # stop at the first report instead of going on
    -fno-omit-frame-pointer)   # readable call stacks in the reports
  add_compile_options(${CII_SANITIZE_FLAGS})
  add_link_options(${CII_SANITIZE_FLAGS})
endif()

# Warnings for our own code.
set(CII_WARNINGS
  -Wall -Wextra -Wpedantic        # the basic sets, and code that is not standard C++
  -Wshadow                        # a name that hides another name
  -Wconversion -Wsign-conversion  # conversions that can lose data or flip the sign
  -Wold-style-cast)               # C-style casts such as (int)x
if(CII_WERROR)
  list(APPEND CII_WARNINGS -Werror)  # CI: any warning fails the build
endif()

# The two external libraries. CMake downloads them into the build
# folder and checks their SHA-256: a changed file stops the build.
# SYSTEM: not our code, so no warnings from their headers.
include(FetchContent)
FetchContent_Declare(nlohmann_json  # parses the JSON files
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  SYSTEM)
FetchContent_Declare(googletest  # the unit tests are written with it
  URL https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
  SYSTEM)
FetchContent_MakeAvailable(nlohmann_json googletest)

# The core library. It links no external library.
add_library(cii_core STATIC
  src/cii/model/range.cpp
  src/cii/packet/packet_set.cpp)
target_include_directories(cii_core PUBLIC src)
target_compile_options(cii_core PRIVATE ${CII_WARNINGS})

# The code that reads the input files. A library of its own, so that the core
# stays without external libraries.
add_library(cii_io STATIC
  src/cii/io/build_network.cpp
  src/cii/io/json_file.cpp
  src/cii/io/json_limits.cpp
  src/cii/io/network_json.cpp
  src/cii/io/snapshot.cpp)
target_link_libraries(cii_io PUBLIC cii_core nlohmann_json::nlohmann_json)
target_compile_options(cii_io PRIVATE ${CII_WARNINGS})

# The program the user runs.
add_executable(cii cli/main.cpp)
target_link_libraries(cii PRIVATE cii_io)
target_compile_definitions(cii PRIVATE CII_VERSION="${PROJECT_VERSION}")
target_compile_options(cii PRIVATE ${CII_WARNINGS})

# Tests: unit tests of our code, and runs of the cii program itself.
enable_testing()

# The unit tests are a second program. gtest_main gives it a ready main().
add_executable(cii_unit_tests
  tests/test_build_network.cpp
  tests/test_error.cpp
  tests/test_json_file.cpp
  tests/test_json_limits.cpp
  tests/test_network_json.cpp
  tests/test_packet_set.cpp
  tests/test_range.cpp
  tests/test_snapshot.cpp)
target_link_libraries(cii_unit_tests PRIVATE cii_core cii_io GTest::gtest_main)
target_compile_options(cii_unit_tests PRIVATE ${CII_WARNINGS})

# Finds every TEST in that program, so ctest runs and reports each one by name.
# TEST_TMPDIR: files that a test writes go to the build folder.
include(GoogleTest)
gtest_discover_tests(cii_unit_tests
  PROPERTIES ENVIRONMENT "TEST_TMPDIR=${CMAKE_CURRENT_BINARY_DIR}")

# cii --version prints the version.
add_test(NAME cli_version COMMAND cii --version)
set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "^cii ${PROJECT_VERSION}")

# cii with an unknown argument must fail (exit code 64).
add_test(NAME cli_usage COMMAND cii --no-such-option)
set_tests_properties(cli_usage PROPERTIES WILL_FAIL TRUE)

# A folder that does not exist is bad input: exit code 2.
add_test(NAME cli_bad_input COMMAND sh -c "$<TARGET_FILE:cii> inspect no-such-folder; test $? -eq 2")

# The two example networks can be read. One of the servers of Batfish has a known address.
set(CII_NETWORKS ${PROJECT_SOURCE_DIR}/../scenarios/external)
add_test(NAME cli_batfish COMMAND cii inspect ${CII_NETWORKS}/batfish/aws_configs)
set_tests_properties(cli_batfish PROPERTIES PASS_REGULAR_EXPRESSION "13[.]59[.]144[.]125")
add_test(NAME cli_terragoat COMMAND cii inspect ${CII_NETWORKS}/terragoat/aws_configs)
