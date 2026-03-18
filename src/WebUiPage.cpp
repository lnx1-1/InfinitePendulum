#include "WebUiPage.h"

const char kMainPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Pendulum Assist</title>
  <style>
    :root {
      --bg: #0f1418;
      --panel: rgba(20, 29, 35, 0.84);
      --panel-2: rgba(31, 43, 49, 0.95);
      --line: rgba(124, 162, 178, 0.22);
      --text: #e7f1f4;
      --muted: #8ea8b3;
      --accent: #f0a13a;
      --accent-2: #55d0c8;
      --danger: #ff7474;
      --ok: #7be495;
      --shadow: 0 18px 60px rgba(0, 0, 0, 0.35);
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font-family: "Segoe UI", "Trebuchet MS", sans-serif;
      color: var(--text);
      background:
        radial-gradient(circle at top left, rgba(240,161,58,0.22), transparent 28%),
        radial-gradient(circle at top right, rgba(85,208,200,0.14), transparent 24%),
        linear-gradient(160deg, #0a0d10 0%, #131b20 40%, #0f1418 100%);
      min-height: 100vh;
    }
    .shell {
      max-width: 1200px;
      margin: 0 auto;
      padding: 24px 16px 48px;
    }
    .hero {
      display: grid;
      gap: 12px;
      margin-bottom: 18px;
    }
    h1 {
      margin: 0;
      font-size: clamp(28px, 4vw, 42px);
      letter-spacing: 0.04em;
      text-transform: uppercase;
    }
    .subtitle {
      color: var(--muted);
      max-width: 70ch;
      line-height: 1.45;
    }
    .grid {
      display: grid;
      gap: 16px;
      grid-template-columns: repeat(12, 1fr);
    }
    .card {
      grid-column: span 12;
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 18px;
      box-shadow: var(--shadow);
      backdrop-filter: blur(10px);
      overflow: hidden;
    }
    .card header {
      padding: 16px 18px 12px;
      border-bottom: 1px solid var(--line);
      background: linear-gradient(180deg, rgba(255,255,255,0.04), transparent);
    }
    .card h2 {
      margin: 0;
      font-size: 14px;
      letter-spacing: 0.16em;
      text-transform: uppercase;
      color: var(--muted);
    }
    .content {
      padding: 16px 18px 18px;
    }
    .metrics {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(150px, 1fr));
      gap: 12px;
    }
    .metric {
      padding: 14px;
      background: var(--panel-2);
      border-radius: 14px;
      border: 1px solid rgba(255,255,255,0.05);
    }
    .metric .label {
      display: block;
      font-size: 12px;
      color: var(--muted);
      margin-bottom: 6px;
      text-transform: uppercase;
      letter-spacing: 0.08em;
    }
    .metric .value {
      font-size: 24px;
      font-weight: 700;
    }
    .status-row {
      display: flex;
      flex-wrap: wrap;
      gap: 10px;
      margin-bottom: 14px;
    }
    .pill {
      padding: 9px 14px;
      border-radius: 999px;
      border: 1px solid var(--line);
      background: rgba(255,255,255,0.03);
      color: var(--text);
      font-size: 13px;
      letter-spacing: 0.04em;
    }
    .ok { color: var(--ok); border-color: rgba(123,228,149,0.4); }
    .warn { color: var(--accent); border-color: rgba(240,161,58,0.4); }
    .bad { color: var(--danger); border-color: rgba(255,116,116,0.4); }
    .actions {
      display: flex;
      flex-wrap: wrap;
      gap: 10px;
    }
    button {
      border: 0;
      border-radius: 12px;
      padding: 12px 16px;
      font: inherit;
      font-weight: 700;
      color: #0f1418;
      cursor: pointer;
      background: linear-gradient(135deg, var(--accent), #ffcb7c);
    }
    button.secondary {
      background: linear-gradient(135deg, var(--accent-2), #8ce9dd);
    }
    button.ghost {
      background: rgba(255,255,255,0.08);
      color: var(--text);
      border: 1px solid var(--line);
    }
    .two {
      display: grid;
      gap: 12px;
      grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));
    }
    label {
      display: grid;
      gap: 6px;
      color: var(--muted);
      font-size: 13px;
    }
    input, select {
      width: 100%;
      border-radius: 10px;
      border: 1px solid var(--line);
      background: rgba(255,255,255,0.05);
      color: var(--text);
      padding: 10px 12px;
      font: inherit;
    }
    .log {
      min-height: 280px;
      max-height: 420px;
      overflow: auto;
      padding: 14px;
      border-radius: 14px;
      background: #091015;
      border: 1px solid rgba(255,255,255,0.05);
      font-family: "Consolas", "SFMono-Regular", monospace;
      font-size: 12px;
      line-height: 1.5;
      white-space: pre-wrap;
    }
    .note {
      margin-top: 10px;
      color: var(--muted);
      font-size: 12px;
    }
    @media (min-width: 900px) {
      .span-7 { grid-column: span 7; }
      .span-5 { grid-column: span 5; }
      .span-8 { grid-column: span 8; }
      .span-4 { grid-column: span 4; }
    }
  </style>
