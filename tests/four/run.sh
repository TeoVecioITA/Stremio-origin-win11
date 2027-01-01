#!/bin/bash
# tests/four/run.sh [folder] : the four functions after the seven (the sources' filters, a night in a row, the scene after
# the credits; typing from the phone is in tests/seven and tests/eight), what they decide and how they look
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build/four" ${1:+"$1"}
python3 - "$ROOT" <<'P'
import glob,json,os,re,sys
r=sys.argv[1]; q=lambda s: json.dumps(s,ensure_ascii=False); K=set(json.load(open(r+'/assets/i18n/it.four.json',encoding='utf-8')))
for f in ['screens/nightcard.c','core/stinger.c']: K|=set(re.findall(r'\bT1?\("((?:[^"\\]|\\.)*)"',open(r+'/src/'+f,encoding='utf-8').read()))
K=sorted(K); L=['en']+sorted(os.path.basename(f)[:-len('.four.json')] for f in glob.glob(r+'/assets/i18n/*.four.json')); assert len(L)==7,L
o=['static const char *const KEYS[] = {'+','.join(map(q,K))+'};\nstatic const char *const LG[] = {'+','.join(map(q,L))+'};\nenum { NKEYS = %d, NLG = %d };\nstatic const char *const WORDS[][NKEYS] = {'%(len(K),len(L))]
for l in L:
    d={}
    if l!='en':
        for f in glob.glob(r+'/assets/i18n/'+l+'.json')+sorted(glob.glob(r+'/assets/i18n/'+l+'.*.json')): d.update(json.load(open(f,encoding='utf-8')))
        assert all(k in d for k in K),(l,[k for k in K if k not in d])
        assert all(set(re.findall(r'\{\w+\}',k))==set(re.findall(r'\{\w+\}',d[k])) for k in K),l
    o.append(' {'+','.join(q(d.get(k,k)) for k in K)+'},')
open(r+'/build/four/words.h','w',encoding='utf-8').write('\n'.join(o)+'\n};\n')
# the filters' row, as src/screens/streams.c has it
s=open(r+'/src/screens/streams.c',encoding='utf-8').read(); a=s.index("/* the filters' row:"); b=s.index('static void filt_turn('); c=s.index('static void draw_filters('); d=s.index('\n  gfx_clip_pop(); }\n',c)+len('\n  gfx_clip_pop(); }\n')
open(r+'/build/four/filters.h','w',encoding='utf-8').write(s[a:b]+s[c:d])
P
W="-Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers -Wno-deprecated-declarations"
cc -std=gnu11 -D_GNU_SOURCE -DSB_BEST_PURE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" -include "$ROOT/src/core/net.h" "$ROOT/tests/four/test_logic.c" \
  "$ROOT"/src/core/{srcfilter,srcsift,best,tonight,stinger,store}.c "$ROOT/third_party/cjson/cJSON.c" -lz -lm -lpthread -o "$ROOT/build/four/logic" &
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/build/four" -I"$ROOT/tests/svg" -I"$ROOT/tests/svg/stub" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/four/test_cards.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/four/cards"
wait $!
bad=0; "$ROOT/build/four/logic" || bad=1; "$ROOT/build/four/cards" "${1:-}" || bad=1; exit $bad
