"""Loopback-only, read-only JSON/HTML adapter. Python 3, no third-party packages."""

import argparse
import json
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit


def default_snapshot(directory):
    local = directory / "world-state.json"
    if local.is_file() or (directory.parent / "SimpleGame.exe").is_file():
        return local
    return directory.parent / "x64/Debug/monitoring/world-state.json"


def main():
    parser = argparse.ArgumentParser(description="에르마린 로컬 모니터")
    parser.add_argument("--snapshot", type=Path, default=default_snapshot(Path(__file__).resolve().parent))
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--open", action="store_true", help="open the monitor in the default browser")
    args = parser.parse_args()
    html = Path(__file__).with_name("index.html").read_bytes()

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass  # No per-request console spam.

        def do_GET(self):
            if self.headers.get("Host") not in (f"127.0.0.1:{args.port}", f"localhost:{args.port}"):
                self.send_error(403)
                return
            route = urlsplit(self.path).path
            if route == "/":
                self.respond(200, html, "text/html; charset=utf-8")
            elif route == "/api/snapshot":
                try:
                    # Read/close before sending: never hold the game snapshot open for a slow browser.
                    data = args.snapshot.read_bytes()
                    if len(data) > 4 * 1024 * 1024:
                        raise ValueError("snapshot too large")
                    payload = json.loads(data)
                    if payload.get("schema_version") != 1 or not isinstance(payload.get("worlds"), list):
                        raise ValueError("unsupported snapshot")
                    self.respond(200, data, "application/json; charset=utf-8")
                except (OSError, ValueError, AttributeError):
                    self.respond(503, b'{"error":"snapshot_unavailable"}', "application/json")
            else:
                self.send_error(404)

        def respond(self, status, data, content_type):
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'")
            self.end_headers()
            try:
                self.wfile.write(data)
            except (BrokenPipeError, ConnectionResetError):
                pass

    url = f"http://127.0.0.1:{args.port}/"
    try:
        server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    except OSError:
        # Another monitor already serves this port (for example from an earlier game run): just show it.
        if args.open:
            webbrowser.open(url)
        return
    with server:
        if args.open:
            threading.Timer(0.3, webbrowser.open, (url,)).start()
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
