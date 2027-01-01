#!/bin/bash
# tests/picpage/run.sh : the phone's page for a profile's picture (src/core/httpd.c), asked for over the network as a phone does
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/picpage/test_picpage.c" "$ROOT/src/core/httpd.c" "$ROOT/src/core/profpics.c" "$ROOT/third_party/cjson/cJSON.c" -lpthread -lm -o "$ROOT/build/picpage_test"
SB_PHONE_TOKEN=0123456789abcdef "$ROOT/build/picpage_test" "$ROOT/build/picpage.html" "$ROOT/build/backuppage.html"
