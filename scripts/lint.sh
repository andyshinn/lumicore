#!/bin/bash
# Check formatting. For static analysis use: scripts/idf.sh esp32 clang-check
set -euo pipefail
cd "$(dirname "$0")/.."
git ls-files '*.cpp' '*.hpp' | xargs clang-format --dry-run --Werror
