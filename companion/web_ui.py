"""Local HTTP dashboard and JSON API for ESP-Companion (stdlib only)."""
import json
import threading
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from serial.tools import list_ports

HTML_PAGE = r"""<!doctype html>
<html lang="en" data-theme="warm">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP-Companion</title>
<style>
  :root, html[data-theme="warm"] {
    --bg: #efece6;
    --surface: #faf8f4;
    --surface2: #f2efe9;
    --border: #dcd6cb;
    --border-strong: #c4bcb0;
    --text: #1c1917;
    --dim: #736b62;
    --accent: #e0531f;
    --accent-hover: #c54415;
    --accent-fg: #ffffff;
    --active-bg: #fceae3;
    --active-fg: #b83b0f;
    --ok: #15803d;
    --warn: #b45309;
    --warn-bg: #fef3c7;
    --warn-fg: #78350f;
    --err: #b91c1c;
    --log-bg: #1c1917;
    --log-fg: #e7e5e4;
    --radius: 6px;
    --radius-sm: 5px;
    --shadow: 0 1px 0 rgba(28, 25, 23, 0.06);
    --font-ui: system-ui, -apple-system, "Segoe UI", sans-serif;
    --font-num: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
    --font-mono: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  }

  html[data-theme="cold"] {
    --bg: #0f0e17;
    --surface: #171624;
    --surface2: #11101b;
    --border: #2a273f;
    --border-strong: #3e3a5c;
    --text: #eceaf6;
    --dim: #9590b0;
    --accent: #9d6bff;
    --accent-hover: #b28aff;
    --accent-fg: #ffffff;
    --active-bg: #261e42;
    --active-fg: #c7a6ff;
    --ok: #4ade80;
    --warn: #facc15;
    --warn-bg: #3b3012;
    --warn-fg: #fde68a;
    --err: #f87171;
    --log-bg: #09080f;
    --log-fg: #e2e0f0;
    --radius: 6px;
    --radius-sm: 5px;
    --shadow: 0 1px 0 rgba(0, 0, 0, 0.3);
  }

  * { box-sizing: border-box; }
  html, body { height: 100%; }
  body {
    margin: 0;
    font: 14px/1.4 var(--font-ui);
    background: var(--bg);
    color: var(--text);
    display: flex;
    flex-direction: column;
    overflow: hidden;
  }
  header {
    flex-shrink: 0;
    background: var(--surface);
    border-bottom: 1px solid var(--border);
    padding: 10px 22px;
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 14px;
    flex-wrap: wrap;
  }
  h1 { margin: 0; font-size: 18px; font-weight: 700; letter-spacing: -0.2px; }
  .badges { display: flex; flex-wrap: wrap; gap: 8px; }
  .badge {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    padding: 4px 10px;
    border-radius: 999px;
    background: var(--surface2);
    border: 1px solid var(--border);
    font-size: 12px;
    color: var(--dim);
    font-weight: 500;
  }
  .dot { width: 8px; height: 8px; border-radius: 50%; background: var(--border-strong); }
  .dot.ok { background: var(--ok); }
  .dot.warn { background: var(--warn); }
  .dot.err { background: var(--err); }

  .header-actions { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
  .toast { font-size: 12px; font-weight: 600; color: var(--ok); }
  .theme-select {
    width: auto;
    padding: 6px 10px;
    font-size: 13px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--surface);
    color: var(--text);
    cursor: pointer;
  }

  /* 50/50 split workspace */
  .workspace {
    flex: 1;
    min-height: 0;
    padding: 14px 22px 16px;
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 14px;
    overflow: hidden;
  }
  .col {
    min-width: 0;
    min-height: 0;
    display: flex;
    flex-direction: column;
    gap: 12px;
  }
  .col-right {
    overflow-y: auto;
  }

  .card {
    flex-shrink: 0;
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 14px 16px;
    box-shadow: var(--shadow);
  }
  .card-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
    margin-bottom: 12px;
    flex-wrap: wrap;
  }
  .head-left {
    display: flex;
    align-items: center;
    gap: 10px;
    min-width: 0;
  }
  .head-right {
    display: flex;
    align-items: center;
    gap: 10px;
  }
  .card h2 {
    margin: 0;
    font-size: 12px;
    font-weight: 700;
    text-transform: uppercase;
    letter-spacing: 0.7px;
    color: var(--dim);
  }

  .card-body { transition: opacity 0.15s; }
  .card-body.is-disabled { opacity: 0.45; }

  /* Bottom-right controls card filling remaining space */
  .controls-card {
    flex: 1;
    min-height: 112px;
    display: flex;
    flex-direction: column;
  }
  .controls-grid {
    flex: 1;
    min-height: 0;
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 12px;
  }
  .controls-grid button {
    width: 100%;
    height: 100%;
    min-height: 58px;
    padding: 14px 16px;
    font-size: 15px;
    font-weight: 600;
    display: flex;
    align-items: center;
    justify-content: center;
    text-align: center;
  }

  /* Pill toggle switch for app headers */
  .switch {
    position: relative;
    display: inline-flex;
    align-items: center;
    gap: 7px;
    cursor: pointer;
    user-select: none;
    font-size: 12.5px;
    font-weight: 500;
    color: var(--text);
  }
  .switch input {
    position: absolute;
    opacity: 0;
    width: 0;
    height: 0;
  }
  .slider {
    width: 34px;
    height: 19px;
    border-radius: 999px;
    background: var(--border-strong);
    position: relative;
    transition: background 0.15s;
    flex-shrink: 0;
  }
  .slider::after {
    content: "";
    position: absolute;
    top: 2px;
    left: 2px;
    width: 15px;
    height: 15px;
    border-radius: 50%;
    background: #ffffff;
    box-shadow: 0 1px 2px rgba(0, 0, 0, 0.25);
    transition: transform 0.15s;
  }
  .switch input:checked + .slider {
    background: var(--accent);
  }
  .switch input:checked + .slider::after {
    transform: translateX(15px);
  }
  .switch input:focus-visible + .slider {
    outline: 2px solid var(--accent);
    outline-offset: 2px;
  }

  /* Collapsible logs card on left half (expanded by default) */
  .logs-card {
    display: flex;
    flex-direction: column;
  }
  .logs-card .card-head { margin-bottom: 0; }
  .logs-card .logs-body { display: none; }
  .logs-card .logs-clear { display: none; }
  .logs-card.open {
    flex: 1;
    min-height: 0;
  }
  .logs-card.open .card-head { margin-bottom: 10px; }
  .logs-card.open .logs-body {
    display: flex;
    flex: 1;
    min-height: 0;
  }
  .logs-card.open .logs-clear { display: inline-block; }

  pre#logs {
    flex: 1;
    min-height: 0;
    margin: 0;
    background: var(--log-bg);
    border: 1px solid var(--border);
    border-radius: var(--radius-sm);
    padding: 10px 12px;
    overflow: auto;
    font: 12px/1.45 var(--font-mono);
    color: var(--log-fg);
    white-space: pre-wrap;
    word-break: break-word;
  }

  .metrics-grid {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 10px;
  }
  .metric {
    background: var(--surface2);
    border: 1px solid var(--border);
    border-radius: var(--radius-sm);
    padding: 10px 12px;
    min-width: 0;
  }
  .metric .k {
    font-size: 11px;
    font-weight: 700;
    color: var(--dim);
    text-transform: uppercase;
    letter-spacing: 0.5px;
  }
  .metric .v {
    font-family: var(--font-num);
    font-size: 20px;
    font-weight: 700;
    letter-spacing: -0.3px;
    margin: 2px 0;
    color: var(--text);
  }
  .metric .meta {
    font-size: 14px;
    font-weight: 600;
    margin: 5px 0 3px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .metric .sub {
    font-size: 12px;
    color: var(--dim);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .row { display: flex; align-items: flex-end; gap: 10px; flex-wrap: wrap; margin-bottom: 10px; }
  .row:last-child { margin-bottom: 0; }
  .checks-col { display: flex; flex-direction: column; gap: 8px; margin-top: 10px; }
  .field { flex: 1; min-width: 140px; }
  .field.narrow { flex: 0 1 130px; min-width: 100px; }
  .field label {
    display: block;
    font-size: 12px;
    font-weight: 500;
    color: var(--dim);
    margin-bottom: 4px;
  }
  .input-group { display: flex; gap: 6px; }
  input[type=text], input[type=password], input[type=number], select:not(.theme-select) {
    width: 100%;
    padding: 7px 10px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--surface);
    color: var(--text);
    font: inherit;
    transition: border-color 0.15s, box-shadow 0.15s;
  }
  input:focus, select:focus {
    outline: none;
    border-color: var(--accent);
    box-shadow: 0 0 0 3px rgba(224, 83, 31, 0.15);
  }

  .check {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    cursor: pointer;
    user-select: none;
    font-size: 13.5px;
  }
  .check input { width: 16px; height: 16px; accent-color: var(--accent); cursor: pointer; }

  button {
    padding: 7px 13px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--surface);
    color: var(--text);
    font: inherit;
    font-size: 13px;
    font-weight: 500;
    cursor: pointer;
    transition: background 0.12s, border-color 0.12s;
  }
  button:hover { background: var(--surface2); }
  button.primary {
    background: var(--accent);
    color: var(--accent-fg);
    border-color: var(--accent);
    font-weight: 600;
  }
  button.primary:hover { background: var(--accent-hover); border-color: var(--accent-hover); }
  button.active {
    background: var(--active-bg);
    border-color: var(--accent);
    color: var(--active-fg);
    font-weight: 600;
  }
  button.warn {
    background: var(--warn-bg);
    border-color: var(--warn);
    color: var(--warn-fg);
    font-weight: 600;
  }
  button.small { padding: 4px 9px; font-size: 12px; }

  .dim { color: var(--dim); font-size: 12px; }
  code {
    background: var(--surface2);
    border: 1px solid var(--border);
    border-radius: 4px;
    padding: 1px 5px;
    font-size: 12px;
    font-family: var(--font-mono);
  }

  @media (max-width: 960px) {
    html, body { height: auto; }
    body { overflow: auto; }
    .workspace { grid-template-columns: 1fr; overflow: visible; padding: 12px 14px; }
    .col-right { overflow: visible; }
    .logs-card.open pre#logs { height: 240px; flex: none; }
    .controls-card { flex: none; }
  }
  @media (max-width: 560px) {
    header { padding: 10px 14px; }
    .metrics-grid, .controls-grid { grid-template-columns: 1fr; }
  }
  #btn-restart {
    padding: 8px 18px;
    font-size: 14px;
    font-weight: 600;
  }
  button.restart-pending {
    background: #d97706 !important;
    border-color: #f59e0b !important;
    color: #fff !important;
  }
  button.restart-pending:hover {
    background: #b45309 !important;
  }
  .tray-badge {
    cursor: pointer;
    user-select: none;
    gap: 7px;
  }
  .tray-badge input {
    position: absolute;
    opacity: 0;
    width: 0;
    height: 0;
  }
  .tray-pill {
    position: relative;
    display: inline-block;
    width: 28px;
    height: 16px;
    border-radius: 999px;
    background: rgba(128, 128, 128, 0.35);
    transition: background 0.15s ease;
  }
  .tray-pill::after {
    content: '';
    position: absolute;
    top: 2px;
    left: 2px;
    width: 12px;
    height: 12px;
    border-radius: 50%;
    background: #fff;
    box-shadow: 0 1px 2px rgba(0, 0, 0, 0.25);
    transition: transform 0.15s ease;
  }
  .tray-badge input:checked + .tray-pill {
    background: var(--accent, #c84b1c);
  }
  .tray-badge input:checked + .tray-pill::after {
    transform: translateX(12px);
  }
  #logs {
    display: block;
    width: 100%;
    max-width: 100%;
    align-self: stretch;
    box-sizing: border-box;
  }
</style>
</head>
<body>
<header>
  <div class="brand">
    <h1>ESP-Companion</h1>
    <div class="badges">
      <span class="badge"><span id="d-esp" class="dot"></span><span id="t-esp">ESP32: ...</span></span>
      <span class="badge"><span id="d-dc" class="dot"></span><span id="t-dc">Discord: ...</span></span>
      <span class="badge"><span id="d-osu" class="dot"></span><span id="t-osu">osu!: ...</span></span>
      <label class="badge tray-badge" title="Show system tray icon (restart to apply)"><span>Tray</span><input id="tray_enabled" type="checkbox" onchange="updateRestartBtn()"><span class="tray-pill"></span></label>
    </div>
  </div>
  <div class="header-actions">
    <button id="btn-restart" onclick="restartService()" title="Restart Companion Service">Restart</button>
  </div>
</header>

<div class="workspace">
  <div class="col col-left">
    <section id="logs-card" class="card logs-card open">
      <div class="card-head">
        <h2>Live Logs</h2>
        <div class="head-right">
          <button class="small logs-clear" onclick="doAction('clear_logs')">Clear</button>
        </div>
      </div>
      <div class="logs-body">
        <pre id="logs">Loading...</pre>
      </div>
    </section>

    <section class="card">
      <div class="card-head">
        <h2>Serial &amp; General</h2>
      </div>
      <div class="row">
        <div class="field">
          <label for="serial_port">Serial Port</label>
          <div class="input-group">
            <select id="serial_port"></select>
            <button type="button" onclick="loadPorts()" title="Refresh ports">↻</button>
          </div>
        </div>
      </div>
      <div class="row">
        <div class="field narrow">
          <label for="stats_interval">Stats Interval (sec)</label>
          <input id="stats_interval" type="number" min="0.5" max="5" step="0.1">
        </div>
        <div class="field">
          <label for="gpu_backend">GPU Backend</label>
          <select id="gpu_backend">
            <option value="auto">Auto</option>
            <option value="nvidia">NVIDIA (nvidia-smi)</option>
            <option value="amd">AMD (sysfs)</option>
            <option value="intel">Intel (sysfs)</option>
            <option value="none">Disabled</option>
          </select>
        </div>
      </div>
      <div style="margin-top:10px;">
        <label for="ui-theme">UI Design</label>
        <select id="ui-theme" onchange="applyTheme(this.value)">
          <option value="warm">Warm</option>
          <option value="cold">Cold</option>
        </select>
      </div>
      <div class="checks-col">
        <label class="check"><input id="art_enabled" type="checkbox"> Stream RGB565 cover art</label>
        <label class="check"><input id="auto_pause_flash" type="checkbox"> Auto-pause when esptool / arduino-cli runs</label>
      </div>
    </section>
  </div>

  <div class="col col-right">
    <section class="card">
      <div class="card-head">
        <h2>Live Telemetry</h2>
        <button class="small" onclick="doAction('resend_art')">Resend Cover Art</button>
      </div>
      <div class="metrics-grid">
        <div class="metric">
          <div class="k">CPU</div>
          <div class="v" id="s-cpu">--%</div>
          <div class="sub" id="s-ctemp">-- °C</div>
        </div>
        <div class="metric">
          <div class="k" id="s-gvendor">GPU</div>
          <div class="v" id="s-gpu">--%</div>
          <div class="sub" id="s-gdetail">--</div>
        </div>
        <div class="metric">
          <div class="k">Memory &amp; Disk</div>
          <div class="v" id="s-ram">--</div>
          <div class="sub" id="s-disk">Disk --</div>
        </div>
        <div class="metric">
          <div class="k">Media</div>
          <div class="meta" id="s-media">Idle</div>
          <div class="sub" id="s-artist"></div>
        </div>
      </div>
    </section>

    <section class="card">
      <div class="card-head">
        <div class="head-left">
          <label class="switch" title="Enable Discord voice integration">
            <input id="discord_enabled" type="checkbox" onchange="syncCardStates()">
            <span class="slider"></span>
          </label>
          <h2>Discord RPC</h2>
        </div>
        <div class="head-right">
          <button class="small" onclick="doAction('reconnect_discord')">Reconnect</button>
        </div>
      </div>
      <div id="dc-body" class="card-body">
        <div class="row">
          <div class="field">
            <label for="discord_client_id">Application Client ID</label>
            <input id="discord_client_id" type="text" placeholder="Discord Developer Portal Client ID">
          </div>
          <div class="field">
            <label for="discord_client_secret">Client Secret <span id="secret-hint" class="dim"></span></label>
            <input id="discord_client_secret" type="password" placeholder="Leave blank to keep saved secret">
          </div>
        </div>
        <div class="dim" style="margin-top:8px">Redirect URI in Discord Portal must include <code>http://127.0.0.1</code>.</div>
      </div>
    </section>

    <section class="card">
      <div class="card-head">
        <div class="head-left">
          <label class="switch" title="Enable tosu bridge">
            <input id="osu_enabled" type="checkbox" onchange="syncCardStates()">
            <span class="slider"></span>
          </label>
          <h2>osu! Companion (tosu)</h2>
          <span class="dim" id="osu-detail">Waiting for tosu...</span>
        </div>
        <div class="head-right">
          <label class="switch" title="Auto-switch ESP32 to osu! while playing">
            <input id="osu_auto_switch" type="checkbox">
            <span class="slider"></span>
            <span>Auto-switch</span>
          </label>
        </div>
      </div>
      <div id="osu-body" class="card-body">
        <div class="row">
          <div class="field">
            <label for="osu_host">tosu Host</label>
            <input id="osu_host" type="text">
          </div>
          <div class="field narrow">
            <label for="osu_port">Port</label>
            <input id="osu_port" type="number" min="1" max="65535">
          </div>
        </div>
      </div>
    </section>

    <section class="card controls-card">
      <div class="card-head">
        <h2>Controls</h2>
        <span class="toast" id="toast"></span>
      </div>
      <div class="controls-grid">
        <button id="btn-sleep" onclick="toggleSleep()">Sleep</button>
        <button id="btn-pause" onclick="togglePause()">Pause for Flashing</button>
        <button class="primary" onclick="saveConfig()">Save Settings</button>
      </div>
    </section>
  </div>
</div>

<script>
let pausedState = false;
let sleepState = false;
let logsOpen = true;
let toastTimer = null;

function applyTheme(name) {
  const theme = (name === 'cold' || name === 'slate') ? 'cold' : 'warm';
  document.documentElement.dataset.theme = theme;
  const sel = document.getElementById('ui-theme');
  if (sel) sel.value = theme;
  try { localStorage.setItem('esp_ui_theme', theme); } catch (e) {}
}

try { applyTheme(localStorage.getItem('esp_ui_theme') || 'warm'); } catch (e) {}

function syncCardStates() {
  const dcOn = document.getElementById('discord_enabled').checked;
  const osuOn = document.getElementById('osu_enabled').checked;
  document.getElementById('dc-body').classList.toggle('is-disabled', !dcOn);
  document.getElementById('osu-body').classList.toggle('is-disabled', !osuOn);
}

function showToast(msg) {
  const t = document.getElementById('toast');
  t.textContent = msg;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.textContent = '', 2500);
}

function toggleLogs() {
  logsOpen = !logsOpen;
  const card = document.getElementById('logs-card');
  const ctrlBtn = document.getElementById('btn-logs');
  const cardBtn = document.getElementById('btn-logs-card');
  card.classList.toggle('open', logsOpen);
  ctrlBtn.classList.toggle('active', logsOpen);
  ctrlBtn.textContent = logsOpen ? 'Hide Logs' : 'Show Logs';
  cardBtn.textContent = logsOpen ? 'Hide' : 'Expand';
  if (logsOpen) {
    const pre = document.getElementById('logs');
    pre.scrollTop = pre.scrollHeight;
  }
}

async function api(path, opts) {
  const r = await fetch(path, opts);
  return r.json();
}

function setDot(id, cls) {
  document.getElementById(id).className = 'dot ' + cls;
}

async function loadPorts(selected) {
  const data = await api('/api/ports');
  const sel = document.getElementById('serial_port');
  const cur = selected !== undefined ? selected : sel.value;
  sel.innerHTML = '';
  const autoOpt = document.createElement('option');
  autoOpt.value = 'auto';
  autoOpt.textContent = 'Auto (Espressif 0x303A)';
  sel.appendChild(autoOpt);
  for (const p of data.ports) {
    const o = document.createElement('option');
    o.value = p.device;
    o.textContent = `${p.device} — ${p.description}`;
    sel.appendChild(o);
  }
  if (cur && [...sel.options].some(o => o.value === cur)) sel.value = cur;
  else if (cur && cur !== 'auto') {
    const o = document.createElement('option');
    o.value = cur;
    o.textContent = `${cur} (offline)`;
    sel.appendChild(o);
    sel.value = cur;
  }
}

let activeTrayEnabled = null;

function updateRestartBtn() {
  const btn = document.getElementById('btn-restart');
  if (!btn) return;
  const cur = document.getElementById('tray_enabled').checked;
  const dirty = activeTrayEnabled !== null && cur !== activeTrayEnabled;
  btn.classList.toggle('restart-pending', dirty);
}

async function loadConfig() {
  const c = await api('/api/config');
  await loadPorts(c.serial_port || 'auto');
  document.getElementById('stats_interval').value = c.stats_interval ?? 1.0;
  document.getElementById('gpu_backend').value = c.gpu_backend || 'auto';
  document.getElementById('art_enabled').checked = !!c.art_enabled;
  document.getElementById('auto_pause_flash').checked = !!c.auto_pause_flash;
  document.getElementById('tray_enabled').checked = !!c.tray_enabled;
  if (activeTrayEnabled === null) activeTrayEnabled = !!c.tray_enabled;
  updateRestartBtn();
  document.getElementById('discord_enabled').checked = !!c.discord_enabled;
  document.getElementById('discord_client_id').value = c.discord_client_id || '';
  document.getElementById('discord_client_secret').value = '';
  document.getElementById('secret-hint').textContent = c.discord_secret_set ? '(saved)' : '(not set)';
  document.getElementById('osu_enabled').checked = !!c.osu_enabled;
  document.getElementById('osu_auto_switch').checked = c.osu_auto_switch !== false;
  document.getElementById('osu_host').value = c.osu_host || '127.0.0.1';
  document.getElementById('osu_port').value = c.osu_port ?? 24050;
  syncCardStates();
}

async function saveConfig() {
  const body = {
    serial_port: document.getElementById('serial_port').value,
    stats_interval: parseFloat(document.getElementById('stats_interval').value) || 1.0,
    gpu_backend: document.getElementById('gpu_backend').value,
    art_enabled: document.getElementById('art_enabled').checked,
    auto_pause_flash: document.getElementById('auto_pause_flash').checked,
    tray_enabled: document.getElementById('tray_enabled').checked,
    discord_enabled: document.getElementById('discord_enabled').checked,
    discord_client_id: document.getElementById('discord_client_id').value.trim(),
    discord_client_secret: document.getElementById('discord_client_secret').value.trim(),
    osu_enabled: document.getElementById('osu_enabled').checked,
    osu_auto_switch: document.getElementById('osu_auto_switch').checked,
    osu_host: document.getElementById('osu_host').value.trim() || '127.0.0.1',
    osu_port: parseInt(document.getElementById('osu_port').value, 10) || 24050,
  };
  const res = await api('/api/config', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body),
  });
  document.getElementById('discord_client_secret').value = '';
  document.getElementById('secret-hint').textContent = res.discord_secret_set ? '(saved)' : '(not set)';
  showToast('Settings saved.');
}

async function doAction(action, extra) {
  const res = await api('/api/action', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(Object.assign({action}, extra || {})),
  });
  showToast(res.message || 'Done');
  pollStatus();
}

function togglePause() {
  doAction('set_pause', {paused: !pausedState});
}

function toggleSleep() {
  doAction('set_sleep', {asleep: !sleepState});
}

async function restartService() {
  const btn = document.getElementById('btn-restart');
  btn.disabled = true;
  btn.textContent = 'Restarting...';
  const trayChecked = document.getElementById('tray_enabled').checked;
  try {
    if (activeTrayEnabled !== null && trayChecked !== activeTrayEnabled) {
      await api('/api/config', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({tray_enabled: trayChecked}),
      });
    }
    await api('/api/action', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({action: 'restart'}),
    });
  } catch (e) {}
  showToast('Restarting service...');
  await new Promise(r => setTimeout(r, 900));
  for (let i = 0; i < 20; i++) {
    try {
      await api('/api/status');
      activeTrayEnabled = null;
      await loadConfig();
      await pollStatus();
      showToast('Service restarted.');
      break;
    } catch (e) {
      await new Promise(r => setTimeout(r, 500));
    }
  }
  btn.disabled = false;
  btn.textContent = 'Restart';
  updateRestartBtn();
}

async function pollStatus() {
  try {
    const s = await api('/api/status');
    pausedState = !!s.manual_pause;
    const pBtn = document.getElementById('btn-pause');
    pBtn.textContent = pausedState ? 'Resume Serial' : 'Pause for Flashing';
    pBtn.className = pausedState ? 'warn' : '';

    sleepState = !!s.display_asleep;
    const sBtn = document.getElementById('btn-sleep');
    if (sBtn) {
      sBtn.textContent = sleepState ? 'Wake' : 'Sleep';
      sBtn.className = sleepState ? 'active' : '';
    }

    if (s.paused_reason) {
      setDot('d-esp', 'warn');
      document.getElementById('t-esp').textContent = 'ESP32: Paused (' + s.paused_reason + ')';
    } else if (s.esp_connected) {
      setDot('d-esp', 'ok');
      document.getElementById('t-esp').textContent = 'ESP32: ' + s.esp_port;
    } else {
      setDot('d-esp', 'err');
      document.getElementById('t-esp').textContent = 'ESP32: Disconnected';
    }

    if (!s.discord_enabled) {
      setDot('d-dc', '');
      document.getElementById('t-dc').textContent = 'Discord: Disabled';
    } else if (s.discord_authed) {
      setDot('d-dc', 'ok');
      document.getElementById('t-dc').textContent = s.discord_in_vc ? ('VC: ' + (s.discord_chan || 'Connected')) : 'Discord: Connected';
    } else {
      setDot('d-dc', 'warn');
      document.getElementById('t-dc').textContent = 'Discord: Waiting';
    }

    if (!s.osu_enabled) {
      setDot('d-osu', '');
      document.getElementById('t-osu').textContent = 'osu!: Disabled';
      document.getElementById('osu-detail').textContent = 'Bridge disabled';
    } else if (s.osu_connected) {
      setDot('d-osu', 'ok');
      document.getElementById('t-osu').textContent = 'osu!: ' + (s.osu_state || 'Connected');
      document.getElementById('osu-detail').textContent = `Connected (${s.osu_state || 'idle'})`;
    } else {
      setDot('d-osu', '');
      document.getElementById('t-osu').textContent = 'osu!: Waiting';
      document.getElementById('osu-detail').textContent = 'Waiting for tosu...';
    }

    const hw = s.hw || {};
    document.getElementById('s-cpu').textContent = (hw.cpu ?? '--') + '%';
    document.getElementById('s-ctemp').textContent = (hw.cpu_temp ?? '--') + ' °C';
    document.getElementById('s-gvendor').textContent = 'GPU' + (hw.gpu_vendor ? ' · ' + hw.gpu_vendor : '');
    document.getElementById('s-gpu').textContent = (hw.gpu_load ?? '--') + '%';
    const vram = hw.vram_total ? ` · ${hw.vram_used}/${hw.vram_total} MB` : '';
    document.getElementById('s-gdetail').textContent = `${hw.gpu_temp ?? '--'} °C${vram}`;
    document.getElementById('s-ram').textContent = hw.ram_total ? `${(hw.ram_used/10).toFixed(1)} / ${(hw.ram_total/10).toFixed(0)} GB` : '--';
    document.getElementById('s-disk').textContent = hw.disk_total ? `Disk ${hw.disk_used} / ${hw.disk_total} GB` : 'Disk --';

    const m = s.media || {};
    document.getElementById('s-media').textContent = m.title || (m.status || 'Idle');
    document.getElementById('s-artist').textContent = m.artist || '';

    const pre = document.getElementById('logs');
    const atBot = pre.scrollTop + pre.clientHeight >= pre.scrollHeight - 20;
    pre.textContent = (s.logs || []).join('\n') || '(no logs yet)';
    if (atBot) pre.scrollTop = pre.scrollHeight;
  } catch (e) {}
}

loadConfig();
pollStatus();
setInterval(pollStatus, 1500);
</script>
</body>
</html>
"""


