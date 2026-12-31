#!/bin/bash
# tests/picframe/run.sh [folder [picture]] : a profile's picture moved in its circle, by the remote's keys; the page as SVG into the folder
# (the page's file whole, what this part of it never calls left out at link time)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build" ${1:+"$1"}
cc -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -O1 -g -no-pie ${SB_ASAN:+-fsanitize=address,undefined} -Wl,--unresolved-symbols=ignore-all \
  -I"$ROOT/tests/svg" -I"$ROOT/tests/svg/stub" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/picframe/test_picframe.c" "$ROOT/src/core/profpics.c" "$ROOT/third_party/cjson/cJSON.c" -lpthread -lm -o "$ROOT/build/picframe_test"
"$ROOT/build/picframe_test" "$@"
