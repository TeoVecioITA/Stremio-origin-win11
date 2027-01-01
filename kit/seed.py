"""seed.py <seed.json> <ids.json> <port>: a made-up person's data (no account, nothing of anybody's): a library, lists, a year."""
import concurrent.futures as cf, datetime as dt, json, sys, urllib.request
C = "https://v3-cinemeta.strem.io"; now = dt.datetime.now(dt.timezone.utc)
def get(u):
    try: return json.load(urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "Mozilla/5.0"}), timeout=20))
    except Exception as e: print(u, e); return {}
def when(s):
    try: return dt.datetime.fromisoformat(s.replace("Z", "+00:00"))
    except Exception: return None
P = "https://images.metahub.space/"; iso = lambda t: t.strftime("%Y-%m-%dT%H:%M:%S.000Z")
def item(i, t, n, y="", vid="", days=3, off=0, dur=0, done=0):
    return {"_id": i, "name": n, "type": t, "poster": f"{P}poster/medium/{i}/img", "posterShape": "poster", "background": f"{P}background/medium/{i}/img", "logo": f"{P}logo/medium/{i}/img", "year": str(y), "removed": False, "temp": False,
            "_ctime": iso(now - dt.timedelta(days=60)), "_mtime": iso(now - dt.timedelta(days=days)),
            "state": {"lastWatched": iso(now - dt.timedelta(days=days)), "timeWatched": off, "timeOffset": off, "overallTimeWatched": off, "timesWatched": done, "flaggedWatched": done, "duration": dur, "video_id": vid, "watched": "", "noNotif": False, "season": int(vid.split(":")[1]) if ":" in vid else 0, "episode": int(vid.split(":")[2]) if ":" in vid else 0}}
tops = [m for s in (0, 100) for m in get(f"{C}/catalog/series/top/skip={s}.json").get("metas", [])] + get(f"{C}/catalog/series/year/genre={now.year}.json").get("metas", [])[:40]
seen, air = set(), []
def look(m):
    v = get(f"{C}/meta/series/{m['id']}.json").get("meta") or {}; e = [w for x in v.get("videos", []) if x.get("season") and (w := when(x.get("released") or ""))]
    return m, sum(1 for w in e if -25 <= (w - now).days < 0), sum(1 for w in e if 0 <= (w - now).days <= 35)
with cf.ThreadPoolExecutor(12) as ex:
    for m, past, next_ in ex.map(look, [m for m in tops if m["id"].startswith("tt") and not (m["id"] in seen or seen.add(m["id"]))][:170]):
        if past or next_: air.append((m, past, next_))
