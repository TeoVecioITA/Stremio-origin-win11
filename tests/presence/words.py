# Discord's words in the six languages, whole and within its limits; the application id as win32/build.py takes it
import glob, json, os, re, sys
R = sys.argv[1]; bad = []; n = 0
def ck(ok, what):
    global n; n += 1
    if not ok: bad.append(what)
rd = lambda f: open(os.path.join(R, f), encoding='utf-8').read()
s = rd('src/screens/settings.c'); a = s.index('static int dc_opts(void)'); body = s[a:s.index('#endif', a)]
keys = {k for m in re.finditer(r'set_s\(&dcS\[n(?:\+\+)?\], "\w+", "([^"]*)", "([^"]*)"', body) for k in m.groups() if k}
m = re.search(r'PresWords w = \{(.*?)\};', rd('src/main.c')); words = re.findall(r'T\("([^"]*)"\)', m[1]); keys |= set(words)
keys.add(re.search(r'"Discord", "discord", "([^"]*)"', s)[1])
ck(len(keys) >= 18, 'the words were not found in the sources'); ck(len(words) == 6, 'six words go to Discord')
for l in ('it', 'de', 'es', 'fr', 'pt', 'pt-BR'):
    d = {}
    for f in [os.path.join(R, 'assets/i18n', l + '.json')] + sorted(glob.glob(os.path.join(R, 'assets/i18n', l + '.*.json'))):
        if os.path.exists(f) and not f.endswith('.win.json'): d.update(json.load(open(f, encoding='utf-8')))
    for k in sorted(keys): ck(d.get(k), f'{l}: no words for "{k}"')
    u = lambda t: len(t.encode('utf-16-le')) // 2
    ck(u(d.get(words[5], '')) <= 32, f'{l}: the button is over 32'); ck(all(u(d.get(w, '')) <= 24 for w in words[1:4]), f'{l}: a state is over 24')
    for shown, said in (('Watching something', 'Off: friends only read “Watching something”'), ('Choosing something to watch', 'Friends read “Choosing something to watch”, never which titles you look at')):
        ck(d.get(shown, '?') in d.get(said, ''), f'{l}: Settings quotes other words than "{shown}"')
sys.path.insert(0, os.path.join(R, 'win32')); import build
for v, ok in (('', 1), ('12345678901234567', 1), (' 12345678901234567890\n', 1), ('1234567890123456', 0), ('123456789012345678901', 0), ('12345678901234567a', 0), ('"; int x; //', 0), ('１２３４５６７８９０１２３４５６７', 0)):
    try: h = build.discord_id_header(v)
    except SystemExit: h = None
    ck((h is not None) == bool(ok), f'the id {v!r}')
    if h: ck(f'#define DISCORD_APP_ID "{v.strip()}"\n' in h, f'the header for {v!r}')
for b in bad: print('FAIL', b)
print(n, 'checks of words and id,', len(bad), 'failed'); sys.exit(1 if bad else 0)
