#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""docs/ on http://localhost:8002, for this computer only: the panel and the library, never from the browser's cache.

  python3 tools/serve.py [PORT] [--open]      Ctrl+C stops it"""
import functools
import http.server
import sys
import webbrowser
from pathlib import Path


class Fresh(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".js": "text/javascript", ".wasm": "application/wasm",
                      ".svg": "image/svg+xml", ".json": "application/json"}     # (Windows' registry can say otherwise)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_request(self, *a):
        pass


def main(argv):
    port = int(next((a for a in argv if a.isdigit()), 8002))
    docs = Path(__file__).resolve().parents[1] / "docs"
    with http.server.ThreadingHTTPServer(("127.0.0.1", port), functools.partial(Fresh, directory=str(docs))) as s:
        url = f"http://localhost:{port}/"
        print(f"panel    {url}panel/\nlibrary  {url}library.html\nCtrl+C stops")
        if "--open" in argv:
            webbrowser.open(url + "panel/")
        try:
            s.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main(sys.argv[1:])
