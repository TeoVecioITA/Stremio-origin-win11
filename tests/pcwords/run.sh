#!/bin/bash
# tests/pcwords/run.sh : on Windows the words speak of a keyboard, a mouse and a PC: none of the app's own still says OK, the remote or the TV, and
# the app's own loader puts them over the others, in English too
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; B="$ROOT/build/pcwords"; mkdir -p "$B/store"
python3 - "$ROOT" <<'P'
import glob,json,re,sys
R=sys.argv[1]; L=lambda f: json.load(open(R+'/assets/i18n/'+f,encoding='utf-8')); en,it=L('en.win.json'),L('it.win.json')
dec=lambda s: re.sub(r'\\u([0-9a-f]{4})',lambda m: chr(int(m[1],16)),re.sub(r'(?:\\x[0-9a-f]{2})+',lambda m: bytes.fromhex(m[0].replace('\\x','')).decode(),s.replace('" "',''))).replace('\\"','"').replace('\\n','\n')
ph=lambda s: sorted(re.findall(r'\{\w+\}',s)); tv=re.compile(r'\b(OK|remote|TV|TVs|telecomando)\b'); bad=[]
for k,v in en.items():
    if k not in it: bad.append(('only in English',k))
    for w in (v,it.get(k,v)):
        if ph(w)!=ph(k): bad.append(('placeholders',k))
        if tv.search(w): bad.append(('still the remote or the TV',w))
# what the sources say: each of these has its PC words, but for the TV's own matters (a kind of programme, an addon's name, what Windows has not)
OK=re.compile(r'Live TV|Reality|rooted TV|Fire TV|Android TV|Apple TV|TV-style|USB|Google TV|TV Time|TV shows?\b|TV series')
says=set()
for f in glob.glob(R+'/src/**/*.c',recursive=True):
    if '/tizen/' in f or '/webos/' in f: continue
    for m in re.finditer(r'\bT[12]?\("((?:[^"\\]|\\.)*(?:"\s*"(?:[^"\\]|\\.)*)*)"',open(f,encoding='utf-8').read()): says.add(dec(re.sub(r'"\s*"','',m[1])))
t=open(R+'/src/screens/welcome.c',encoding='utf-8').read(); a=t.index('} TOUR[]'); says|={dec(s) for s in re.findall(r'"((?:[^"\\]|\\.)*)"',t[a:t.index('#define NTOUR')])}
says|={i[x] for i in json.load(open(R+'/assets/whatsnew.json',encoding='utf-8'))['items'] if isinstance(i,dict) for x in ('title','text')}
bad+=[('no PC words',s) for s in sorted(says) if tv.search(s) and not OK.search(s) and s not in en]
for b in bad: print('FAIL',*b)
print(len(en),'PC words,',len(says),'phrases looked at,',len(bad),'wrong'); sys.exit(1 if bad else 0)
P
cat > "$B/test.c" <<'C'
#include "core/i18n.h"
#include <stdio.h>
#include <string.h>
const char *store_get(const char *k, const char *d) { (void)k; return d; } void store_set(const char *k, const char *v) { (void)k; (void)v; } const char *plat_ui_locale(void) { return "en"; }
static int f, n; static void is(const char *k, const char *w) { n++; if (strcmp(T(k), w)) { f++; printf("FAIL %s: %s, not %s\n", k, T(k), w); } }
int main(int c, char **v) { (void)c; i18n_init(v[1], "en");
#ifdef SB_WIN
  is("OK", "Enter"); is("Red opens Settings", "F1 opens Settings"); is("Settings", "Settings"); i18n_init(v[1], "it"); is("OK", "Invio"); is("Settings", "Impostazioni"); is("Your remote", "Tastiera e mouse"); i18n_init(v[1], "fr"); n++; if (!strcmp(T("Settings"), "Settings")) { f++; puts("FAIL French"); }
#else
  is("OK", "OK"); is("Red opens Settings", "Red opens Settings"); i18n_init(v[1], "it"); is("Settings", "Impostazioni");
#endif
  printf("%d checks, %d failed\n", n, f); return f != 0; }
C
for w in "" -DSB_WIN; do cc -std=gnu11 -D_GNU_SOURCE $w -Wall -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/tests/profiles/stub" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$B/test.c" "$ROOT/src/core/i18n.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$B/test"; "$B/test" "$ROOT/assets"; done
