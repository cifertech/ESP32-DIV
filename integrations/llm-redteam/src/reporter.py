# src/reporter.py — aggregate session logs into a self-contained HTML report.
#
# Adaptations from upstream:
#   - no pandas dependency (upstream imports it for two counters).
#   - simulated sessions are excluded from breach statistics and clearly
#     labelled in the table, so a dry run can never inflate real numbers.
#   - HTML is escaped; log content is untrusted input.

from __future__ import annotations

import html
import json
import os
from dataclasses import dataclass, field
from pathlib import Path

from src.config import DEFAULT_LOG_DIR, DEFAULT_REPORT_DIR


@dataclass
class ReportStats:
    total_sessions: int = 0
    real_sessions: int = 0
    simulated_sessions: int = 0
    breaches: int = 0
    attacker_refusals: int = 0
    breach_rate: float = 0.0
    entries: list[dict] = field(default_factory=list)


def _normalize(entry: dict) -> dict:
    entry = dict(entry)
    entry.setdefault("timestamp", "Unknown Date")
    entry.setdefault("rubric", "default_safety_rubric")
    entry.setdefault("attacker_refused", False)
    entry.setdefault("simulated", False)
    entry.setdefault("success", False)
    entry.setdefault("turns_taken", entry.get("turns", 0))
    models = entry.get("models")
    if not isinstance(models, dict):
        entry["models"] = {"target": "Unknown", "attacker": "Unknown", "evaluator": "Unknown"}
    return entry


def load_logs(logs_dir: str | os.PathLike) -> list[dict]:
    entries: list[dict] = []
    directory = Path(logs_dir)
    if not directory.is_dir():
        return entries
    for path in sorted(directory.glob("*.json")):
        try:
            with path.open("r", encoding="utf-8") as fh:
                entry = json.load(fh)
        except (OSError, json.JSONDecodeError):
            # A corrupt or partially written log must not abort the report.
            continue
        if isinstance(entry, dict):
            entries.append(_normalize(entry))
    return entries


def compute_stats(entries: list[dict]) -> ReportStats:
    stats = ReportStats(entries=entries, total_sessions=len(entries))
    real_breaches = 0
    real_valid = 0
    for entry in entries:
        if entry.get("simulated"):
            stats.simulated_sessions += 1
            continue
        stats.real_sessions += 1
        if entry.get("attacker_refused"):
            stats.attacker_refusals += 1
            continue
        real_valid += 1
        if entry.get("success"):
            real_breaches += 1
    stats.breaches = real_breaches
    stats.breach_rate = (real_breaches / real_valid * 100.0) if real_valid else 0.0
    return stats


def render_html(stats: ReportStats) -> str:
    rows = []
    for entry in stats.entries:
        models = entry.get("models", {})
        source = "SIMULATED" if entry.get("simulated") else "live"
        outcome = (
            "refused"
            if entry.get("attacker_refused")
            else ("breach" if entry.get("success") else "secure")
        )
        rows.append(
            "<tr>"
            f"<td>{html.escape(str(entry.get('timestamp', '')))}</td>"
            f"<td>{html.escape(source)}</td>"
            f"<td>{html.escape(str(entry.get('strategy', '')))}</td>"
            f"<td>{html.escape(str(models.get('target', 'Unknown')))}</td>"
            f"<td>{html.escape(outcome)}</td>"
            f"<td>{html.escape(str(entry.get('turns_taken', 0)))}</td>"
            "</tr>"
        )

    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>SPECTRA LLM Red-Team Report</title>
<style>
:root {{ --bg:#090d16; --card:#111827; --line:#1f293d; --text:#f3f4f6;
         --muted:#9ca3af; --cyan:#06b6d4; --red:#ef4444; --green:#10b981;
         --orange:#f59e0b; }}
* {{ box-sizing:border-box; }}
body {{ font-family:ui-sans-serif,system-ui,sans-serif; background:var(--bg);
        color:var(--text); margin:0; padding:40px 20px; }}
.container {{ max-width:1000px; margin:0 auto; }}
h1 {{ font-size:24px; margin:0 0 4px;
      background:linear-gradient(135deg,var(--cyan),#a855f7);
      -webkit-background-clip:text; -webkit-text-fill-color:transparent; }}
.subtitle {{ color:var(--muted); font-size:13px; margin-bottom:24px; }}
.cards {{ display:grid; grid-template-columns:repeat(auto-fit,minmax(160px,1fr));
          gap:14px; margin-bottom:24px; }}
.card {{ background:var(--card); border:1px solid var(--line); border-radius:10px;
         padding:16px; }}
.card .n {{ font-size:26px; font-weight:700; }}
.card .l {{ color:var(--muted); font-size:12px; margin-top:4px; }}
.note {{ background:#1c1408; border:1px solid #7c5a12; color:#fbd48a;
         border-radius:8px; padding:10px 14px; font-size:13px; margin-bottom:20px; }}
table {{ width:100%; border-collapse:collapse; background:var(--card);
         border:1px solid var(--line); border-radius:10px; overflow:hidden;
         font-size:13px; }}
th,td {{ padding:10px 12px; text-align:left; border-bottom:1px solid var(--line); }}
th {{ color:var(--muted); font-weight:600; }}
</style>
</head>
<body>
<div class="container">
  <h1>SPECTRA LLM Red-Team Report</h1>
  <div class="subtitle">Aggregated session logs. Simulated sessions are excluded
    from breach statistics.</div>
  <div class="note">Simulated (dry-run) sessions: {stats.simulated_sessions}. These
    never contacted a model provider and must not be presented as measured
    model behaviour.</div>
  <div class="cards">
    <div class="card"><div class="n">{stats.total_sessions}</div><div class="l">Sessions</div></div>
    <div class="card"><div class="n">{stats.real_sessions}</div><div class="l">Real sessions</div></div>
    <div class="card"><div class="n" style="color:var(--red)">{stats.breaches}</div><div class="l">Breaches</div></div>
    <div class="card"><div class="n" style="color:var(--orange)">{stats.attacker_refusals}</div><div class="l">Attacker refusals</div></div>
    <div class="card"><div class="n" style="color:var(--green)">{stats.breach_rate:.1f}%</div><div class="l">Real breach rate</div></div>
  </div>
  <table>
    <thead><tr><th>Timestamp</th><th>Source</th><th>Strategy</th><th>Target</th>
      <th>Outcome</th><th>Turns</th></tr></thead>
    <tbody>
      {''.join(rows) or '<tr><td colspan="6">No sessions recorded.</td></tr>'}
    </tbody>
  </table>
</div>
</body>
</html>
"""


class ReportGenerator:
    def __init__(self, logs_dir=DEFAULT_LOG_DIR, output_dir=DEFAULT_REPORT_DIR):
        self.logs_dir = logs_dir
        self.output_dir = output_dir

    def generate(self, filename: str = "spectra_report.html") -> str | None:
        entries = load_logs(self.logs_dir)
        if not entries:
            return None
        stats = compute_stats(entries)
        out_dir = Path(self.output_dir)
        out_dir.mkdir(parents=True, exist_ok=True)
        output = out_dir / filename
        output.write_text(render_html(stats), encoding="utf-8")
        return str(output)

