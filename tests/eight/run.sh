#!/bin/bash
# tests/eight/run.sh [folder] : the eight new functions, what they decide and their cards; the cards as SVG into the folder
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build/eight" ${1:+"$1"}
python3 - "$ROOT" > "$ROOT/build/eight/words.h" <<'P'
import glob,json,os,re,sys
r=sys.argv[1]; q=lambda s: json.dumps(s,ensure_ascii=False); K=set(json.load(open(r+'/assets/i18n/it.eight.json',encoding='utf-8')))
for f in ['screens/recap.c','screens/slowcard.c','screens/castrow.c','screens/epcard.c','screens/listcard.c','ui/phonetype.c','ui/osk.c']:
    K|=set(re.findall(r'\bT1?\((?:C\.stage \? )?"((?:[^"\\]|\\.)*)"',open(r+'/src/'+f,encoding='utf-8').read()))
K=sorted(K|{"Add to a list","New list","Favorites","Everyone’s list"})
L=['en']+sorted(os.path.basename(f)[:-len('.eight.json')] for f in glob.glob(r+'/assets/i18n/*.eight.json'))
print('static const char *const KEYS[] = {',','.join(map(q,K)),'};\nstatic const char *const LG[] = {',','.join(map(q,L)),'};\nenum { NKEYS = %d, NLG = %d };\nstatic const char *const WORDS[][NKEYS] = {'%(len(K),len(L)))
for l in L:
    d={}
    if l!='en':
        for f in glob.glob(r+'/assets/i18n/'+l+'.json')+sorted(glob.glob(r+'/assets/i18n/'+l+'.*.json')): d.update(json.load(open(f,encoding='utf-8')))
        assert all(k in d for k in K),(l,[k for k in K if k not in d])
    print(' {',','.join(q(d.get(k,k)) for k in K),'},')
print('};')
P
W="-Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers -Wno-deprecated-declarations"
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" -include "$ROOT/src/core/net.h" "$ROOT/tests/eight/test_logic.c" \
  "$ROOT"/src/core/{said,slowsrc,speakers,recentq,lists,homeslots,hidewatched,store}.c "$ROOT/third_party/cjson/cJSON.c" -lz -lm -lpthread -o "$ROOT/build/eight/logic" &
cc -std=gnu11 -D_GNU_SOURCE $W -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/build/eight" -I"$ROOT/tests/svg" -I"$ROOT/tests/svg/stub" -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/eight/test_cards.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/eight/cards"
wait $!
"$ROOT/build/eight/logic"; "$ROOT/build/eight/cards" "$@"
