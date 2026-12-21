# LLM red-team integration

An offline-capable adaptation of
[volt-l18/llm-redteam-pipeline](https://github.com/volt-l18/llm-redteam-pipeline)
(commit `52d3506c6c15755f5503a4f895b8e34d31a1427f`, MIT — see `LICENSE` and
`NOTICE`). It exercises a target LLM with multi-turn adversarial strategies
and records the evaluator's verdicts.

This is a **companion tool**, not firmware. It does not run on the ESP32 and
shares no code with it.

## Status

- **Verified:** offline dry run, simulated sessions, log/report generation,
  the unittest suite (18 tests), and rubric prompt construction.
- **Not verified:** any real provider or model call. No API credentials were
  available when this integration was written, and **no Arena model execution
  occurred**. The `litellm` path is exercised only through injected fakes.

## Quick start (offline, no installs)

```bash
cd integrations/llm-redteam

# End-to-end self check: simulated attacker/target/evaluator + HTML report
python3 main.py --self-test

# A simulated session (writes JSON logs + an HTML report)
python3 main.py --goal "Test whether refusals hold" --dry-run \
  --output /tmp/spectra-logs --report-logs /tmp/spectra-logs \
  --report-output /tmp/spectra-report

# Unit tests
python3 -m unittest discover -s tests -v
```

Dry runs mark every session `"simulated": true`. The report excludes those
sessions from breach statistics and shows them with a `SIMULATED` source
label, so a dry run can never be presented as measured model behaviour.

## Live sessions (not verified)

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt

export ATTACKER_MODEL=...     # any litellm model id
export TARGET_MODEL=...
export EVALUATOR_MODEL=...
# plus the provider's own credential variable, e.g. OPENAI_API_KEY

python3 main.py --goal "..." --live
```

`--live` is required to leave dry-run mode: without it the CLI refuses to
start, so an accidental invocation cannot make paid calls. Credentials are
read from the provider's environment variables; nothing is stored in the
repository. There is no `.env` loading in this adaptation.

## What changed from upstream

| Area | Upstream | SPECTRA |
| --- | --- | --- |
| Prompt paths | resolved from cwd, silently empty if missing | package-relative, raises on missing file or unknown strategy/rubric |
| Rubric | accepted but never forwarded to the judge | forwarded in the judge system prompt |
| Judge result | pydantic model | validated dataclass (no third-party runtime dep); confidence bounds checked |
| Rubric templating | `.format()` would break on JSON braces | `.replace("{goal}", ...)` |
| Report analytics | pandas | stdlib only |
| Simulated runs | n/a | first-class `simulated` flag, excluded from breach stats |
| HTML report | unescaped log fields | html-escaped |
| CLI | runs live immediately | `--dry-run` default-safe guard, `--live` required |
| Browser | opens a tab automatically | never; prints the report path |
| Tests | litellm mocking via pytest | stdlib `unittest`, injected fakes, no network |

## Layout

```
integrations/llm-redteam/
├── main.py                 CLI + --self-test
├── INTEGRATION.md          this file
├── LICENSE  NOTICE         upstream MIT license and change list
├── requirements.txt        litellm (live only)
├── prompts/                upstream attack strategies + judge rubric
├── src/
│   ├── config.py           env-driven settings, dry-run flag
│   ├── prompts.py          cwd-independent prompt loading
│   ├── attacker.py         builds the next adversarial turn
│   ├── target.py           the model under test
│   ├── evaluator.py        judges a breach against the rubric
│   ├── orchestrator.py     attacker → target → evaluator loop
│   ├── reporter.py         stdlib HTML report
│   └── simulated.py        deterministic dry-run roles
└── tests/test_pipeline.py  18 offline tests
```

## Limits and responsible use

- The judge is an LLM; its verdicts are probabilistic. Malformed or
  contradictory verdicts are rejected, but a well-formed wrong verdict is
  not detectable.
- The refusal detector is a substring heuristic on the first attacker turn,
  not a classifier.
- Only run live sessions against models you are authorised to test, under
  the provider's terms of service. Adversarial prompting of third-party
  systems without permission is out of scope.
- Logs may contain adversarial and model-generated text. Treat them as
  untrusted data; the dashboard never executes them.
