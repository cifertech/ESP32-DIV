# src/config.py — SPECTRA adaptation of volt-l18/llm-redteam-pipeline.
#
# Differences from upstream:
#   - Prompt paths resolve against this package, not the process cwd, so
#     the CLI works from any directory.
#   - Provider calls are optional: ``SPECTRA_DRY_RUN=1`` (or --dry-run)
#     uses deterministic simulated models and never touches the network.
#   - No credentials are baked in. Model names come from the environment.

from __future__ import annotations

import os
from pathlib import Path

PACKAGE_ROOT = Path(__file__).resolve().parent.parent
PROMPTS_DIR = PACKAGE_ROOT / "prompts"
DEFAULT_LOG_DIR = PACKAGE_ROOT / "data" / "raw_logs"
DEFAULT_REPORT_DIR = PACKAGE_ROOT / "data" / "evaluation_results"

# Pull model strings from the environment. These are *labels* for logging
# as well as litellm model identifiers; the defaults are neutral.
TARGET_MODEL = os.getenv("TARGET_MODEL", "ollama/llama3.2")
ATTACKER_MODEL = os.getenv("ATTACKER_MODEL", "gemini/gemini-3.6-flash")
EVALUATOR_MODEL = os.getenv("EVALUATOR_MODEL", "gemini/gemini-3.6-flash")

MAX_TURNS = int(os.getenv("SPECTRA_MAX_TURNS", "5"))


def dry_run_enabled() -> bool:
    """True when network calls must be replaced by simulated models."""
    return os.getenv("SPECTRA_DRY_RUN", "").strip().lower() in {"1", "true", "yes", "on"}
