#!/bin/bash
# Check the HTTP API of a running device. Restores its state afterwards:
#   scripts/api-check.sh lumicore.local
set -uo pipefail
base=http://${1:?usage: scripts/api-check.sh <host>}/api/v1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
failed=0

# check <status> <jq filter that must be true> <curl arguments>
check() {
    local want=$1 filter=$2 got
    shift 2
    : >"$tmp/body"
    : >"$tmp/headers"
    got=$(curl -s -m 15 -o "$tmp/body" -D "$tmp/headers" -w '%{http_code}' "$@")
    if [[ $got == "$want" ]] && grep -qi '^access-control-allow-origin: \*' "$tmp/headers" &&
        { [[ $filter == - ]] || jq -e "$filter" "$tmp/body" >/dev/null 2>&1; }; then
        printf 'ok    %s %.70s\n' "$want" "${*: -1}"
    else
        printf 'FAIL  want %s (%s), got %s: %.200s\n' "$want" "$filter" "$got" "$*"
        head -c 300 "$tmp/body"
        echo
        failed=1
    fi
}
patch() {
    check "$1" "$2" -X PATCH -H 'Content-Type: application/json' "$base/state" --data-binary "$3"
}
error() { echo ".error.code == \"$1\" and .error.key == ${2:-null}"; }

original=$(curl -sf -m 15 "$base/state") || { echo "no answer from $base" >&2; exit 1; }

check 200 '.version and .chip.cores == 2 and .heap.free > 0 and .network and .light' "$base/info"
check 200 '.device_name and .hostname and .pixel_type and .color_order and has("data_pin") and has("clock_pin") and .led_count > 0' "$base/config"
check 200 'has("on") and has("brightness") and has("target_fps")' "$base/state"

patch 200 '. == {on: false, brightness: 10, target_fps: 30}' '{"on":false,"brightness":10,"target_fps":30}'
patch 200 '. == {on: false, brightness: 20, target_fps: 30}' '{"brightness":20}'
patch 200 '.brightness == 20' '{}'
patch 400 "$(error out_of_range '"brightness"')" '{"on":true,"brightness":256}'
patch 400 "$(error out_of_range '"target_fps"')" '{"target_fps":0}'
patch 400 "$(error invalid_type '"on"')" '{"on":1}'
patch 400 "$(error invalid_type '"brightness"')" '{"brightness":"10"}'
patch 400 "$(error unknown_key '"bri"')" '{"brightness":99,"bri":1}'
patch 400 "$(error unknown_key '""')" '{"":1}'
patch 400 "$(error unknown_key '"a\u0000b"')" '{"a\u0000b":1}'
patch 400 "$(error unknown_key '"a\u0001b"')" '{"a\u0001b":1}'
patch 400 "$(error invalid_type)" '[]'
patch 400 "$(error invalid_json)" '{"on":'
patch 400 "$(error invalid_json)" '{"on":true} extra'
patch 400 "$(error empty_body)" ''
patch 413 "$(error body_too_large)" "$(printf '%1025s' '')"
check 411 "$(error length_required)" -X PATCH -H 'Transfer-Encoding: chunked' -d '{"on":true}' "$base/state"
check 408 "$(error timeout)" -X PATCH -H 'Content-Length: 50' -d '{"on":' "$base/state"
check 413 "$(error body_too_large)" -X PATCH -H 'Content-Length: 4294967308' -d '{"on":true} ' "$base/state"
check 200 '. == {on: false, brightness: 20, target_fps: 30}' "$base/state"
# A body that never finishes must not hold the server (the response comes first).
check 200 .version -X GET -H 'Content-Length: 50' -d x "$base/info"
check 404 "$(error not_found)" -H 'Content-Length: 50' -d x "$base/nope"

check 404 "$(error not_found)" "$base/nope"
check 405 "$(error method_not_allowed)" -X DELETE "$base/state"
check 405 "$(error method_not_allowed)" -X PATCH -d '{}' "$base/config"
check 400 "$(error bad_request)" -X BOGUS "$base/state"
check 414 "$(error uri_too_long)" "$base/$(printf '%0900d' 0)"
check 431 "$(error headers_too_large)" -H "X-Long: $(printf '%02000d' 0)" "$base/state"
check 200 - -X OPTIONS -H 'Origin: http://example.com' -H 'Access-Control-Request-Method: PATCH' "$base/state"
grep -qi '^access-control-allow-methods:.*PATCH' "$tmp/headers" || { echo "FAIL  preflight"; failed=1; }

patch 200 ". == $original" "$original"
exit $failed
