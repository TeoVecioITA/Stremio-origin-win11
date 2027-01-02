#!/bin/bash
# tests/presence/run.sh : what Discord is told of what plays (src/core/presence.c): the activity, its limits and its times, what is never said,
# the talk over a pipe made of memory; then the words in the six languages and the application id the build takes
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-misleading-indentation -Wno-format-truncation -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/presence/test_presence.c" "$ROOT/src/core/presence.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/presence_test"
"$ROOT/build/presence_test"
python3 -B "$ROOT/tests/presence/words.py" "$ROOT"
