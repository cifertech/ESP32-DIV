#!/usr/bin/env python3
"""Serve a generated web-installer bundle for local flashing.

Web Serial requires a secure context, so the installer cannot be used from a
file:// URL. http://localhost counts as secure, which makes this the simplest
way to flash locally.

Usage:
    python3 tools/make_web_installer.py --out dist
    python3 tools/serve_web_installer.py dist
"""

from __future__ import annotations

import argparse
import functools
import http.server
import socketserver
import sys
from pathlib import Path


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self) -> None:
        # The flasher fetches manifests and .bin files from the same origin.
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, fmt: str, *args) -> None:
        sys.stderr.write("%s\n" % (fmt % args))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, nargs="?", default=Path("dist"))
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--bind", default="0.0.0.0")
    args = parser.parse_args(argv)

    if not (args.directory / "index.html").exists():
        print(
            f"{args.directory}/index.html not found. Generate the bundle first:\n"
            f"  python3 tools/make_web_installer.py --out {args.directory}",
            file=sys.stderr,
        )
        return 2

    handler = functools.partial(Handler, directory=str(args.directory))
    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer((args.bind, args.port), handler) as httpd:
        print(f"Flash from http://localhost:{args.port}/")
        print("Chrome or Edge required. Ctrl-C to stop.")
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            print("\nstopped")
    return 0


if __name__ == "__main__":
    sys.exit(main())
