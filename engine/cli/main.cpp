// Entry point of the cii program: runs one command, and turns every error into a
// message and an exit code.
#include <exception>    // std::exception, the base of all the errors
#include <filesystem>   // the errors of the file system
#include <iostream>     // io streams for input and output
#include <string>       // string
#include <string_view>  //string view

#include "cii/io/snapshot.hpp"
#include "cii/util/error.hpp"
#include "cii/util/limits.hpp"

namespace {

// The exit codes of the program.
constexpr int kExitOk = 0;
constexpr int kExitInput = 2;     // something in the input is wrong
constexpr int kExitLimit = 3;     // the input is over one of the limits
constexpr int kExitInternal = 4;  // a bug in the engine
constexpr int kExitUsage = 64;    // EX_USAGE: the command line itself is wrong

// Reads the input folder, and prints how many records there are in each file.
void inspect(const std::string& folder) {
  const cii::io::Snapshot snapshot = cii::io::read_snapshot(folder, cii::util::Limits{});
  for (const auto& [region, files] : snapshot.regions) {
    std::cout << region << '\n';
    for (const auto& [name, list] : files) {
      std::cout << "  " << name << ": " << list.size() << '\n';
    }
  }
  for (const std::string& warning : snapshot.warnings) {
    std::cerr << "warning: " << warning << '\n';
  }
}

// Runs the command that is written on the command line.
int run(int argc, char* argv[]) {
  const std::string_view command = argc > 1 ? argv[1] : "";
  if (argc == 2 && command == "--version") {
    std::cout << "cii " << CII_VERSION << '\n';  // prints version of cii
    return kExitOk;
  }
  if (argc == 3 && command == "inspect") {
    inspect(argv[2]);
    return kExitOk;
  }
  std::cerr << "usage: cii --version\n       cii inspect <folder>\n";
  return kExitUsage;
}

// Prints the error, and returns the exit code that main ends with.
int fail(const std::exception& error, int exit_code) {
  std::cerr << "error: " << error.what() << '\n';
  return exit_code;
}

}  // namespace

// The last catch is the most general one: it gets every error that the others
// did not, so it has to come last.
int main(int argc, char* argv[]) {
  try {
    return run(argc, argv);
  } catch (const cii::util::InputError& e) {
    return fail(e, kExitInput);
  } catch (const std::filesystem::filesystem_error& e) {
    return fail(e, kExitInput);
  } catch (const cii::util::LimitExceeded& e) {
    return fail(e, kExitLimit);
  } catch (const std::exception& e) {
    return fail(e, kExitInternal);
  }
}
