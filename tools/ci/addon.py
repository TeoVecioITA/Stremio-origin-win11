"""addon.py <state.json> <port>: serve.py's addon put among the installed ones (the pictures' own data folder, no account)."""
import json, os, sys

p, port = sys.argv[1], sys.argv[2]
d = json.load(open(p, encoding="utf-8")) if os.path.isfile(p) else {}
a = d.get("addons") if isinstance(d.get("addons"), list) else []
a = [x for x in a if "cinemeta" not in x.get("transportUrl", "")]
# its genres too: Discover's folders are made of them
a.append({"transportUrl": "https://v3-cinemeta.strem.io/manifest.json", "flags": {"official": True, "protected": True}, "manifest": {"id": "com.linvo.cinemeta", "version": "3.0.0", "name": "Cinemeta", "resources": ["catalog", "meta"], "types": ["movie", "series"], "idPrefixes": ["tt"],
          "catalogs": [{"type": t, "id": "top", "name": "Popular", "extra": [{"name": "genre", "options": ["Action", "Adventure", "Animation", "Comedy", "Crime", "Drama", "Fantasy", "Horror", "Sci-Fi", "Thriller"]}, {"name": "search"}, {"name": "skip"}]} for t in ("movie", "series")]}})
a = [x for x in a if "127.0.0.1" not in x.get("transportUrl", "")]
a.append({"transportUrl": f"http://127.0.0.1:{port}/manifest.json", "flags": {}, "manifest": {"id": "org.sb.look", "version": "1.0.0", "name": "Prova", "resources": ["stream"], "types": ["movie", "series"], "idPrefixes": ["tt"], "catalogs": []}})
d["addons"] = a; os.makedirs(os.path.dirname(p), exist_ok=True)
json.dump(d, open(p, "w", encoding="utf-8"), ensure_ascii=False)
print(p, "addons:", ", ".join(x["manifest"]["name"] for x in a))