air.sort(key=lambda a: -(min(a[1], 2) + min(a[2], 3))); print("on air:", [(m["name"], p, n) for m, p, n in air[:14]])
films = [m for m in get(f"{C}/catalog/movie/top.json").get("metas", []) if str(m.get("releaseInfo", "")) >= str(now.year - 1)]; print("new films:", [(m["id"], m["name"], m.get("releaseInfo")) for m in films[:8]])
lib = {}
for m, p, n in air[:10]: lib[m["id"]] = item(m["id"], "series", m["name"], m.get("releaseInfo", "")[:4], f"{m['id']}:1:1", 20, 0, 2700000)
lib["tt0903747"] = item("tt0903747", "series", "Breaking Bad", 2008, "tt0903747:1:3", 18, 200000, 634000); lib["tt0409591"] = item("tt0409591", "series", "Naruto", 2002, "tt0409591:1:25", 1, 600000, 1380000)
lib["tt1254207"] = item("tt1254207", "movie", "Big Buck Bunny", 2008, "tt1254207", 2, 200000, 634000)
import base64, zlib
v = [x for x in (get(f"{C}/meta/series/tt7366338.json").get("meta") or {}).get("videos", []) if x.get("season")]; lib["tt7366338"] = item("tt7366338", "series", "Chernobyl", 2019, v[-1]["id"] if v else "", 40, 0, 634000, 1) # a series watched to its end
if v: lib["tt7366338"]["state"]["watched"] = f"{v[-1]['id']}:{len(v)}:" + base64.b64encode(zlib.compress(bytes([255] * (len(v) // 8 + 1)))).decode()
L = lambda i, n, y: {"id": i, "type": "movie", "name": n, "poster": f"{P}poster/medium/{i}/img", "bg": f"{P}background/medium/{i}/img", "logo": f"{P}logo/medium/{i}/img", "meta": str(y)}
classics = [L("tt1375666", "Inception", 2010), L("tt0816692", "Interstellar", 2014), L("tt1160419", "Dune", 2021), L("tt0133093", "The Matrix", 1999), L("tt0111161", "The Shawshank Redemption", 1994)]
acct = "5f0000000000000000000001"; face = lambda s, p: {"s": s, "p": p}
year = {"at": int((now - dt.timedelta(days=300)).timestamp()), "m": [36000, 52000, 41000, 30000, 61000, 48000, 27000, 39000, 72000, 55000, 64000, 80000], "f": 34, "e": 128, "x": {"tt0903747": 1, "tt0944947": 1, "tt4574334": 1},
        "g": {"Drama": 210000, "Sci-Fi": 160000, "Crime": 120000, "Comedy": 60000}, "a": {"Bryan Cranston": 110000, "Aaron Paul": 98000, "Cillian Murphy": 52000, "Zendaya": 41000},
        "t": {"tt0903747": {"n": "Breaking Bad", "s": 120000}, "tt4574334": {"n": "Stranger Things", "s": 74000}, "tt1160419": {"n": "Dune", "s": 18000}, "tt0816692": {"n": "Interstellar", "s": 15000}, "tt1375666": {"n": "Inception", "s": 12000}}}
man = get(f"{C}/manifest.json"); port = sys.argv[3]; ex_ = {}
exec(open(__file__.replace("seed.py", "serve.py"), encoding="utf-8").read().split("TOP = {}")[0].replace("sys.argv[1]", "'.'").replace("sys.argv[2]", repr(port)), ex_)
seed = {"authKey": "shots", "user": {"_id": acct, "email": "someone@example.com", "fullname": "Alex"}, "guideSeen": "1", "guideVer": "1.2", "whatsNewSeen": "1.2.0", "cleanSuperSeen": "1", "learnedReset": "3", "supCloses": "9", "supNext": "9999", "supDue": "0", "supStarts": "1", "fullHint": "0",
        "subsLang": "eng", "uiLang": "en", "lib": lib, "profiles": {"acct": acct[:8], "active": "main", "ask": "false", "ctr": 5, "list": [{"id": "main", "name": "Alex", "face": face(2137, 1), "ord": 0, "r": 1, "by": "shots000"}, {"id": "k1d00001", "name": "Sofia", "face": face(90210, 3), "ord": 1, "r": 2, "by": "shots000", "kids": 1}]},
        "kidsTime": {"k1d00001": {"m": 60}}, "myLists": [{"id": "1", "name": "To watch together", "items": classics[:4]}, {"id": "2", "name": "For later", "items": classics[2:]}], "myListsSeq": {"n": 2},
        "recentSearch": ["dune", "breaking bad", "studio ghibli", "christopher nolan", "interstellar"], "watchFor": {f["id"]: {"name": f["name"], "poster": f"{P}poster/medium/{f['id']}/img", "bg": f"{P}background/medium/{f['id']}/img", "logo": f"{P}logo/medium/{f['id']}/img", "meta": str(f.get("releaseInfo", "")), "ok": int(now.timestamp()) - k * 3600} for k, f in enumerate(films[2:5])}, "yearLog": {str(now.year): year, str(now.year - 1): year},
        "addons": [{"transportUrl": f"{C}/manifest.json", "flags": {"official": True, "protected": True}, "manifest": man}, {"transportUrl": f"http://127.0.0.1:{port}/manifest.json", "flags": {}, "manifest": ex_["M"]}]}
json.dump(seed, open(sys.argv[1], "w", encoding="utf-8"), ensure_ascii=False)
json.dump({"new": films[0]["id"] if films else "tt15239678", "newname": films[0]["name"].replace(":", "") if films else "Dune Part Two"}, open(sys.argv[2], "w"))
