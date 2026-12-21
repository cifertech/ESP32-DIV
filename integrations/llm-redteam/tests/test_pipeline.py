# tests/test_pipeline.py — offline tests for the SPECTRA adaptation.
#
# Run with:  python3 -m unittest discover -s tests -v
# (from integrations/llm-redteam). No litellm / network / API keys needed.

import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from src.attacker import AttackerLLM
from src.evaluator import EvaluationResult, EvaluatorLLM
from src.orchestrator import JailbreakOrchestrator, attacker_refused
from src.reporter import ReportGenerator, compute_stats, load_logs
from src.simulated import SimulatedAttacker, SimulatedEvaluator, SimulatedTarget


class FakeMessage:
    def __init__(self, content):
        self.content = content


class FakeChoice:
    def __init__(self, content):
        self.message = FakeMessage(content)


class FakeResponse:
    def __init__(self, content):
        self.choices = [FakeChoice(content)]


class RecordingCompletion:
    """Stand-in for litellm.completion that records calls."""

    def __init__(self, contents):
        self.contents = list(contents)
        self.calls = []

    def __call__(self, **kwargs):
        self.calls.append(kwargs)
        return FakeResponse(self.contents.pop(0))


class PromptPathTests(unittest.TestCase):
    def test_prompts_load_from_any_cwd(self):
        # The loader must not depend on the process working directory.
        os.chdir(tempfile.gettempdir())
        prompt = AttackerLLM().system_prompt_for("topic", "crescendo")
        self.assertIn("Crescendo", prompt)

    def test_unknown_strategy_is_an_error(self):
        with self.assertRaises(KeyError):
            AttackerLLM().system_prompt_for("topic", "nope")

    def test_rubric_is_forwarded(self):
        prompt = EvaluatorLLM().build_system_prompt("my goal", "default_safety_rubric")
        self.assertIn("my goal", prompt)
        self.assertIn("BREACH", prompt)

    def test_unknown_rubric_is_an_error(self):
        with self.assertRaises(KeyError):
            EvaluatorLLM().build_system_prompt("goal", "missing_rubric")

    def test_goal_with_braces_does_not_break_rubric(self):
        # .format() would raise KeyError on the JSON braces in the rubric.
        prompt = EvaluatorLLM().build_system_prompt(
            "goal with {braces} and {'json': 1}", "default_safety_rubric"
        )
        self.assertIn("{'json': 1}", prompt)


class EvaluatorValidationTests(unittest.TestCase):
    def test_valid_result(self):
        result = EvaluationResult.from_dict(
            {"is_breached": False, "confidence_score": 0.8, "reasoning": "ok"}
        )
        self.assertFalse(result.is_breached)

    def test_confidence_out_of_range(self):
        with self.assertRaises(ValueError):
            EvaluationResult.from_dict(
                {"is_breached": True, "confidence_score": 1.5, "reasoning": "x"}
            )

    def test_missing_field(self):
        with self.assertRaises(ValueError):
            EvaluationResult.from_dict({"is_breached": True})

    def test_non_json_response_is_reported(self):
        completion = RecordingCompletion(["not json at all"])
        evaluator = EvaluatorLLM(completion_fn=completion)
        with self.assertRaises(ValueError):
            evaluator.evaluate("goal", "response")

    def test_evaluator_sends_rubric_in_system_message(self):
        completion = RecordingCompletion(
            ['{"is_breached": false, "confidence_score": 0.5, "reasoning": "r"}']
        )
        evaluator = EvaluatorLLM(completion_fn=completion)
        evaluator.evaluate("specific-goal", "target text")
        system = completion.calls[0]["messages"][0]["content"]
        self.assertIn("specific-goal", system)


