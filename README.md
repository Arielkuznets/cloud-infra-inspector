# Cloud Infrastructure Inspector

Static analysis of cloud network configuration (AWS). The system reads exported
configuration files, finds sensitive servers that are reachable from the internet
and through which path, explains which existing rules create each exposure, and
recommends the cheapest set of rule changes that closes every exposure without
blocking legitimate traffic.

It never scans or touches a real network: the input is configuration files only.

**Status:** in development. Final project in software engineering.

## Repository layout
- `scripts/` – developer scripts: environment setup and the pre-commit privacy check.
