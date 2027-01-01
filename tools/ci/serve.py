"""serve.py <folder> <port>: files on 127.0.0.1 with ranges, as an addon's stream; and an addon of our own
(/manifest.json, /stream/...): made-up sources, for the sources list's pictures."""
import http.server, json, os, re, sys

ROOT = os.path.abspath(sys.argv[1])

M = {"id": "org.sb.look", "version": "1.0.0", "name": "Prova", "resources": ["stream"], "types": ["movie", "series"], "idPrefixes": ["tt"], "catalogs": []}


def sources():
    gb = 1024 ** 3
    L = [("2160p", "Inception.2010.2160p.UHD.BluRay.x265.HDR.iTA.ENG-AAA", 58), ("2160p", "Inception.2010.2160p.WEB-DL.H265.DV.ENG-BBB", 24), ("1080p", "Inception.2010.1080p.BluRay.x264.iTA.ENG-CCC", 12),
         ("1080p", "Inception.2010.1080p.WEB-DL.x264.ENG-DDD", 6), ("720p", "Inception.2010.720p.BRRip.x264.iTA-EEE", 2), ("1080p", "Inception.2010.1080p.HDCAM.x264-FFF", 3), ("1080p", "Inception.The.Cobol.Job.2010.1080p.WEB.x264-GGG", 1)]
    return {"streams": [{"name": "Prova\n" + q, "title": f"{t}\n\U0001F4BE {g} GB", "url": f"http://127.0.0.1:{sys.argv[2]}/film.mkv?{i}", "behaviorHints": {"filename": t + ".mkv", "videoSize": g * gb}} for i, (q, t, g) in enumerate(L)]}


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a): pass

    def do_HEAD(self): self.answer(False)

    def do_GET(self): self.answer(True)

    def answer(self, body):
        j = M if self.path.startswith("/manifest.json") else sources() if self.path.startswith("/stream/") else None
        if j is not None:
            d = json.dumps(j).encode(); self.send_response(200); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(d))); self.end_headers()
            if body: self.wfile.write(d)
            return
        p = os.path.join(ROOT, os.path.basename(self.path.split("?")[0]))
        if not os.path.isfile(p):
            self.send_response(404); self.send_header("Content-Length", "0"); self.end_headers(); return
        n = os.path.getsize(p); a, b = 0, n - 1
        m = re.match(r"bytes=(\d*)-(\d*)$", self.headers.get("Range", ""))
        if m and (m[1] or m[2]):
            a, b = (int(m[1]), min(int(m[2] or n - 1), n - 1)) if m[1] else (max(0, n - int(m[2])), n - 1)
            if a > b:
                self.send_response(416); self.send_header("Content-Range", f"bytes */{n}"); self.send_header("Content-Length", "0"); self.end_headers(); return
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


http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), H).serve_forever()
