#!/usr/bin/env bash
# setup-wsl.sh: one-time C++ toolchain setup for Ubuntu 26.04 on WSL2.
# Run it yourself inside Ubuntu; it asks for your sudo password.
set -euo pipefail

sudo apt-get update
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
  build-essential cmake ninja-build gdb pkg-config \
  clang clang-tidy clang-format lld llvm libclang-rt-dev \
  python3-dev python3-venv git curl ca-certificates zip unzip tar
# Deliberately NOT installed: nlohmann-json3-dev, libgtest-dev, libgmock-dev.
# Their headers land in /usr/include, where the core could include them and build without any link.

echo "== versions"
g++-15 --version | head -1
clang++-21 --version | head -1
cmake --version | head -1
echo "ninja $(ninja --version)"

echo "== ASLR bits (ThreadSanitizer is sensitive to this value)"
sudo sysctl -n vm.mmap_rnd_bits

git config --global core.autocrlf input
echo "== done"
