#!/bin/bash
# Convenience script for running linting tools

# Run clang-format check
echo "=== Running clang-format check ==="
clang-format --dry-run --Werror src/**/*.cpp src/**/*.h include/**/*.h

# Run clang-tidy
echo -e "\n=== Running clang-tidy ==="
./scripts/run-clang-tidy.sh "$@"