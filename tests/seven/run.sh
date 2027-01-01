#!/bin/bash
# tests/seven/run.sh [folder] : the seven functions after those, what they decide and their cards; the cards as SVG into the folder
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build/seven" ${1:+"$1"}
python3 - "$ROOT" > "$ROOT/build/seven/words.h" <<'P'
import glob,json,os,re,sys
r=sys.argv[1]; q=lambda s: json.dumps(s,ensure_ascii=False); K=set(json.load(open(r+'/assets/i18n/it.seven.json',encoding='utf-8')))
dec=lambda s: re.sub(r'(?:\\x[0-9a-f]{2})+',lambda m: bytes.fromhex(m[0].replace('\\x','')).decode(),s)
for f in ['screens/findcard.c','screens/limitcard.c','screens/yearcard.c','ui/phonetype.c','ui/osk.c']:
    K|={dec(k) for k in re.findall(r'\bT1?\("((?:[^"\\]|\\.)*)"',open(r+'/src/'+f,encoding='utf-8').read())}
K=sorted(K|{"Drama","Comedy","Animation","Adventure"})
L=['en']+sorted(os.path.basename(f)[:-len('.seven.json')] for f in glob.glob(r+'/assets/i18n/*.seven.json'))
print('static const char *const KEYS[] = {',','.join(map(q,K)),'};\nstatic const char *const LG[] = {',','.join(map(q,L)),'};\nenum { NKEYS = %d, NLG = %d };\nstatic const char *const WORDS[][NKEYS] = {'%(len(K),len(L)))
for l in L:
    d={}
    if l!='en':
        for f in glob.glob(r+'/assets/i18n/'+l+'.json')+sorted(glob.glob(r+'/assets/i18n/'+l+'.*.json')): d.update(json.load(open(f,encoding='utf-8')))
        assert all(k in d for k in K),(l,[k for k in K if k not in d])
        assert all(set(re.findall(r'\{\w+\}',k))==set(re.findall(r'\{\w+\}',d[k])) for k in K),l
    print(' {',','.join(q(d.get(k,k)) for k in K),'},')
print('};')
P
W="-Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers -Wno-deprecated-declarations"
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" -include "$ROOT/src/core/net.h" "$ROOT/tests/seven/test_logic.c" \
  "$ROOT"/src/core/{findline,filler,watchfor,kidstime,yearlog,twoseen,backup,store}.c "$ROOT/third_party/cjson/cJSON.c" -lz -lm -lpthread -o "$ROOT/build/seven/logic" &
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/build/seven" -I"$ROOT/tests/svg" -I"$ROOT/tests/svg/stub" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/seven/test_cards.c" "$ROOT/src/core/findline.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/seven/cards"
wait $!
"$ROOT/build/seven/logic"; "$ROOT/build/seven/cards" "${1:-}"
# the list as published, when it can be had: a known series' numbers
if curl -fsSL -m 20 -o "$ROOT/build/seven/v1.json" https://raw.githubusercontent.com/TeoVecioITA/tizen/filler/v1.json; then "$ROOT/build/seven/logic" "$ROOT/build/seven/v1.json"; fi
