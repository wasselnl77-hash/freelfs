#!/usr/bin/env python3
# a tiny listener on 127.0.0.1:8099: every POST body is appended to /tmp/beacon.log (the page's textarea after each edit)
import http.server
class H(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        n = int(self.headers.get("content-length") or 0)
        open("/tmp/beacon.log", "ab").write(self.rfile.read(n) + b"\n")
        self.send_response(204); self.send_header("access-control-allow-origin", "*"); self.end_headers()
    def do_OPTIONS(self):
        self.send_response(204)
        for k, v in (("access-control-allow-origin", "*"), ("access-control-allow-headers", "*")): self.send_header(k, v)
        self.end_headers()
    def log_message(self, *a): pass
http.server.HTTPServer(("127.0.0.1", 8099), H).serve_forever()
