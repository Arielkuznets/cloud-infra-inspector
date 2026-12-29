# Cloud Infrastructure Inspector

Static analysis of cloud network configuration (AWS). The system reads exported
configuration files, finds sensitive servers that are reachable from the internet
and through which path, explains which existing rules create each exposure, and
recommends the cheapest set of rule changes that closes every exposure without
blocking legitimate traffic.

It never scans or touches a real network: the input is configuration files only.

**Status:** in development. Final project in software engineering.

## Build and run
On Linux, with CMake, Ninja and a C++20 compiler:

```
cmake -S engine -B engine/build -G Ninja
cmake --build engine/build
./engine/build/cii inspect scenarios/external/batfish/aws_configs
```

## Repository layout
- `engine/` – the analysis engine in C++, its command line program and its tests.
- `scenarios/external/` – two example networks, with their sources and license.
- `scripts/` – developer scripts: environment setup and the pre-commit privacy check.
