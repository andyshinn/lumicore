#!/bin/bash
# Wrapper script for clang-tidy with PlatformIO

# Generate fresh compile database
echo "Generating compile database..."
pio run --target compiledb

# Run clang-tidy on all source files using the wrapper
echo "Running clang-tidy..."
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
find src include -name "*.cpp" -o -name "*.h" | xargs "$SCRIPT_DIR/clang-tidy-wrapper.py" "$@"