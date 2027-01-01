#!/bin/bash
# tests/more4/run.sh [folder] : line by line, everyone's list, a series watched again (on the library's own code, taken
# from src/core/stremio.c), the next episode's source made ready (the player's own code): what they decide and how they look
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build/more4" ${1:+"$1"}
python3 - "$ROOT" <<'P'
import glob,json,os,re,sys
r=sys.argv[1]; q=lambda s: json.dumps(s,ensure_ascii=False); K=set(json.load(open(r+'/assets/i18n/it.more4.json',encoding='utf-8')))
rd=lambda f: open(r+'/src/'+f,encoding='utf-8').read()
used=set(re.findall(r'"((?:[^"\\]|\\.)*)"',rd('screens/player.c')+rd('screens/linecard.c')+rd('screens/detail.c')+rd('core/lists.h'))); assert K<=used,('words nobody says',K-used)
K|=set(re.findall(r'\bT1?\("((?:[^"\\]|\\.)*)"',rd('screens/linecard.c').replace('\\xe2\\x80\\xa6','…')))
K=sorted(K); L=['en']+sorted(os.path.basename(f)[:-len('.more4.json')] for f in glob.glob(r+'/assets/i18n/*.more4.json')); assert len(L)==7,L
o=['static const char *const KEYS[] = {'+','.join(map(q,K))+'};\nstatic const char *const LG[] = {'+','.join(map(q,L))+'};\nenum { NKEYS = %d, NLG = %d };\nstatic const char *const WORDS[][NKEYS] = {'%(len(K),len(L))]
for l in L:
    d={}
    if l!='en':
        for f in glob.glob(r+'/assets/i18n/'+l+'.json')+sorted(glob.glob(r+'/assets/i18n/'+l+'.*.json')): d.update(json.load(open(f,encoding='utf-8')))
        assert all(k in d for k in K),(l,[k for k in K if k not in d])
    o.append(' {'+','.join(q(d.get(k,k)) for k in K)+'},')
open(r+'/build/more4/words.h','w',encoding='utf-8').write('\n'.join(o)+'\n};\n')
def part(s,a,b): i=s.index(a); return s[i:s.index(b,i)]
s=rd('core/stremio.c')
open(r+'/build/more4/library.h','w',encoding='utf-8').write(part(s,'static void now_iso(','/* ---- account')+part(s,'static char progId[','/* the watched bitfield')+part(s,'static int cmp_vid(',"/* the series' episode list from the memory"))
p=rd('screens/player.c')
# leaving a film: nothing may leave player_tick before close_step while it closes (it did once: the film stayed frozen on the screen)
win='if (P.closing) { close_step(); return; }' # (the Windows port's way of saying the TV's line)
t=part(p,'void player_tick(float dt) {',win if win in p else 'close_step(); if (P.closing) return;'); t=re.sub(r'/\*.*?\*/','',t,flags=re.S); bad=[l.strip()[:160] for l in t.split('\n') if re.search(r'if \([^;{]*P\.closing[^;{]*\) return;',l)]; assert not bad,('player_tick leaves before close_step while closing',bad)
ret=[l.strip()[:160] for l in t.split('\n') if re.search(r'\breturn;',l)]; assert ret==['if (!P.open) return; video_pump(); sync_tick();'],('another way out of player_tick before close_step: does leaving a film still work?',ret)
open(r+'/build/more4/ready.h','w',encoding='utf-8').write(part(p,'static struct { char vid[SB_VID], src[SB_URL_MAX]','static void filler_say(void) {'))
P
W="-Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers -Wno-deprecated-declarations"
I=(-I"$ROOT/build/more4" -I"$ROOT/tests/svg" -I"$ROOT/tests/svg/stub" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson")
G="${SB_ASAN:+-fsanitize=address,undefined}"
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g $G -I"$ROOT/build/more4" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" -include "$ROOT/src/core/net.h" "$ROOT/tests/more4/test_logic.c" \
  "$ROOT"/src/core/{again,linestep,lists,homeslots,store}.c "$ROOT/third_party/cjson/cJSON.c" -lz -lm -lpthread -o "$ROOT/build/more4/logic" & a=$!
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g $G -I"$ROOT/build/more4" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/more4/test_ready.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/more4/ready" & b=$!
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g $G "${I[@]}" "$ROOT/tests/more4/test_cards.c" -lm -o "$ROOT/build/more4/cards" & c=$!
wait $a; wait $b; wait $c
bad=0; for t in logic ready; do "$ROOT/build/more4/$t" || bad=1; done; "$ROOT/build/more4/cards" "${1:-}" || bad=1; exit $bad
