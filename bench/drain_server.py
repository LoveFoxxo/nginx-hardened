#!/usr/bin/env python3
"""Loopback drain upstream for nginx request-body benchmarks.

Reads the full request body and returns a fixed 200. It only exists so nginx
has a real upstream that consumes a proxied POST body over keep-alive; it is
not part of nginx-NOZ production code. Stdlib only.
"""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class DrainHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def _drain(self):
        length = int(self.headers.get("Content-Length") or 0)
        remaining = length
        while remaining > 0:
            chunk = self.rfile.read(min(remaining, 1 << 20))
            if not chunk:
                break
            remaining -= len(chunk)

        body = b"ok"
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "keep-alive")
        self.end_headers()
        self.wfile.write(body)

    do_POST = _drain
    do_PUT = _drain

    def do_GET(self):
        body = b"ok"
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=18091)
    args = ap.parse_args()

    server = ThreadingHTTPServer((args.host, args.port), DrainHandler)
    server.daemon_threads = True
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
