#!/bin/bash
# Run idf.py for one chip, with that chip's own build directory and sdkconfig:
#   scripts/idf.sh esp32 build
#   scripts/idf.sh esp32s3 menuconfig
#   scripts/with-board.sh scripts/idf.sh esp32 -p /dev/cu.usbserial-410 flash
# Uses the activated ESP-IDF, or activates the one installed by EIM.
set -euo pipefail
cd "$(dirname "$0")/.."
target=${1:?usage: scripts/idf.sh <esp32|esp32s3> <idf.py arguments>}
shift
if [[ -z ${IDF_PATH:-} ]]; then
    activate=${IDF_ACTIVATE:-$HOME/.espressif/tools/activate_idf_v6.1.sh}
    [[ -f $activate ]] || { echo "ESP-IDF 6.1 not found. Activate it first." >&2; exit 1; }
    # With -e the script prints KEY=VALUE lines; sourcing it only works in an interactive shell.
    while IFS= read -r line; do
        case $line in
            PATH=*) export PATH="${line#PATH=}:$PATH" ;;
            SYSTEM_PATH=*) ;;
            *=*) export "${line?}" ;;
        esac
    done < <(sh "$activate" -e)
fi
exec python "$IDF_PATH/tools/idf.py" -B "build_$target" \
    -DSDKCONFIG="sdkconfig.$target" -DIDF_TARGET="$target" "$@"