class ReusableHTTPServer(ThreadingHTTPServer):
    allow_reuse_address = True
    daemon_threads = True


def start_web_server(app, host="127.0.0.1", port=8765):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def _send(self, code, content_type, data):
            if isinstance(data, str):
                data = data.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def _send_json(self, obj, code=200):
            self._send(code, "application/json; charset=utf-8", json.dumps(obj))

        def _read_json(self):
            length = int(self.headers.get("Content-Length", "0") or 0)
            if length <= 0 or length > 65536:
                return {}
            return json.loads(self.rfile.read(length).decode("utf-8"))

        def do_GET(self):
            path = urllib.parse.urlparse(self.path).path
            if path in ("/", "/index.html"):
                self._send(200, "text/html; charset=utf-8", HTML_PAGE)
            elif path == "/api/status":
                self._send_json(app.get_status())
            elif path == "/api/config":
                self._send_json(app.get_public_config())
            elif path == "/api/ports":
                ports = [
                    {
                        "device": p.device,
                        "description": p.description or p.product or "Serial",
                        "vid": p.vid,
                        "pid": p.pid,
                    }
                    for p in sorted(list_ports.comports(), key=lambda x: x.device)
                ]
                self._send_json({"ports": ports})
            else:
                self._send(404, "text/plain", "Not Found")

        def do_POST(self):
            path = urllib.parse.urlparse(self.path).path
            try:
                body = self._read_json()
            except Exception:
                self._send_json({"error": "invalid json"}, 400)
                return

            if path == "/api/config":
                res = app.update_config(body)
                self._send_json(res)
            elif path == "/api/action":
                res = app.handle_action(body.get("action", ""), body)
                self._send_json(res)
            else:
                self._send(404, "text/plain", "Not Found")

    server = ReusableHTTPServer((host, port), Handler)
    t = threading.Thread(target=server.serve_forever, daemon=True)
    t.start()
    return server
