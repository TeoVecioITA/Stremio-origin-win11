#!/bin/bash
# each branch of the list compiled, one after the other in the same folder: only what differs is compiled again
mkdir -p res; W=$PWD; cd src
for b in $1; do n=${b#pr/}; git fetch -q --depth 1 origin "$b" || { echo "$n win NOFETCH" > "$W/res/$n.win"; continue; }; git checkout -qf FETCH_HEAD; git clean -qfd -e build
  rm -f build/win/stremioorigin.exe; [ -f build/win/libwinux.dll ] || python "$W/ci/ci/release-dlls.py" release/installer.exe build/win > /dev/null
  python win32/build.py > "$W/res/$n.winlog" 2>&1; r=$?; tail -60 "$W/res/$n.winlog" | cut -c1-600
  if [ $r = 0 ] && [ -f build/win/stremioorigin.exe ]; then echo "$n win ok $(git rev-parse --short HEAD) $(stat -c %s build/win/stremioorigin.exe)" > "$W/res/$n.win"; rm "$W/res/$n.winlog"
    gcc -std=gnu11 -Wall -Wextra -DSB_FORMAT_HUD_TEST_ONLY -Isrc -Ithird_party/cjson tests/test_format_hud.c src/ui/format_hud.c -lm -o build/hud.exe > "$W/res/$n.hud.log" 2>&1 && build/hud.exe >> "$W/res/$n.hud.log" 2>&1 && sed -i "s/$/ hud ok/" "$W/res/$n.win" || sed -i "s/$/ hud FAIL/" "$W/res/$n.win"
  else echo "$n win FAIL $(git rev-parse --short HEAD)" > "$W/res/$n.win"; fi
done
