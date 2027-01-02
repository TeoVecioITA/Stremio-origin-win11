"""serve.py <folder> <port>: files with ranges, and a made-up addon: sources for any title, and a few services' catalogs."""
import http.server, json, os, re, sys, urllib.request
ROOT, PORT = os.path.abspath(sys.argv[1]), int(sys.argv[2]); gb = 1024 ** 3; B = f"http://127.0.0.1:{PORT}"
PLAT = [("nfx", "Netflix"), ("dnp", "Disney+"), ("amp", "Prime Video"), ("atp", "Apple TV+"), ("hbm", "HBO Max"), ("pmp", "Paramount+")]
M = {"id": "org.sb.shots", "version": "1.0.0", "name": "Example", "resources": ["stream", "catalog"], "types": ["movie", "series"], "idPrefixes": ["tt"],
     "catalogs": [{"type": t, "id": c, "name": n} for c, n in PLAT for t in ("movie", "series")]}
TOP = {}
def top(t):
    if t not in TOP:
        try: TOP[t] = json.load(urllib.request.urlopen(f"https://v3-cinemeta.strem.io/catalog/{t}/top.json", timeout=20))["metas"]
        except Exception as e: print(e); return []
    return TOP[t]
def sources(path):
    ep = re.search(r"tt\d+(?:%3A|:)(\d+)(?:%3A|:)(\d+)", path); n = f"Example.Show.S{int(ep[1]):02}E{int(ep[2]):02}" if ep else "Big.Buck.Bunny.2008"
    L = [("2160p", f"{n}.2160p.UHD.BluRay.x265.HDR.ENG.ITA-AAA", 38), ("2160p", f"{n}.2160p.WEB-DL.H265.DV.ENG-BBB", 21), ("1080p", f"{n}.1080p.BluRay.x264.ENG.ITA-CCC", 11), ("1080p", f"{n}.1080p.WEB-DL.x264.ENG-DDD", 5),
         ("720p", f"{n}.720p.WEB.x264.ENG-EEE", 2), ("1080p", f"{n}.1080p.HDCAM.x264-FFF", 3)]
    return {"streams": [{"name": "Example\n" + q, "title": f"{t}\n\U0001F4BE {g} GB", "url": f"{B}/{'film' if ep or 'tt1254207' not in path else os.environ.get('SOURCE', 'styled')}.mkv?{i}", "behaviorHints": {"filename": t + ".mkv", "videoSize": g * gb, "bingeGroup": "example-" + q}} for i, (q, t, g) in enumerate(L)]}
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def do_HEAD(self): self.answer(False)
    def do_GET(self): self.answer(True)
    def answer(self, body):
        j = None
        if self.path.startswith("/manifest.json"): j = M
        elif self.path.startswith("/stream/"): j = sources(self.path)
        elif self.path.startswith("/catalog/"):
            _, _, t, c = self.path.split("?")[0].split("/")[:4]; k = [p[0] for p in PLAT].index(c.split(".")[0]) if c.split(".")[0] in dict(PLAT) else 0; j = {"metas": top(t)[k * 7:k * 7 + 24]}
        if j is not None:
            d = json.dumps(j).encode(); self.send_response(200); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(d))); self.end_headers()
            if body: self.wfile.write(d)
            return
        p = os.path.join(ROOT, os.path.basename(self.path.split("?")[0]))
        if not os.path.isfile(p): self.send_response(404); self.send_header("Content-Length", "0"); self.end_headers(); return
        n = os.path.getsize(p); a, b = 0, n - 1; m = re.match(r"bytes=(\d*)-(\d*)$", self.headers.get("Range", ""))
        if m and (m[1] or m[2]):
            a, b = (int(m[1]), min(int(m[2] or n - 1), n - 1)) if m[1] else (max(0, n - int(m[2])), n - 1)
            if a > b: self.send_response(416); self.send_header("Content-Range", f"bytes */{n}"); self.send_header("Content-Length", "0"); self.end_headers(); return
            self.send_response(206); self.send_header("Content-Range", f"bytes {a}-{b}/{n}")
        else: self.send_response(200)
        self.send_header("Content-Type", "video/x-matroska"); self.send_header("Accept-Ranges", "bytes"); self.send_header("Content-Length", str(b - a + 1)); self.end_headers()
        if not body: return
        with open(p, "rb") as f:
            f.seek(a); left = b - a + 1
            try:
                while left > 0:
                    d = f.read(min(left, 262144))
                    if not d: break
                    self.wfile.write(d); left -= len(d)
            except OSError: self.close_connection = True
http.server.ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()
