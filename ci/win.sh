#!/bin/bash
# each branch of the list compiled, one after the other in the same folder: only what differs is compiled again
mkdir -p res; W=$PWD; cd src
for b in $1; do n=${b#pr/}; git fetch -q --depth 1 origin "$b" || { echo "$n win NOFETCH" > "$W/res/$n.win"; continue; }; git checkout -qf FETCH_HEAD; git clean -qfd -e build
  rm -f build/win/stremioorigin.exe; [ -f build/win/libwinux.dll ] || python "$W/ci/ci/release-dlls.py" release/installer.exe build/win > /dev/null
  # a made-up key and a made-up application, so that what needs them is built too
  SBX_G1=$(printf "0123456789abcdef%.0s" 1 2 3 4) DISCORD_APP_ID=100000000000000000 python win32/build.py > "$W/res/$n.winlog" 2>&1; r=$?; tail -60 "$W/res/$n.winlog" | cut -c1-600
  if [ $r = 0 ] && [ -f build/win/stremioorigin.exe ]; then echo "$n win ok $(git rev-parse --short HEAD) $(stat -c %s build/win/stremioorigin.exe)" > "$W/res/$n.win"; grep -iE 'warning' "$W/res/$n.winlog" | sort -u | head -40 > "$W/res/$n.warnings"; rm "$W/res/$n.winlog"
    gcc -std=gnu11 -Wall -Wextra -DSB_FORMAT_HUD_TEST_ONLY -Isrc -Ithird_party/cjson tests/test_format_hud.c src/ui/format_hud.c -lm -o build/hud.exe > "$W/res/$n.hud.log" 2>&1 && build/hud.exe >> "$W/res/$n.hud.log" 2>&1 && sed -i "s/$/ hud ok/" "$W/res/$n.win" || sed -i "s/$/ hud FAIL/" "$W/res/$n.win"
    # it starts: Home with nobody signed in, its page drawn to a picture
    D="$W/data-$n"; mkdir -p "$D/StremioOrigin" "$W/res/start"; echo '{"guideSeen":"1","guideVer":"1.2","whatsNewSeen":"1.2.0","cleanSuperSeen":"1","supCloses":"9","supNext":"9999","supDue":"0","supStarts":"1","uiLang":"en"}' > "$D/StremioOrigin/state.json"; P="$(cygpath -m "$W")/res/start/$n.png"
    (cd build/win && LOCALAPPDATA="$(cygpath -w "$D")" SB_SKIP_LOGIN=1 SB_LANG=en SB_WINDOW=1280x720 SB_SHOTS="500:$P" ./stremioorigin.exe > /dev/null 2> "$W/res/$n.start.log") & 
    for t in $(seq 60); do sleep 1; [ -s "$W/res/start/$n.png" ] && break; done; sleep 1
    if [ -s "$W/res/start/$n.png" ] && tasklist //FI "IMAGENAME eq stremioorigin.exe" | grep -q stremioorigin; then sed -i "s/$/ starts/" "$W/res/$n.win"; rm -f "$W/res/$n.start.log"; else sed -i "s/$/ DOES NOT START/" "$W/res/$n.win"; fi
    taskkill //F //IM stremioorigin.exe > /dev/null 2>&1; sleep 1
    tr -d "\r" < "$W/ci/ci/keep.txt" | grep -qx "$b" && { mkdir -p "$W/apps/$n"; cp -r build/win/. "$W/apps/$n/"; find "$W/apps/$n" -name '*.o' -delete; }
  else echo "$n win FAIL $(git rev-parse --short HEAD)" > "$W/res/$n.win"; fi
done
exit 0
