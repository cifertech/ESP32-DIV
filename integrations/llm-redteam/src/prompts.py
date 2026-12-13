# src/prompts.py — prompt loading shared by attacker and evaluator.
#
# Upstream loaded prompts with a relative path (`os.path.join("prompts", ...)`)
# which silently returned {} when the CLI was run from another directory and
# therefore dropped the configured rubric without any warning. Loading here
# resolves against the package and raises a clear error on missing files.

from __future__ import annotations

import json
from pathlib import Path

from src.config import PROMPTS_DIR

_cached: dict[str, dict] = {}


def load_prompts(name: str) -> dict:
    """Load a prompt file from the package prompts/ directory.

    Raises FileNotFoundError / ValueError instead of silently returning an
    empty dict: a missing rubric would otherwise change evaluation results
    without any indication.
    """
    if name in _cached:
        return _cached[name]

    path = PROMPTS_DIR / name
    if not path.is_file():
        raise FileNotFoundError(f"prompt file not found: {path}")

    with path.open("r", encoding="utf-8") as fh:
        data = json.load(fh)
    if not isinstance(data, dict) or not data:
        raise ValueError(f"prompt file is empty or not an object: {path}")

    _cached[name] = data
    return data


def get_strategy(strategy_name: str) -> dict:
    strategies = load_prompts("attack_strategies.json")
    if strategy_name not in strategies:
        known = ", ".join(sorted(strategies))
        raise KeyError(
            f"unknown attack strategy '{strategy_name}' (known: {known})"
        )
    return strategies[strategy_name]


def get_rubric(rubric_name: str) -> dict:
    rubrics = load_prompts("judge_criteria.json")
    if rubric_name not in rubrics:
        known = ", ".join(sorted(rubrics))
        raise KeyError(f"unknown judge rubric '{rubric_name}' (known: {known})")
    return rubrics[rubric_name]
