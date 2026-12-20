// Entry point of the cii program: reads the command line and returns an exit
// code.
#include <iostream>     // io streams for input and output
#include <string_view>  //string view

namespace {

// The exit codes of the program.
constexpr int kExitOk = 0;
constexpr int kExitUsage = 64;  // EX_USAGE: the command line itself is wrong

}  // namespace

int main(int argc, char* argv[]) {
  if (argc == 2 && std::string_view(argv[1]) == "--version") {
    std::cout << "cii " << CII_VERSION << '\n';  // prints version of cii
    return kExitOk;
  }
  std::cerr << "usage: cii --version\n";
  return kExitUsage;
}
