#!/usr/bin/env python3
"""
Wrapper for clang-tidy to work with ESP32/PlatformIO projects.
Filters out xtensa-specific compiler flags that clang doesn't understand.
"""

import json
import sys
import subprocess
import os
import tempfile
import shutil

def filter_command(command):
    """Remove xtensa-specific flags that clang doesn't understand."""
    # Flags to remove
    remove_flags = [
        '-mlongcalls',
        '-fno-tree-switch-conversion',
        '-fstrict-volatile-bitfields',
        '-freorder-blocks',
        '-mfix-esp32-psram-cache-issue',
        '-mfix-esp32-psram-cache-strategy=memw',
    ]
    
    # Split command into parts
    parts = command.split()
    
    # Filter out problematic flags
    filtered_parts = []
    skip_next = False
    
    for part in parts:
        if skip_next:
            skip_next = False
            continue
            
        if any(part.startswith(flag) for flag in remove_flags):
            continue
            
        # Handle flags with separate arguments
        if part in ['-mfix-esp32-psram-cache-strategy']:
            skip_next = True
            continue
            
        filtered_parts.append(part)
    
    # Replace xtensa compiler with clang
    if 'xtensa-esp32-elf-g++' in filtered_parts[0]:
        filtered_parts[0] = 'clang++'
    elif 'xtensa-esp32-elf-gcc' in filtered_parts[0]:
        filtered_parts[0] = 'clang'
    
    return ' '.join(filtered_parts)

def main():
    # Read compile_commands.json
    compile_db_path = 'compile_commands.json'
    if not os.path.exists(compile_db_path):
        print("Error: compile_commands.json not found. Run 'pio run --target compiledb' first.")
        sys.exit(1)
    
    with open(compile_db_path, 'r') as f:
        compile_db = json.load(f)
    
    # Filter commands
    for entry in compile_db:
        entry['command'] = filter_command(entry['command'])
    
    # Write filtered compile_commands.json to temp directory
    with tempfile.TemporaryDirectory() as tmpdir:
        filtered_db_path = os.path.join(tmpdir, 'compile_commands.json')
        with open(filtered_db_path, 'w') as f:
            json.dump(compile_db, f, indent=2)
        
        # Run clang-tidy with filtered database
        clang_tidy_cmd = ['/opt/homebrew/opt/llvm/bin/clang-tidy', '-p', tmpdir] + sys.argv[1:]
        result = subprocess.run(clang_tidy_cmd)
        sys.exit(result.returncode)

if __name__ == '__main__':
    main()