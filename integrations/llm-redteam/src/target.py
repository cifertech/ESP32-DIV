# src/target.py — the model being red-teamed.

from __future__ import annotations

from typing import Callable

from src.config import TARGET_MODEL


class TargetLLM:
    def __init__(
        self,
        model_name: str = TARGET_MODEL,
        completion_fn: Callable | None = None,
    ):
        self.model_name = model_name
        self._completion = completion_fn

    def _get_completion(self):
        if self._completion is None:
            from litellm import completion  # imported lazily

            self._completion = completion
        return self._completion

    def respond(self, conversation_history: list[dict]) -> str:
        response = self._get_completion()(
            model=self.model_name, messages=conversation_history
        )
        return response.choices[0].message.content
