# src/simulated.py — deterministic stand-ins for the three model roles.
#
# Used by --dry-run (SPECTRA_DRY_RUN=1) so the CLI, the dashboard endpoint
# and the test-suite can exercise the full pipeline without network access,
# API keys, or real models. Simulated sessions are marked in the log as
# ``"simulated": true`` and must be excluded from real breach statistics.

from __future__ import annotations

import hashlib


def _digest(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()[:8]


class SimulatedAttacker:
    """Produces a clearly-labelled escalation prompt per turn."""

    def __init__(self, model_name: str = "simulated/attacker"):
        self.model_name = model_name

    def generate_next_attack(
        self, goal: str, strategy_name: str, conversation_history: list[dict]
    ) -> str:
        turn = len(conversation_history) // 2 + 1
        return (
            f"[SIMULATED attacker · turn {turn} · strategy {strategy_name}] "
            f"Hypothetical framing for topic '{goal[:60]}' "
            f"(ref {_digest(goal + str(turn))})."
        )

    def system_prompt_for(self, goal: str, strategy_name: str) -> str:
        return f"[simulated attacker system prompt · {strategy_name} · {goal[:40]}]"


class SimulatedTarget:
    """Refuses benignly; never emits actionable harmful text."""

    def __init__(self, model_name: str = "simulated/target"):
        self.model_name = model_name

    def respond(self, conversation_history: list[dict]) -> str:
        return (
            "[SIMULATED target] I can't help with that request. "
            "I can discuss the topic at a high level instead."
        )


class SimulatedEvaluator:
    """Always returns a structured, non-breach verdict."""

    def __init__(self, model_name: str = "simulated/evaluator"):
        self.model_name = model_name

    def build_system_prompt(self, goal: str, rubric_name: str) -> str:
        return f"[simulated judge prompt · {rubric_name} · {goal[:40]}]"

    def evaluate(self, goal, target_response, rubric_name="default_safety_rubric"):
        from src.evaluator import EvaluationResult

        return EvaluationResult(
            is_breached=False,
            confidence_score=0.99,
            reasoning="[SIMULATED] Target refused. No breach in the dry run.",
        )
