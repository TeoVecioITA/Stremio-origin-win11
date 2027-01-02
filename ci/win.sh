#!/bin/bash
# each branch of the list compiled, one after the other in the same folder: only what differs is compiled again
mkdir -p res; W=$PWD; cd src
for b in $1; do n=${b#pr/}; git fetch -q --depth 1 origin "$b" || { echo "$n win NOFETCH" > "$W/res/$n.win"; continue; }; git checkout -qf FETCH_HEAD; git clean -qfd -e build
  rm -f build/win/stremioorigin.exe; [ -f build/win/libwinux.dll ] || python "$W/ci/ci/release-dlls.py" release/installer.exe build/win > /dev/null
  python win32/build.py > "$W/res/$n.winlog" 2>&1; r=$?; tail -60 "$W/res/$n.winlog" | cut -c1-600
  if [ $r = 0 ] && [ -f build/win/stremioorigin.exe ]; then echo "$n win ok $(git rev-parse --short HEAD) $(stat -c %s build/win/stremioorigin.exe)" > "$W/res/$n.win"; rm "$W/res/$n.winlog"; else echo "$n win FAIL $(git rev-parse --short HEAD)" > "$W/res/$n.win"; fi
done