</head>
<body>
  <div class="shell">
    <section class="hero">
      <h1>Pendulum Assist Controller</h1>
      <div class="subtitle">ESP32 monitor for homing, swing lock, phase estimation and timed full-revolution assist. Reachable through the controller network interface and its own Wi-Fi access point.</div>
    </section>

    <div class="grid">
      <section class="card span-7">
        <header><h2>Live State</h2></header>
        <div class="content">
          <div class="status-row" id="statusRow"></div>
          <div class="metrics" id="metrics"></div>
          <div class="note" id="networkNote"></div>
        </div>
      </section>

      <section class="card span-5">
        <header><h2>Commands</h2></header>
        <div class="content">
          <div class="actions">
            <button onclick="sendCommand('home')">Home</button>
            <button class="secondary" onclick="sendCommand('assist')">Force Assist</button>
            <button class="ghost" onclick="sendCommand('stop')">Stop Motion</button>
          </div>
          <div class="note" id="lastEventLine"></div>
          <div class="note" id="faultLine"></div>
        </div>
      </section>

      <section class="card span-8">
        <header><h2>Tuning</h2></header>
        <div class="content">
          <form id="cfgForm" class="two">
            <label>Assist Direction
              <select name="assistDirection">
                <option value="1">Forward</option>
                <option value="-1">Reverse</option>
              </select>
            </label>
            <label>Home Search Direction
              <select name="homeSearchDirection">
                <option value="-1">Reverse</option>
                <option value="1">Forward</option>
              </select>
            </label>
            <label>Assist Phase
              <select name="assistPhaseInverted">
                <option value="false">Normal</option>
                <option value="true">Inverted</option>
              </select>
            </label>
            <label>Pendulum Capture
              <select name="pendulumCaptureEdges">
                <option value="false">Pulse Center</option>
                <option value="true">Wide Pulse Edges</option>
              </select>
            </label>
            <label>Pendulum Sensor Polarity
              <select name="pendulumSensorActiveLow">
                <option value="true">Active Low</option>
                <option value="false">Active High</option>
              </select>
            </label>
            <label>Home Sensor Polarity
              <select name="homeSensorActiveLow">
                <option value="true">Active Low</option>
                <option value="false">Active High</option>
              </select>
            </label>
            <label>Auto Assist
              <select name="autoAssistEnabled">
                <option value="true">Enabled</option>
                <option value="false">Disabled</option>
              </select>
            </label>
            <label>Debounce (us)<input type="number" name="pendulumDebounceUs"></label>
            <label>Lock Cycles<input type="number" name="swingLockCycles"></label>
            <label>Period Min (ms)<input type="number" name="swingPeriodMinMs"></label>
            <label>Period Max (ms)<input type="number" name="swingPeriodMaxMs"></label>
            <label>Weak Window (ms)<input type="number" name="weakWindowMs"></label>
            <label>Missed Pulse Slack (ms)<input type="number" name="missedPulseSlackMs"></label>
            <label>Tracking Loss Reset (ms)<input type="number" name="trackingLossResetMs"></label>
            <label>Schedule Guard (ms)<input type="number" name="scheduleGuardMs"></label>
            <label>Assist Accel (steps/s²)<input type="number" name="assistAcceleration"></label>
            <label>Assist Max Speed (steps/s)<input type="number" name="assistMaxSpeed"></label>
            <label>Home Speed (steps/s)<input type="number" name="homingSpeed"></label>
            <label>Home Creep (steps/s)<input type="number" name="homingCreepSpeed"></label>
            <label>Home Accel (steps/s²)<input type="number" name="homingAcceleration"></label>
            <label>Home Backoff (steps)<input type="number" name="homingBackoffSteps"></label>
            <label>Home Chunk (steps)<input type="number" name="homingChunkSteps"></label>
            <label>Home Search Limit (steps)<input type="number" name="homingSearchLimitSteps"></label>
          </form>
          <div class="actions" style="margin-top: 14px;">
            <button onclick="saveConfig()">Save Configuration</button>
          </div>
        </div>
      </section>

      <section class="card span-4">
        <header><h2>Debug Log</h2></header>
        <div class="content">
          <div class="log" id="logBox"></div>
        </div>
      </section>
    </div>
  </div>

  <script>
    const metricsEl = document.getElementById('metrics');
    const statusRow = document.getElementById('statusRow');
    const networkNote = document.getElementById('networkNote');
    const lastEventLine = document.getElementById('lastEventLine');
    const faultLine = document.getElementById('faultLine');
    const logBox = document.getElementById('logBox');
    const cfgForm = document.getElementById('cfgForm');
    let lastLogId = 0;

    function metric(label, value) {
      return `<div class="metric"><span class="label">${label}</span><span class="value">${value}</span></div>`;
    }

    function pill(text, cls='') {
      return `<div class="pill ${cls}">${text}</div>`;
    }

    async function fetchJson(url, options) {
      const res = await fetch(url, options);
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      return res.json();
    }

    async function refreshState() {
      const data = await fetchJson('/api/state');
      statusRow.innerHTML = [
        pill(`State: ${data.state}`, data.state === 'fault' ? 'bad' : (data.assistActive ? 'warn' : 'ok')),
        pill(`Tracking: ${data.trackingLocked ? 'LOCKED' : 'SEARCHING'}`, data.trackingLocked ? 'ok' : 'warn'),
        pill(`Assist: ${data.assistActive ? 'RUNNING' : (data.assistScheduled ? 'SCHEDULED' : 'IDLE')}`, data.assistActive || data.assistScheduled ? 'warn' : ''),
        pill(`ETH: ${data.ethConnected ? 'UP' : 'DOWN'}`, data.ethConnected ? 'ok' : 'bad'),
        pill(`AP: ${data.wifiApReady ? 'UP' : 'DOWN'}`, data.wifiApReady ? 'ok' : 'bad'),
        pill(`Pendulum: ${data.pendulumActive ? 'ACTIVE' : 'CLEAR'}`),
        pill(`Home: ${data.homeActive ? 'ACTIVE' : 'CLEAR'}`)
      ].join('');

      metricsEl.innerHTML = [
        metric('Period', `${data.estimatedPeriodMs} ms`),
        metric('Left Window', `${data.estimatedWindowMs} ms`),
        metric('Stable Cycles', data.stableCycles),
        metric('Motor Pos', data.motorPosition),
        metric('Pulses', data.pulseCount),
        metric('Assists', data.assistCount),
        metric('Homes', data.homeCount),
        metric('Last Move', `${data.lastMoveSteps} @ ${data.lastMoveSpeed}`)
      ].join('');

      networkNote.textContent = `Ethernet IP: ${data.ethIp || '-'} | AP IP: ${data.apIp || '-'} | Next bottom-left target: ${data.nextBottomLeftMs || 0} ms`;
      lastEventLine.textContent = `Last event: ${data.lastEvent || '-'}`;
      faultLine.textContent = data.lastFault ? `Fault: ${data.lastFault}` : 'Fault: none';
      faultLine.style.color = data.lastFault ? 'var(--danger)' : 'var(--muted)';
    }

    async function refreshConfig() {
      const cfg = await fetchJson('/api/config');
      for (const [key, value] of Object.entries(cfg)) {
        const el = cfgForm.elements.namedItem(key);
        if (el) el.value = String(value);
      }
    }

    async function refreshLogs() {
      const data = await fetchJson(`/api/logs?since=${lastLogId}`);
      if (data.items.length) {
        for (const item of data.items) {
          logBox.textContent += item.line + '\n';
        }
        logBox.scrollTop = logBox.scrollHeight;
      }
      lastLogId = data.latest;
    }

    async function sendCommand(command) {
      await fetchJson('/api/command', {
        method: 'POST',
        headers: {'Content-Type': 'application/x-www-form-urlencoded'},
        body: new URLSearchParams({command})
      });
      await refreshState();
    }

    async function saveConfig() {
      const body = new URLSearchParams(new FormData(cfgForm));
      await fetchJson('/api/config', {
        method: 'POST',
        headers: {'Content-Type': 'application/x-www-form-urlencoded'},
        body
      });
      await refreshConfig();
      await refreshState();
    }

    async function tick() {
      try {
        await refreshState();
      } catch (err) {
        console.error(err);
      }
    }

    async function boot() {
      await refreshConfig();
      await refreshState();
      await refreshLogs();
      setInterval(tick, 250);
      setInterval(refreshLogs, 1000);
    }

    boot();
  </script>
</body>
</html>
)HTML";
