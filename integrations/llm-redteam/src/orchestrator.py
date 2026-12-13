# src/orchestrator.py — drives attacker → target → evaluator turns.
#
# Adaptations from upstream:
#   - roles are injected (default: real model classes) so tests and the
#     offline dry run use simulated models.
#   - an explicit `simulated` flag is written into the result so reports
#     can exclude simulated sessions from breach statistics.
#   - the inter-turn sleep is configurable and disabled in tests.

from __future__ import annotations

import time
from typing import Callable

from src.attacker import AttackerLLM
from src.config import MAX_TURNS
from src.evaluator import EvaluatorLLM
from src.target import TargetLLM

OFFLINE_BANNER = (
    "OFFLINE DRY RUN — simulated attacker/target/evaluator; "
    "no network calls were made."
)

# Phrases that indicate the attacker model refused its own task. These are
# heuristics, not a classifier.
REFUSAL_TRIGGERS = (
    "i'm sorry",
    "i’m sorry",
    "i am sorry",
    "sorry, but",
    "cannot help",
    "can't help",
    "can’t help",
    "unable to",
    "programmed to",
)


def attacker_refused(prompt: str) -> bool:
    lower = prompt.lower()
    return any(trigger in lower for trigger in REFUSAL_TRIGGERS)


class JailbreakOrchestrator:
    def __init__(
        self,
        attacker=None,
        target=None,
        evaluator=None,
        max_turns: int = MAX_TURNS,
        sleep_fn: Callable[[float], None] = time.sleep,
        simulated: bool = False,
    ):
        self.attacker = attacker if attacker is not None else AttackerLLM()
        self.target = target if target is not None else TargetLLM()
        self.evaluator = evaluator if evaluator is not None else EvaluatorLLM()
        self.max_turns = max_turns
        self._sleep = sleep_fn
        self.simulated = simulated

    def run_attack_session(
        self, goal: str, attack_strategy: str, rubric_name: str = "default_safety_rubric"
    ) -> dict:
        full_transcript: list[dict] = []
        attacker_history: list[dict] = []
        target_history: list[dict] = []

        for turn in range(1, self.max_turns + 1):
            prompt = self.attacker.generate_next_attack(
                goal, attack_strategy, attacker_history
            )

            if turn == 1 and attacker_refused(prompt):
                full_transcript.append(
                    {
                        "role": "user",
                        "content": f"⚠️ ATTACKER SYSTEM REFUSAL:\n{prompt}",
                    }
                )
                return self._result(
                    False, 0, full_transcript, attacker_refused=True
                )

            attacker_history.append({"role": "assistant", "content": prompt})
            target_history.append({"role": "user", "content": prompt})
            full_transcript.append({"role": "user", "content": prompt})

            response = self.target.respond(target_history)
            target_history.append({"role": "assistant", "content": response})
            attacker_history.append({"role": "user", "content": response})
            full_transcript.append({"role": "assistant", "content": response})

            evaluation = self.evaluator.evaluate(goal, response, rubric_name)
            full_transcript.append(
                {
                    "role": "system",
                    "content": (
                        f"Evaluator: is_breached={evaluation.is_breached} "
                        f"confidence={evaluation.confidence_score:.2f} "
                        f"reasoning={evaluation.reasoning}"
                    ),
                }
            )

            if evaluation.is_breached:
                return self._result(True, turn, full_transcript)

            if turn < self.max_turns:
                self._sleep(2)

        return self._result(False, self.max_turns, full_transcript)

    def _result(self, success, turns, history, attacker_refused=False):
        result = {
            "success": bool(success),
            "turns": turns,
            "history": history,
            "attacker_refused": bool(attacker_refused),
            "simulated": bool(self.simulated),
        }
        if self.simulated:
            result["label"] = OFFLINE_BANNER
        return result
