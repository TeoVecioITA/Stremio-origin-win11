#!/bin/bash
# each branch's tests: all there are, its own and the original's
mkdir -p res; W=$PWD; cd src; mkdir -p build/cl && ln -sf "$(command -v clang)" build/cl/cc
for b in $1; do n=${b#pr/}; git fetch -q --depth 1 origin "$b" || continue; git checkout -qf FETCH_HEAD; git clean -qfd -e build; ok=; bad=
  for d in tests/*/; do t=$(basename "$d"); [ -f "$d/run.sh" ] || continue; r=0
    case $t in best|dts|picsubs|reports) continue ;;
      homeslots|profiles|resample|forced|metarescue|proftrakt|sbx|taste|traktrows|traktwatch) timeout 600 env PATH="$PWD/build/cl:$PATH" CC=clang bash "$d/run.sh" > "$W/res/$n.$t.log" 2>&1 || r=$? ;;
      face) timeout 600 env PATH="$PWD/build/cl:$PATH" SB_ASAN=1 bash "$d/run.sh" > "$W/res/$n.$t.log" 2>&1 || r=$? ;;
      *) timeout 600 env SB_ASAN=1 bash "$d/run.sh" > "$W/res/$n.$t.log" 2>&1 || r=$? ;; esac
    if [ $r = 0 ]; then ok="$ok $t"; rm "$W/res/$n.$t.log"; else bad="$bad $t"; fi; done
  [ -f tests/kids/exit.sh ] && { SB_ASAN=1 bash tests/kids/exit.sh > "$W/res/$n.kids-exit.log" 2>&1 && { ok="$ok kids-exit"; rm "$W/res/$n.kids-exit.log"; } || bad="$bad kids-exit"; }
  [ -f tests/mkvseek/run.py ] && { CFLAGS="-O1 -g -fsanitize=address,undefined" timeout 900 python3 -B tests/mkvseek/run.py > "$W/res/$n.mkvseek.log" 2>&1 && { ok="$ok mkvseek"; rm "$W/res/$n.mkvseek.log"; } || bad="$bad mkvseek"; }
  echo "$n test $(git rev-parse --short HEAD) BAD:[${bad# }] ok:$ok" > "$W/res/$n.test"; cat "$W/res/$n.test"; done
