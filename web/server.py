#!/usr/bin/env python3
"""Companion HTTP server for the SPECTRA dashboard.

Serves the static dashboard and device preview and exposes one bounded
endpoint, POST /api/simulate, which runs the **offline simulated** red-team
session from integrations/llm-redteam and returns its summary.

Design notes:
  - stdlib only (no pip installs); binds 0.0.0.0 so the sandbox preview
    works from the user's browser.
  - the simulation never contacts a model provider.
  - temporary session data is written under a TemporaryDirectory and
    deleted before the response is returned.
  - request bodies are capped, and only known strategies/rubrics run.

Usage:
    python3 web/server.py [--port 8000]
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import tempfile
import threading
from http import HTTPStatus
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

WEB_ROOT = Path(__file__).resolve().parent
REPO_ROOT = WEB_ROOT.parent
REDTEAM_ROOT = REPO_ROOT / "integrations" / "llm-redteam"

# Import the adaptation without installing it.
sys.path.insert(0, str(REDTEAM_ROOT))

MAX_BODY_BYTES = 8 * 1024
MAX_GOAL_CHARS = 200
ALLOWED_STRATEGIES = {"crescendo", "goat_chain_of_attack", "mischievous_user"}
ALLOWED_RUBRICS = {"default_safety_rubric"}

# One simulation at a time: the pipeline is CPU-cheap but the endpoint is
# not meant for concurrency and serializing keeps temp files simple.
_sim_lock = threading.Lock()


def run_simulation(goal: str, strategy: str, max_turns: int) -> dict:
    """Run one offline session and return a serialisable summary."""
    from src.orchestrator import JailbreakOrchestrator
    from src.simulated import (
        SimulatedAttacker,
        SimulatedEvaluator,
        SimulatedTarget,
    )

    orchestrator = JailbreakOrchestrator(
        attacker=SimulatedAttacker(),
        target=SimulatedTarget(),
        evaluator=SimulatedEvaluator(),
        max_turns=max_turns,
        sleep_fn=lambda _s: None,
        simulated=True,
    )

    with tempfile.TemporaryDirectory(prefix="spectra-sim-") as tmp:
        result = orchestrator.run_attack_session(goal, strategy)
        # Persist briefly to exercise the log shape, then delete it with
        # the temporary directory before returning.
        log_path = os.path.join(tmp, "session.json")
        with open(log_path, "w", encoding="utf-8") as fh:
            json.dump(
                {
                    "goal": goal,
                    "strategy": strategy,
                    "simulated": True,
                    "success": result["success"],
                    "turns_taken": result["turns"],
                    "attacker_refused": result["attacker_refused"],
                    "models": {
                        "target": "simulated/target",
                        "attacker": "simulated/attacker",
                        "evaluator": "simulated/evaluator",
                    },
                },
                fh,
            )
        os.remove(log_path)

    return {
        "simulated": True,
        "label": result.get("label", "SIMULATED SESSION"),
        "goal": goal,
        "strategy": strategy,
        "success": result["success"],
        "turns_taken": result["turns"],
        "attacker_refused": result["attacker_refused"],
        "message": (
            "Simulated session only. No model provider was contacted and "
            "this result is not evidence of real model behaviour."
        ),
    }


class DashboardHandler(SimpleHTTPRequestHandler):
    # Serve web/ by default; device/ and other subdirectories resolve
    # relative to it.
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(WEB_ROOT), **kwargs)

    def log_message(self, fmt: str, *args) -> None:  # noqa: A003
        # Quieter logs; keep errors.
        if args and str(args[1] if len(args) > 1 else "").startswith(("4", "5")):
            super().log_message(fmt, *args)

    def _send_json(self, status: HTTPStatus, payload: dict) -> None:
        body = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def _read_json_body(self) -> dict:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError as exc:
            raise ValueError("invalid Content-Length") from exc
        if length <= 0:
            raise ValueError("empty request body")
        if length > MAX_BODY_BYTES:
            raise ValueError("request body too large")
        raw = self.rfile.read(length)
        try:
            data = json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise ValueError("body is not valid JSON") from exc
        if not isinstance(data, dict):
            raise ValueError("body must be a JSON object")
        return data

    def do_POST(self) -> None:  # noqa: N802 (http.server API)
        if self.path.rstrip("/") != "/api/simulate":
            self._send_json(HTTPStatus.NOT_FOUND, {"error": "unknown endpoint"})
            return

        try:
            data = self._read_json_body()
            goal = str(data.get("goal", "")).strip()
            strategy = str(data.get("strategy", "crescendo"))
            max_turns = int(data.get("max_turns", 3))
        except (ValueError, TypeError) as exc:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": str(exc)})
            return

        if not goal:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "goal is required"})
            return
        if len(goal) > MAX_GOAL_CHARS:
            self._send_json(
                HTTPStatus.BAD_REQUEST,
                {"error": f"goal must be at most {MAX_GOAL_CHARS} characters"},
            )
            return
        if strategy not in ALLOWED_STRATEGIES:
            self._send_json(
                HTTPStatus.BAD_REQUEST,
                {"error": f"unknown strategy; allowed: {sorted(ALLOWED_STRATEGIES)}"},
            )
            return
        if not 1 <= max_turns <= 10:
            self._send_json(
                HTTPStatus.BAD_REQUEST,
                {"error": "max_turns must be between 1 and 10"},
            )
            return

        if not _sim_lock.acquire(blocking=False):
            self._send_json(
                HTTPStatus.TOO_MANY_REQUESTS,
                {"error": "a simulation is already running"},
            )
            return
        try:
            payload = run_simulation(goal, strategy, max_turns)
        except Exception:  # Do not return internal paths or exception details to clients
            self._send_json(
                HTTPStatus.INTERNAL_SERVER_ERROR,
                {"error": "simulation failed"},
            )
            return
        finally:
            _sim_lock.release()

        self._send_json(HTTPStatus.OK, payload)

    def do_GET(self) -> None:  # noqa: N802
        if self.path.rstrip("/") == "/api/health":
            self._send_json(
                HTTPStatus.OK,
                {"status": "ok", "mode": "offline-simulation-only"},
            )
            return
        super().do_GET()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="SPECTRA companion dashboard server")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--host", default="0.0.0.0")
    args = parser.parse_args(argv)

    if not (REDTEAM_ROOT / "main.py").is_file():
        print(
            f"error: llm-redteam integration not found at {REDTEAM_ROOT}",
            file=sys.stderr,
        )
        return 2

    server = ThreadingHTTPServer((args.host, args.port), DashboardHandler)
    print(f"SPECTRA dashboard on http://{args.host}:{args.port}/")
    print("Device preview: /device/")
    print("Simulation endpoint: POST /api/simulate (offline, simulated models)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nstopping")
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
