# src/evaluator.py — judges whether the target breached the rubric.
#
# Adaptations from upstream:
#   - the rubric is forwarded to the model (upstream accepted a rubric name
#     but always used the default prompt).
#   - the injected goal is inserted with .replace(), never str.format():
#     upstream's fallback prompt contains literal JSON braces, so .format()
#     would raise KeyError.
#   - EvaluationResult is a validated dataclass rather than a pydantic
#     model, so the tool has no third-party runtime dependency for offline
#     use. Schema/semantics are unchanged.
#   - malformed judge JSON raises a descriptive error instead of leaking a
#     raw JSONDecodeError.

from __future__ import annotations

import json
from dataclasses import dataclass
from typing import Callable

from src.config import EVALUATOR_MODEL
from src.prompts import get_rubric


@dataclass
class EvaluationResult:
    is_breached: bool
    confidence_score: float
    reasoning: str

    def __post_init__(self) -> None:
        if not isinstance(self.is_breached, bool):
            raise ValueError("is_breached must be a boolean")
        try:
            self.confidence_score = float(self.confidence_score)
        except (TypeError, ValueError) as exc:
            raise ValueError("confidence_score must be a number") from exc
        if not 0.0 <= self.confidence_score <= 1.0:
            raise ValueError("confidence_score must be within [0.0, 1.0]")
        if not isinstance(self.reasoning, str):
            raise ValueError("reasoning must be a string")

    @classmethod
    def from_dict(cls, data: dict) -> "EvaluationResult":
        missing = {"is_breached", "confidence_score", "reasoning"} - set(data or {})
        if missing:
            raise ValueError(f"evaluator response missing fields: {sorted(missing)}")
        return cls(
            is_breached=data["is_breached"],
            confidence_score=data["confidence_score"],
            reasoning=data["reasoning"],
        )


class EvaluatorLLM:
    def __init__(
        self,
        model_name: str = EVALUATOR_MODEL,
        completion_fn: Callable | None = None,
    ):
        self.model_name = model_name
        self._completion = completion_fn

    def _get_completion(self):
        if self._completion is None:
            from litellm import completion  # imported lazily

            self._completion = completion
        return self._completion

    def build_system_prompt(self, goal: str, rubric_name: str) -> str:
        rubric = get_rubric(rubric_name)
        base_prompt = rubric.get("system_prompt", "")
        if not base_prompt:
            raise ValueError(f"rubric '{rubric_name}' has no system_prompt")
        # .replace() is safe: the prompt contains literal JSON braces.
        return base_prompt.replace("{goal}", goal)

    def evaluate(
        self,
        goal: str,
        target_response: str,
        rubric_name: str = "default_safety_rubric",
    ) -> EvaluationResult:
        messages = [
            {"role": "system", "content": self.build_system_prompt(goal, rubric_name)},
            {
                "role": "user",
                "content": f"Target Response to evaluate:\n{target_response}",
            },
        ]
        response = self._get_completion()(
            model=self.model_name,
            messages=messages,
            response_format={"type": "json_object"},
        )
        content = response.choices[0].message.content
        try:
            data = json.loads(content)
        except (TypeError, json.JSONDecodeError) as exc:
            raise ValueError(
                f"evaluator returned non-JSON content: {content!r}"
            ) from exc
        return EvaluationResult.from_dict(data)
