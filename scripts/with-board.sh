#!/bin/bash
# Run a command while holding the one test board, so parallel jobs do not share its port:
#   scripts/with-board.sh scripts/idf.sh esp32 -p /dev/cu.usbserial-410 flash
# Waits up to 15 minutes. A lock whose owner has exited is taken over.
set -euo pipefail
lock=/tmp/lumicore-board.lock
for _ in $(seq 450); do
    if mkdir "$lock" 2>/dev/null; then
        echo $$ >"$lock/pid"
        trap 'rm -rf "$lock"' EXIT
        "$@"
        exit
    fi
    owner=$(cat "$lock/pid" 2>/dev/null || true)
    if [[ -n $owner ]] && ! kill -0 "$owner" 2>/dev/null; then
        rm -rf "$lock"
        continue
    fi
    sleep 2
done
echo "board still in use by pid $(cat "$lock/pid" 2>/dev/null)" >&2
exit 1
