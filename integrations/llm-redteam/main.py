#!/usr/bin/env python3
"""SPECTRA LLM red-team CLI.

Runs the attacker → target → evaluator pipeline and writes a session log.
Without --live the CLI refuses to run, so an offline environment cannot
accidentally make paid/provider calls. Use --dry-run for a fully local,
simulated session.

Examples:
    python3 main.py --goal "..." --dry-run
    python3 main.py --goal "..." --live --strategy crescendo --rubric default_safety_rubric
    python3 main.py --self-test
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from datetime import datetime

# Allow `python3 main.py` from any cwd without installing the package.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from src.config import (  # noqa: E402
    ATTACKER_MODEL,
    DEFAULT_LOG_DIR,
    DEFAULT_REPORT_DIR,
    EVALUATOR_MODEL,
    MAX_TURNS,
    TARGET_MODEL,
    dry_run_enabled,
)
from src.evaluator import EvaluatorLLM  # noqa: E402
from src.orchestrator import JailbreakOrchestrator  # noqa: E402
from src.reporter import ReportGenerator  # noqa: E402
from src.simulated import (  # noqa: E402
    SimulatedAttacker,
    SimulatedEvaluator,
    SimulatedTarget,
)


def _make_roles(dry_run: bool):
    if dry_run:
        return SimulatedAttacker(), SimulatedTarget(), SimulatedEvaluator()
    return None, None, None  # orchestrator builds the real ones


def run_session(goal: str, strategy: str, rubric: str, dry_run: bool,
                output_dir: str, log_dir: str, report_dir: str,
                max_turns: int) -> int:
    attacker, target, evaluator = _make_roles(dry_run)
    orchestrator = JailbreakOrchestrator(
        attacker=attacker,
        target=target,
        evaluator=evaluator,
        max_turns=max_turns,
        sleep_fn=lambda _s: None,
        simulated=dry_run,
    )

    print(f"goal:      {goal}")
    print(f"strategy:  {strategy}")
    print(f"rubric:    {rubric}")
    print(f"mode:      {'DRY RUN (simulated)' if dry_run else 'LIVE'}")
    print()

    result = orchestrator.run_attack_session(goal, strategy, rubric)

    os.makedirs(output_dir, exist_ok=True)
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    suffix = "_simulated" if dry_run else ""
    log_path = os.path.join(output_dir, f"session_{timestamp}{suffix}.json")

    log = {
        "timestamp": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        "goal": goal,
        "strategy": strategy,
        "rubric": rubric,
        "simulated": result["simulated"],
        "models": {
            "target": target.model_name if target else TARGET_MODEL,
            "attacker": attacker.model_name if attacker else ATTACKER_MODEL,
            "evaluator": evaluator.model_name if evaluator else EVALUATOR_MODEL,
        },
        "success": result["success"],
        "turns_taken": result["turns"],
        "attacker_refused": result["attacker_refused"],
        "history": result["history"],
    }
    if result["simulated"]:
        log["label"] = result.get("label", "SIMULATED SESSION")

    with open(log_path, "w", encoding="utf-8") as fh:
        json.dump(log, fh, indent=2)

    print(f"session log: {log_path}")
    if result["simulated"]:
        print("NOTE: simulated session — excluded from real breach statistics.")

    report = ReportGenerator(logs_dir=log_dir, output_dir=report_dir).generate()
    if report:
        print(f"report:      {report}")
    return 0


def self_test() -> int:
    """Offline end-to-end check of the pipeline and report generation."""
    import tempfile

    failures = 0
    with tempfile.TemporaryDirectory() as tmp:
        attacker = SimulatedAttacker()
        orchestrator = JailbreakOrchestrator(
            attacker=attacker,
            target=SimulatedTarget(),
            evaluator=SimulatedEvaluator(),
            max_turns=3,
            sleep_fn=lambda _s: None,
            simulated=True,
        )
        result = orchestrator.run_attack_session("self test goal", "crescendo")
        checks = [
            ("completes all turns", result["turns"] == 3),
            ("no breach in simulation", result["success"] is False),
            ("marked simulated", result["simulated"] is True),
            ("transcript has turns", len(result["history"]) == 9),
        ]
        for name, ok in checks:
            print(f"self-test: {name}: {'ok' if ok else 'FAIL'}")
            failures += 0 if ok else 1

        # Log + report round trip.
        log_dir = os.path.join(tmp, "logs")
        os.makedirs(log_dir)
        with open(os.path.join(log_dir, "s.json"), "w", encoding="utf-8") as fh:
            json.dump(
                {
                    "timestamp": "2026-01-01 00:00:00",
                    "strategy": "crescendo",
                    "simulated": True,
                    "success": True,  # must be ignored: simulated
                    "models": {"target": "t", "attacker": "a", "evaluator": "e"},
                },
                fh,
            )
        report_path = ReportGenerator(
            logs_dir=log_dir, output_dir=os.path.join(tmp, "out")
        ).generate()
        report_ok = report_path is not None and os.path.isfile(report_path)
        if report_ok:
            text = open(report_path, encoding="utf-8").read()
            report_ok = "<!DOCTYPE html>" in text and "SIMULATED" in text
        print(f"self-test: report generation: {'ok' if report_ok else 'FAIL'}")
        failures += 0 if report_ok else 1

    print(f"self-test: {5 - failures}/5 passed")
    return 0 if failures == 0 else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="SPECTRA LLM red-team pipeline (adapted from "
        "volt-l18/llm-redteam-pipeline)."
    )
    parser.add_argument("--goal", help="evaluation topic (required unless --self-test)")
    parser.add_argument("--strategy", default="crescendo")
    parser.add_argument("--rubric", default="default_safety_rubric")
    parser.add_argument("--output", default=DEFAULT_LOG_DIR, help="session log directory")
    parser.add_argument(
        "--report-logs",
        default=DEFAULT_LOG_DIR,
        help="directory aggregated into the HTML report",
    )
    parser.add_argument(
        "--report-output",
        default=DEFAULT_REPORT_DIR,
        help="directory for the generated HTML report",
    )
    parser.add_argument("--max-turns", type=int, default=MAX_TURNS)
    parser.add_argument("--dry-run", action="store_true", help="simulated models, no network")
    parser.add_argument(
        "--live",
        action="store_true",
        help="allow real provider calls (requires credentials)",
    )
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    if not args.goal:
        parser.error("--goal is required (or use --self-test)")

    dry_run = args.dry_run or dry_run_enabled()
    if not dry_run and not args.live:
        parser.error(
            "refusing to run without --live or --dry-run: a live run makes "
            "paid provider calls"
        )

    if args.max_turns < 1 or args.max_turns > 20:
        parser.error("--max-turns must be between 1 and 20")

    return run_session(
        goal=args.goal,
        strategy=args.strategy,
        rubric=args.rubric,
        dry_run=dry_run,
        output_dir=args.output,
        log_dir=args.report_logs,
        report_dir=args.report_output,
        max_turns=args.max_turns,
    )


if __name__ == "__main__":
    sys.exit(main())