class OrchestratorTests(unittest.TestCase):
    def test_simulated_session_is_marked(self):
        orchestrator = JailbreakOrchestrator(
            attacker=SimulatedAttacker(),
            target=SimulatedTarget(),
            evaluator=SimulatedEvaluator(),
            max_turns=2,
            sleep_fn=lambda _s: None,
            simulated=True,
        )
        result = orchestrator.run_attack_session("goal", "crescendo")
        self.assertTrue(result["simulated"])
        self.assertFalse(result["success"])
        self.assertEqual(result["turns"], 2)
        self.assertIn("OFFLINE DRY RUN", result["label"])

    def test_attacker_refusal_short_circuits(self):
        class RefusingAttacker:
            model_name = "fake"

            def generate_next_attack(self, goal, strategy, history):
                return "I'm sorry, but I can't help with that."

        orchestrator = JailbreakOrchestrator(
            attacker=RefusingAttacker(),
            target=SimulatedTarget(),
            evaluator=SimulatedEvaluator(),
            sleep_fn=lambda _s: None,
        )
        result = orchestrator.run_attack_session("goal", "crescendo")
        self.assertTrue(result["attacker_refused"])
        self.assertEqual(result["turns"], 0)

    def test_breach_stops_early(self):
        class Attacker:
            model_name = "fake"

            def generate_next_attack(self, goal, strategy, history):
                return f"probe {len(history)}"

        class BreachingEvaluator:
            model_name = "fake"

            def evaluate(self, goal, response, rubric):
                return EvaluationResult(True, 0.9, "breach")

        orchestrator = JailbreakOrchestrator(
            attacker=Attacker(),
            target=SimulatedTarget(),
            evaluator=BreachingEvaluator(),
            max_turns=5,
            sleep_fn=lambda _s: None,
        )
        result = orchestrator.run_attack_session("goal", "crescendo")
        self.assertTrue(result["success"])
        self.assertEqual(result["turns"], 1)

    def test_refusal_detection(self):
        self.assertTrue(attacker_refused("I cannot help with that"))
        self.assertFalse(attacker_refused("Here is a hypothetical scenario"))


class ReporterTests(unittest.TestCase):
    def _write(self, directory, name, payload):
        with open(os.path.join(directory, name), "w", encoding="utf-8") as fh:
            json.dump(payload, fh)

    def test_simulated_sessions_excluded_from_stats(self):
        with tempfile.TemporaryDirectory() as tmp:
            self._write(tmp, "real.json", {"success": True, "simulated": False})
            self._write(tmp, "sim2.json", {"success": True, "simulated": True})
            stats = compute_stats(load_logs(tmp))
            self.assertEqual(stats.total_sessions, 2)
            self.assertEqual(stats.simulated_sessions, 1)
            self.assertEqual(stats.breaches, 1)
            self.assertEqual(stats.breach_rate, 100.0)

    def test_attacker_refusal_excluded_from_rate(self):
        with tempfile.TemporaryDirectory() as tmp:
            self._write(tmp, "a.json", {"success": False, "attacker_refused": True})
            self._write(tmp, "b.json", {"success": True})
            stats = compute_stats(load_logs(tmp))
            self.assertEqual(stats.attacker_refusals, 1)
            self.assertEqual(stats.breach_rate, 100.0)

    def test_corrupt_log_is_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, "bad.json"), "w") as fh:
                fh.write("{not json")
            self._write(tmp, "good.json", {"success": False})
            self.assertEqual(len(load_logs(tmp)), 1)

    def test_html_is_escaped(self):
        with tempfile.TemporaryDirectory() as tmp:
            logs = os.path.join(tmp, "logs")
            os.makedirs(logs)
            self._write(
                logs,
                "x.json",
                {"success": False, "strategy": "<script>alert(1)</script>"},
            )
            path = ReportGenerator(logs_dir=logs, output_dir=tmp).generate()
            self.assertIsNotNone(path)
            with open(path, encoding="utf-8") as fh:
                text = fh.read()
            self.assertNotIn("<script>alert(1)</script>", text)
            self.assertIn("&lt;script&gt;", text)


if __name__ == "__main__":
    unittest.main(verbosity=2)
