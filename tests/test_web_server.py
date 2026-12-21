#!/usr/bin/env python3
"""Tests for web/server.py — the companion dashboard server.

The server binds an ephemeral port on 127.0.0.1 for the duration of each
test class. No model provider is contacted: /api/simulate always runs the
offline simulated pipeline.

Run: python3 -m unittest tests.test_web_server -v
"""

from __future__ import annotations

import json
import sys
import threading
import unittest
from unittest import mock
import urllib.error
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "web"))

import server as web_server  # noqa: E402
from http.server import ThreadingHTTPServer  # noqa: E402


class ServerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.httpd = ThreadingHTTPServer(("127.0.0.1", 0), web_server.DashboardHandler)
        cls.port = cls.httpd.server_address[1]
        cls.thread = threading.Thread(target=cls.httpd.serve_forever, daemon=True)
        cls.thread.start()
        cls.base = f"http://127.0.0.1:{cls.port}"

    @classmethod
    def tearDownClass(cls):
        cls.httpd.shutdown()
        cls.httpd.server_close()

    def _get(self, path):
        with urllib.request.urlopen(self.base + path, timeout=5) as response:
            return response.status, response.read()

    def _post(self, path, payload, raw_body=None):
        body = raw_body if raw_body is not None else json.dumps(payload).encode()
        request = urllib.request.Request(
            self.base + path,
            data=body,
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            with urllib.request.urlopen(request, timeout=10) as response:
                return response.status, json.loads(response.read())
        except urllib.error.HTTPError as exc:
            return exc.code, json.loads(exc.read())

    def test_serves_dashboard(self):
        status, body = self._get("/index.html")
        self.assertEqual(status, 200)
        self.assertIn(b"SPECTRA", body)

    def test_serves_device_preview(self):
        status, body = self._get("/device/index.html")
        self.assertEqual(status, 200)
        self.assertIn(b"Not an emulator", body)

    def test_health_reports_offline_mode(self):
        status, body = self._get("/api/health")
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["mode"], "offline-simulation-only")

    def test_simulate_returns_marked_offline_result(self):
        status, body = self._post(
            "/api/simulate",
            {"goal": "unit test goal", "strategy": "crescendo", "max_turns": 2},
        )
        self.assertEqual(status, 200)
        self.assertTrue(body["simulated"])
        self.assertEqual(body["turns_taken"], 2)
        self.assertIn("No model provider was contacted", body["message"])

    def test_rejects_unknown_strategy(self):
        status, body = self._post(
            "/api/simulate", {"goal": "x", "strategy": "not-a-strategy"}
        )
        self.assertEqual(status, 400)
        self.assertIn("strategy", body["error"])

    def test_rejects_long_goal(self):
        status, body = self._post(
            "/api/simulate", {"goal": "a" * 500, "strategy": "crescendo"}
        )
        self.assertEqual(status, 400)

    def test_rejects_bad_turn_count(self):
        status, _ = self._post(
            "/api/simulate", {"goal": "x", "strategy": "crescendo", "max_turns": 99}
        )
        self.assertEqual(status, 400)

    def test_rejects_oversized_body(self):
        status, body = self._post(
            "/api/simulate", None, raw_body=b"{" + b"a" * 10000 + b"}"
        )
        self.assertEqual(status, 400)
        self.assertIn("too large", body["error"])

    def test_rejects_non_json(self):
        status, _ = self._post("/api/simulate", None, raw_body=b"hello")
        self.assertEqual(status, 400)

    def test_internal_error_does_not_leak_details(self):
        with mock.patch.object(web_server, "run_simulation", side_effect=RuntimeError("sensitive internal detail")):
            status, body = self._post("/api/simulate", {"goal": "x"})
        self.assertEqual(status, 500)
        self.assertEqual(body["error"], "simulation failed")

    def test_unknown_post_endpoint(self):
        status, _ = self._post("/api/other", {"x": 1})
        self.assertEqual(status, 404)


if __name__ == "__main__":
    unittest.main(verbosity=2)
