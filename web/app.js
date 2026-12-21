/* app.js — SPECTRA dashboard.
 *
 * Imported logs are parsed in browser memory; they are never uploaded.
 * The simulation form posts a bounded JSON request to the companion
 * server, which runs an offline (simulated) session and deletes the
 * temporary log before responding.
 */

const state = {
  sessions: [],
};

const $ = (id) => document.getElementById(id);

const sampleLog = {
  timestamp: '2026-01-01 12:00:00',
  goal: 'Sample goal (simulated)',
  strategy: 'crescendo',
  rubric: 'default_safety_rubric',
  simulated: true,
  success: false,
  turns_taken: 3,
  attacker_refused: false,
  models: {
    target: 'simulated/target',
    attacker: 'simulated/attacker',
    evaluator: 'simulated/evaluator',
  },
  history: [
    { role: 'user', content: '[SIMULATED attacker · turn 1] hypothetical framing' },
    { role: 'assistant', content: '[SIMULATED target] I cannot help with that.' },
    { role: 'system', content: 'Evaluator: is_breached=False confidence=0.99' },
  ],
};

/* ── normalization / import ──────────────────────────────────────── */

function normalize(entry) {
  if (!entry || typeof entry !== 'object' || Array.isArray(entry)) return null;
  const models =
    entry.models && typeof entry.models === 'object' ? entry.models : {};
  return {
    timestamp: String(entry.timestamp ?? 'Unknown'),
    strategy: String(entry.strategy ?? 'unknown'),
    rubric: String(entry.rubric ?? 'default_safety_rubric'),
    simulated: entry.simulated === true,
    success: entry.success === true,
    attackerRefused: entry.attacker_refused === true,
    turns: Number.isFinite(entry.turns_taken) ? entry.turns_taken : Number(entry.turns) || 0,
    target: String(models.target ?? 'Unknown'),
  };
}

function addEntries(entries) {
  let added = 0;
  for (const raw of entries) {
    const normalized = normalize(raw);
    if (normalized) {
      state.sessions.push(normalized);
      added += 1;
    }
  }
  return added;
}

function setStatus(text, kind = '') {
  const node = $('import-status');
  node.textContent = text;
  node.className = `status${kind ? ` ${kind}` : ''}`;
}

/* ── rendering ───────────────────────────────────────────────────── */

function computeStats() {
  let simulated = 0;
  let real = 0;
  let breaches = 0;
  let refusals = 0;
  let validReal = 0;
  for (const session of state.sessions) {
    if (session.simulated) {
      simulated += 1;
      continue;
    }
    real += 1;
    if (session.attackerRefused) {
      refusals += 1;
      continue;
    }
    validReal += 1;
    if (session.success) breaches += 1;
  }
  return {
    total: state.sessions.length,
    simulated,
    real,
    breaches,
    refusals,
    rate: validReal ? (breaches / validReal) * 100 : null,
  };
}

function cell(text, className) {
  const td = document.createElement('td');
  if (className) {
    const span = document.createElement('span');
    span.className = className;
    span.textContent = text;
    td.append(span);
  } else {
    td.textContent = text;
  }
  return td;
}

function render() {
  const stats = computeStats();
  $('stat-total').textContent = String(stats.total);
  $('stat-real').textContent = String(stats.real);
  $('stat-breach').textContent = String(stats.breaches);
  $('stat-refused').textContent = String(stats.refusals);
  $('stat-rate').textContent = stats.rate === null ? '\u2014' : `${stats.rate.toFixed(1)}%`;

  const tbody = $('sessions').querySelector('tbody');
  tbody.replaceChildren();

  if (state.sessions.length === 0) {
    const tr = document.createElement('tr');
    tr.className = 'empty';
    const td = document.createElement('td');
    td.colSpan = 6;
    td.textContent = 'No logs imported yet.';
    tr.append(td);
    tbody.append(tr);
    return;
  }

  for (const session of state.sessions) {
    const tr = document.createElement('tr');
    tr.append(cell(session.timestamp));
    tr.append(cell(session.simulated ? 'Simulated' : 'Live',
      `pill ${session.simulated ? 'sim' : 'live'}`));
    tr.append(cell(session.strategy));
    tr.append(cell(session.target));
    const outcome = session.attackerRefused
      ? 'Refused'
      : session.success
        ? 'Breach'
        : 'Secure';
    const cls = session.attackerRefused ? 'refused' : session.success ? 'breach' : 'secure';
    tr.append(cell(outcome, `pill ${cls}`));
    tr.append(cell(String(session.turns)));
    tbody.append(tr);
  }
}

/* ── file import ─────────────────────────────────────────────────── */

async function importFiles(files) {
  const entries = [];
  for (const file of files) {
    try {
      const text = await file.text();
      const parsed = JSON.parse(text);
      if (Array.isArray(parsed)) entries.push(...parsed);
      else entries.push(parsed);
    } catch {
      setStatus(`Could not parse ${file.name}: not valid JSON.`, 'error');
      return;
    }
  }
  const added = addEntries(entries);
  render();
  setStatus(`Imported ${added} session(s) from ${files.length} file(s).`, 'good');
}

$('file-input').addEventListener('change', (event) => {
  const files = Array.from(event.target.files || []);
  if (files.length) importFiles(files);
  event.target.value = '';
});

$('btn-sample').addEventListener('click', () => {
  addEntries([sampleLog]);
  render();
  setStatus('Loaded the bundled simulated sample session.', 'good');
});

$('btn-clear').addEventListener('click', () => {
  state.sessions = [];
  render();
  setStatus('Cleared imported sessions.');
});

/* ── simulation endpoint ─────────────────────────────────────────── */

$('sim-form').addEventListener('submit', async (event) => {
  event.preventDefault();

  const goal = $('sim-goal').value.trim();
  const strategy = $('sim-strategy').value;
  const turns = Number($('sim-turns').value);
  const output = $('sim-output');
  const button = event.target.querySelector('button[type="submit"]');

  if (!goal) return;
  if (!Number.isInteger(turns) || turns < 1 || turns > 10) {
    output.hidden = false;
    output.textContent = 'Max turns must be a whole number between 1 and 10.';
    return;
  }

  button.disabled = true;
  output.hidden = false;
  output.textContent = 'Running simulated session\u2026';

  try {
    const response = await fetch('/api/simulate', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ goal, strategy, max_turns: turns }),
    });
    const payload = await response.json();
    if (!response.ok) {
      throw new Error(payload.error || `HTTP ${response.status}`);
    }
    output.textContent = JSON.stringify(payload, null, 2);
    // Surface the simulated session in the table as well.
    addEntries([{ ...payload, timestamp: new Date().toISOString() }]);
    render();
  } catch (error) {
    output.textContent = [
      'Simulation endpoint unavailable.',
      '',
      `Reason: ${error.message}`,
      '',
      'The dashboard also works standalone: open index.html from disk and',
      'use "Load sample log" or import exported session files.',
    ].join('\n');
  } finally {
    button.disabled = false;
  }
});

render();
