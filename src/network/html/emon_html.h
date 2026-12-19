/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

const char emon_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html lang="en">
 <head>
  <title>TVMG Emoncms Setup</title>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  %STYLE%
  <style>
   .emon-tbl input[type="text"] { width: 100%%; min-width: 70px; height: 22px; font-size: 11px; padding: 0 5px; }
   .emon-tbl td { padding: 3px 6px; vertical-align: middle; }
   .badge { display: inline-block; padding: 1px 5px; border-radius: 3px; font-size: 10px; font-weight: 600; font-family: monospace; }
   .b-ok { background: #e8f5e9; color: #2e7d32; border: 1px solid #c8e6c9; }
   .b-warn { background: #fff3e0; color: #e65100; border: 1px solid #ffe0b2; }
   .b-none { background: #f3f4f6; color: #6b7280; border: 1px solid #e5e7eb; }
   .toolbar { display: flex; gap: 6px; flex-wrap: wrap; align-items: center; margin-bottom: 6px; }
   #log-box { background: #fafafa; border: 1px solid #eee; border-radius: 4px; padding: 8px; font-family: monospace; font-size: 11px; max-height: 160px; overflow-y: auto; white-space: pre-wrap; margin-top: 8px; display: none; }
   details summary { cursor: pointer; font-weight: 600; color: #555; padding: 2px 0; }
   .muted { color: #777; font-size: 11px; }
   input[type="password"] { font-size: 12px; padding: 0 8px; border-radius: 5px; border: 1px solid #d1d5db; background: #fafafa; height: 26px; color: #374151; vertical-align: middle; }
  </style>
 </head>
 <body>
  <div class="container">
   <div class="header-nav">
    <a href="/manager" class="nav-btn">&larr; Back to Manager</a>
    <h2 style="margin:0;">Emoncms Setup</h2>
    <span style="width:110px;"></span>
   </div>

   <fieldset>
    <legend>Emoncms Account</legend>
    <div class="form-row">
     <span class="form-label">Write API Key</span>
     <div style="display:flex; gap:6px; align-items:center; flex:1; justify-content:flex-end;">
      <span id="key-status" class="badge b-none">Loading...</span>
      <input type="password" id="api-key" autocomplete="new-password" spellcheck="false" placeholder="32-char hex Write API key" style="width:210px;">
      <button type="button" id="btn-toggle-key" onclick="toggleKeyVis()">Show</button>
      <button type="button" onclick="saveAccountSettings()">Save Key</button>
     </div>
    </div>
    <div class="form-row">
     <span class="form-label">Options</span>
     <div style="display:flex; gap:16px; align-items:center; flex-wrap:wrap;">
      <label><input type="checkbox" id="opt-update-en" onchange="saveUpdateFlag()"> Enable Emoncms Updates</label>
      <label><input type="checkbox" id="opt-public" checked> Make new feeds public</label>
      <span class="muted">PHPFina, 60s fixed interval</span>
     </div>
    </div>
    <div class="form-row">
     <span class="form-label">Account Sync</span>
     <div style="display:flex; gap:8px; align-items:center;">
      <span id="save-status" class="muted"></span>
      <span id="acct-info" class="muted">Not checked yet</span>
      <button type="button" onclick="checkAccount()">Check Account</button>
     </div>
    </div>
   </fieldset>

   <fieldset id="sec-lg-basic" style="display:none;">
    <legend>Heat Pump &mdash; Basic</legend>
    <div class="toolbar">
     <button type="button" onclick="selectPreset()">Select Recommended</button>
     <button type="button" onclick="setGroupChecked('lg-basic', true)">Select All</button>
     <button type="button" onclick="setGroupChecked('lg-basic', false)">Select None</button>
    </div>
    <table class="emon-tbl">
     <thead>
      <tr>
       <th style="width:36px;">Send</th>
       <th>Register</th>
       <th style="width:130px;">Feed Name</th>
       <th style="width:140px;">Feed Tag</th>
       <th style="width:55px;">Unit</th>
       <th style="width:115px;">Feed Status</th>
      </tr>
     </thead>
     <tbody id="tb-lg-basic"></tbody>
    </table>
   </fieldset>

   <fieldset id="sec-lg-adv" style="display:none;">
    <legend>Heat Pump &mdash; Advanced</legend>
    <details>
     <summary id="adv-summary">Show advanced / refrigerant circuit registers</summary>
     <div class="toolbar" style="margin-top:6px;">
      <button type="button" onclick="setGroupChecked('lg-adv', true)">Select All</button>
      <button type="button" onclick="setGroupChecked('lg-adv', false)">Select None</button>
     </div>
     <table class="emon-tbl">
      <thead>
       <tr>
        <th style="width:36px;">Send</th>
        <th>Register</th>
        <th style="width:130px;">Feed Name</th>
        <th style="width:140px;">Feed Tag</th>
        <th style="width:55px;">Unit</th>
        <th style="width:115px;">Feed Status</th>
       </tr>
      </thead>
      <tbody id="tb-lg-adv"></tbody>
     </table>
    </details>
   </fieldset>

   <fieldset id="sec-sensors" style="display:none;">
    <legend>Other Sensors</legend>
    <div class="toolbar">
     <button type="button" onclick="setGroupChecked('sensors', true)">Select All</button>
     <button type="button" onclick="setGroupChecked('sensors', false)">Select None</button>
    </div>
    <table class="emon-tbl">
     <thead>
      <tr>
       <th style="width:36px;">Send</th>
       <th>Sensor</th>
       <th style="width:130px;">Feed Name</th>
       <th style="width:140px;">Feed Tag</th>
       <th style="width:55px;">Unit</th>
       <th style="width:115px;">Feed Status</th>
      </tr>
     </thead>
     <tbody id="tb-sensors"></tbody>
    </table>
   </fieldset>

   <fieldset>
    <legend>Apply &amp; Experimental</legend>
    <div class="form-row">
     <span class="form-label">Provision Feeds</span>
     <div style="display:flex; gap:8px; align-items:center;">
      <button type="button" class="primary-btn" id="btn-apply" onclick="applyFeeds()">Create Feeds &amp; Save Config</button>
      <form method="POST" action="/reboot" style="flex:0;">
       <input type="submit" id="btn-reboot" value="Restart Device" style="display:none;">
      </form>
     </div>
    </div>
    <div class="form-row">
     <span class="form-label">Experimental</span>
     <div style="display:flex; gap:8px; align-items:center; flex-wrap:wrap; justify-content:flex-end;">
      <input type="text" id="app-name" value="TVMG Heatpump" style="width:160px;" title="MyHeatpump app name">
      <button type="button" onclick="createHeatpumpApp()">Create MyHeatpump App</button>
     </div>
    </div>
    <div id="log-box"></div>
   </fieldset>

   <div id="last-upd">Firmware %VERSION% &copy; 2026 Peter Walton</div>
  </div>

  <script>
   const BASIC_REGS = new Set([
    'inlet-temp','inlet','outlet-temp','outlet','heating-target','target',
    'dhw-temp','dhw','dhw-target','dhwtarget','outside-temp','outside',
    'room-temp','room-temp-c1','room','flow-rate','compressor-hz',
    'compressor-active','compressor-on','dhw-active','defrost-active','defrosting',
    'water-pump-active','water-pump-on','silent-active','silent-mode',
    'operating-mode','mode','ai-offset','ai offset'
   ]);

   const RECOMMENDED_REGS = new Set([
    'inlet-temp','inlet','outlet-temp','outlet','heating-target','target',
    'dhw-temp','dhw','outside-temp','outside','flow-rate','compressor-hz'
   ]);

   const EXCLUDED_REGS = new Set([
    'heat-output','est-heat-output','cal-cop','ignore'
   ]);

   let localData = null;
   let remoteFeeds = {};
   let rows = [];

   function log(msg) {
    const box = document.getElementById('log-box');
    box.style.display = 'block';
    box.textContent += msg + '\n';
    box.scrollTop = box.scrollHeight;
   }

   function clearLog() {
    const box = document.getElementById('log-box');
    box.textContent = '';
    box.style.display = 'block';
   }

   function guessUnit(name, type) {
    const n = (name || '').toLowerCase();
    if (type === 'SHELLYPM' || type === 'POWER' || type === 'PWR') return 'W';
    if (type === 'THERM') return '°C';
    if (n.indexOf('temp') !== -1 || n.indexOf('target') !== -1 || n === 'inlet' || n === 'outlet' || n === 'dhw' ||
        n === 'outside' || n === 'room' ||
        n === 'suction' || n === 'discharge' || n === 'hex' || n === 'pipe-in' || n === 'pipe-out') return '°C';
    if (n.indexOf('flow') !== -1 && n.indexOf('state') === -1 && n.indexOf('low-flow') === -1) return 'l/m';
    if (n.indexOf('hz') !== -1) return 'Hz';
    if (n.indexOf('pressure') !== -1) return 'bar';
    return '';
   }

   function cleanName(name) {
    return (name || 'feed').replace(/[^A-Za-z0-9_-]/g, '_');
   }

   function defaultFeedName(name) {
    const n = (name || '').toLowerCase();
    if (n === 'inlet-temp') return 'inlet';
    if (n === 'outlet-temp') return 'outlet';
    if (n === 'heating-target') return 'target';
    if (n === 'dhw-temp') return 'dhw';
    if (n === 'outside-temp') return 'outside';
    if (n === 'flow-rate') return 'flowRate';
    if (n === 'compressor-hz') return 'compressor';
    return cleanName(name);
   }

   function esc(s) {
    return String(s == null ? '' : s)
     .replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');
   }

   async function emonApi(method, path, body) {
    const keyOverride = document.getElementById('api-key').value.trim();
    const res = await fetch('/api/emon/proxy', {
     method: 'POST',
     headers: { 'Content-Type': 'application/json' },
     body: JSON.stringify({ method: method, path: path, body: body || '', apikey: keyOverride })
    });
    const start = await res.json();
    if (!res.ok || !start.jobId) {
     throw new Error(start.message || ('Proxy error ' + res.status));
    }
    for (let i = 0; i < 120; i++) {
     await new Promise(r => setTimeout(r, 250));
     const pollRes = await fetch('/api/emon/proxy?jobId=' + start.jobId);
     const poll = await pollRes.json();
     if (poll.done) {
      if (poll.status < 200 || poll.status >= 300) {
       throw new Error('HTTP ' + poll.status + ': ' + (poll.body || 'Request failed'));
      }
      try { return JSON.parse(poll.body); } catch (e) {
       const idx = Math.min(
        poll.body.indexOf('{') === -1 ? 1e9 : poll.body.indexOf('{'),
        poll.body.indexOf('[') === -1 ? 1e9 : poll.body.indexOf('[')
       );
       if (idx < 1e9) {
        try { return JSON.parse(poll.body.slice(idx)); } catch (e2) {}
       }
       return poll.body;
      }
     }
    }
    throw new Error('Timed out waiting for emoncms.org');
   }

   function renderStatusBadge(fid) {
    if (!fid || fid === 0) return '<span class="badge b-none">Not assigned</span>';
    if (Object.keys(remoteFeeds).length === 0) return '<span class="badge b-none">#' + fid + '</span>';
    if (remoteFeeds[fid]) return '<span class="badge b-ok">Live #' + fid + '</span>';
    return '<span class="badge b-warn">Missing #' + fid + '</span>';
   }

   function buildRows() {
    rows = [];
    const tbBasic = document.getElementById('tb-lg-basic');
    const tbAdv = document.getElementById('tb-lg-adv');
    const tbSens = document.getElementById('tb-sensors');
    tbBasic.innerHTML = '';
    tbAdv.innerHTML = '';
    tbSens.innerHTML = '';

    const sensors = Array.isArray(localData.sensors) ? localData.sensors : [];
    const hasLgSensor = sensors.some(s => (s.type || '').toUpperCase() === 'LGHEATPUMP');
    const hasLg = hasLgSensor && localData.lg && Array.isArray(localData.lg.registers);

    let advCount = 0;
    if (hasLg) {
     localData.lg.registers.forEach((reg, idx) => {
      const nl = (reg.name || '').toLowerCase();
      if (nl.startsWith('ignore') || EXCLUDED_REGS.has(nl)) return;
      const group = BASIC_REGS.has(nl) ? 'lg-basic' : 'lg-adv';
      if (group === 'lg-adv') advCount++;
      const fid = Number(reg.emonFeedId) || 0;
      const rf = remoteFeeds[fid];
      const fname = rf ? rf.name : defaultFeedName(reg.name);
      const ftag = rf ? rf.tag : (fname + 'Tag');
      const funit = rf ? (rf.unit || '') : guessUnit(reg.name, 'LG');
      rows.push({
       rowId: 'r_' + rows.length,
       group: group,
       source: 'lg',
       index: idx,
       label: reg.name,
       regLower: nl,
       feedId: fid,
       checked: fid > 0,
       feedName: fname,
       feedTag: ftag,
       unit: funit
      });
     });
    }

    let sensCount = 0;
    sensors.forEach((s, idx) => {
     const stype = (s.type || '').toUpperCase();
     if (stype === 'LGHEATPUMP') return;
     sensCount++;
     const fid = Number(s.emonFeedId) || 0;
     const rf = remoteFeeds[fid];
     const fname = rf ? rf.name : cleanName(s.name || (stype + '_' + s.id));
     const ftag = rf ? rf.tag : (fname + 'Tag');
     const funit = rf ? (rf.unit || '') : guessUnit(s.name, stype);
     rows.push({
      rowId: 'r_' + rows.length,
      group: 'sensors',
      source: 'sensors',
      index: idx,
      label: (s.name || stype) + ' (' + stype + ')',
      sensorType: stype,
      feedId: fid,
      checked: fid > 0,
      feedName: fname,
      feedTag: ftag,
      unit: funit
     });
    });

    document.getElementById('sec-lg-basic').style.display = hasLg ? 'block' : 'none';
    document.getElementById('sec-lg-adv').style.display = (hasLg && advCount > 0) ? 'block' : 'none';
    document.getElementById('adv-summary').textContent = 'Show advanced / refrigerant circuit registers (' + advCount + ')';
    document.getElementById('sec-sensors').style.display = sensCount > 0 ? 'block' : 'none';

    rows.forEach(r => {
     const tr = document.createElement('tr');
     tr.innerHTML =
      '<td style="text-align:center;"><input type="checkbox" id="chk_' + r.rowId + '"' + (r.checked ? ' checked' : '') + '></td>' +
      '<td>' + esc(r.label) + '</td>' +
      '<td><input type="text" id="fn_' + r.rowId + '" value="' + esc(r.feedName) + '"></td>' +
      '<td><input type="text" id="ft_' + r.rowId + '" value="' + esc(r.feedTag) + '"></td>' +
      '<td><input type="text" id="fu_' + r.rowId + '" value="' + esc(r.unit) + '"></td>' +
      '<td id="st_' + r.rowId + '">' + renderStatusBadge(r.feedId) + '</td>';

     if (r.group === 'lg-basic') tbBasic.appendChild(tr);
     else if (r.group === 'lg-adv') tbAdv.appendChild(tr);
     else tbSens.appendChild(tr);

     const fnEl = document.getElementById('fn_' + r.rowId);
     const ftEl = document.getElementById('ft_' + r.rowId);
     fnEl.addEventListener('input', () => {
      if (!r.tagEdited) ftEl.value = fnEl.value + 'Tag';
     });
     ftEl.addEventListener('input', () => { r.tagEdited = true; });
    });
   }

   function setGroupChecked(group, val) {
    rows.forEach(r => {
     if (r.group === group) document.getElementById('chk_' + r.rowId).checked = val;
    });
   }

   function selectPreset() {
    rows.forEach(r => {
     if (r.group === 'lg-basic') {
      document.getElementById('chk_' + r.rowId).checked = RECOMMENDED_REGS.has(r.regLower);
     }
    });
   }

   async function loadLocal() {
    const res = await fetch('/api/emon/local');
    localData = await res.json();
    const ks = document.getElementById('key-status');
    if (localData.hasApiKey) {
     ks.className = 'badge b-ok';
     ks.textContent = 'Saved in config.json';
    } else {
     ks.className = 'badge b-warn';
     ks.textContent = 'Not configured';
    }
    document.getElementById('opt-update-en').checked = !!localData.updateEnabled;
    buildRows();
   }

   async function checkAccount() {
    const info = document.getElementById('acct-info');
    info.textContent = 'Checking emoncms.org...';
    try {
     const list = await emonApi('GET', '/feed/list.json');
     if (!Array.isArray(list)) throw new Error((list && list.message) || 'Unexpected response');
     remoteFeeds = {};
     list.forEach(f => { remoteFeeds[Number(f.id)] = f; });
     info.textContent = 'Connected: ' + list.length + ' feeds found';
     buildRows();
    } catch (e) {
     info.textContent = 'Error: ' + e.message;
    }
   }

   function toggleKeyVis() {
    const inp = document.getElementById('api-key');
    const btn = document.getElementById('btn-toggle-key');
    if (inp.type === 'password') { inp.type = 'text'; btn.textContent = 'Hide'; }
    else { inp.type = 'password'; btn.textContent = 'Show'; }
   }

   function isValidApiKey(k) {
    return /^[0-9a-fA-F]{32}$/.test(k);
   }

   function setSaveStatus(msg, isErr) {
    const el = document.getElementById('save-status');
    el.textContent = msg;
    el.style.color = isErr ? '#d32f2f' : '#2e7d32';
   }

   async function saveUpdateFlag() {
    const upd = document.getElementById('opt-update-en').checked;
    try {
     const res = await fetch('/api/emon/save', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ updateEnabled: upd })
     });
     const j = await res.json();
     if (!j.success) throw new Error(j.message || 'Save failed');
     setSaveStatus('Updates ' + (upd ? 'enabled' : 'disabled') + ' (restart required)', false);
     document.getElementById('btn-reboot').style.display = 'inline-flex';
    } catch (e) {
     setSaveStatus('Save failed: ' + e.message, true);
    }
   }

   async function saveAccountSettings() {
    clearLog();
    const key = document.getElementById('api-key').value.trim();
    const upd = document.getElementById('opt-update-en').checked;
    if (!key) {
     setSaveStatus('Enter a 32-char hex API key to save', true);
     return;
    }
    if (!isValidApiKey(key)) {
     setSaveStatus('Invalid key: must be 32 hex chars (got ' + key.length + ')', true);
     log('ERROR: Invalid API key format (expected 32 hex characters).');
     return;
    }
    try {
     const res = await fetch('/api/emon/save', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ apikey: key, updateEnabled: upd })
     });
     const j = await res.json();
     if (!j.success) throw new Error(j.message || 'Save failed');
     document.getElementById('api-key').value = '';
     setSaveStatus('Key saved to config.json (restart required)', false);
     log('Saved account settings to config.json.');
     document.getElementById('btn-reboot').style.display = 'inline-flex';
     await loadLocal();
    } catch (e) {
     setSaveStatus('ERROR: ' + e.message, true);
     log('ERROR: ' + e.message);
    }
   }

   async function applyFeeds() {
    const btn = document.getElementById('btn-apply');
    btn.disabled = true;
    clearLog();
    try {
     const typedKey = document.getElementById('api-key').value.trim();
     if (typedKey && !isValidApiKey(typedKey)) {
      throw new Error('Invalid API key in input box: must be 32 hex characters (got ' + typedKey.length + ')');
     }
     log('Fetching existing feeds from emoncms.org...');
     const list = await emonApi('GET', '/feed/list.json');
     if (!Array.isArray(list)) throw new Error((list && list.message) || 'Failed to list feeds');
     remoteFeeds = {};
     const byTagName = {};
     list.forEach(f => {
      remoteFeeds[Number(f.id)] = f;
      byTagName[(f.tag || '') + '|' + (f.name || '')] = Number(f.id);
     });

     const makePublic = document.getElementById('opt-public').checked;
     let created = 0, reused = 0, cleared = 0;

     for (const r of rows) {
      const checked = document.getElementById('chk_' + r.rowId).checked;
      const fname = document.getElementById('fn_' + r.rowId).value.trim();
      const ftag = document.getElementById('ft_' + r.rowId).value.trim();
      const funit = document.getElementById('fu_' + r.rowId).value.trim();

      let newId = 0;
      if (checked) {
       if (r.feedId > 0 && remoteFeeds[r.feedId]) {
        newId = r.feedId;
        reused++;
        log('Keep #' + newId + ' (' + fname + ')');
       } else if (byTagName[ftag + '|' + fname]) {
        newId = byTagName[ftag + '|' + fname];
        reused++;
        log('Reuse existing #' + newId + ' (' + ftag + ':' + fname + ')');
       } else {
        const q = '/feed/create.json?tag=' + encodeURIComponent(ftag) +
                  '&name=' + encodeURIComponent(fname) +
                  '&engine=5&options=' + encodeURIComponent('{"interval":60}') +
                  '&unit=' + encodeURIComponent(funit);
        const cr = await emonApi('GET', q);
        if (!cr || !cr.success || !cr.feedid) {
         throw new Error('Create failed for ' + fname + ': ' + JSON.stringify(cr));
        }
        newId = Number(cr.feedid);
        created++;
        log('Created #' + newId + ' (' + ftag + ':' + fname + ', ' + funit + ')');
        if (makePublic) {
         await emonApi('GET', '/feed/set.json?id=' + newId + '&fields=' + encodeURIComponent('{"public":1}'));
        }
        remoteFeeds[newId] = { id: newId, name: fname, tag: ftag, unit: funit, engine: 5, public: makePublic ? 1 : 0 };
        byTagName[ftag + '|' + fname] = newId;
       }
      } else if (r.feedId > 0) {
       cleared++;
       log('Unassigned ' + r.label + ' (was #' + r.feedId + ')');
      }

      r.feedId = newId;
      if (r.source === 'lg') localData.lg.registers[r.index].emonFeedId = newId;
      else localData.sensors[r.index].emonFeedId = newId;
      document.getElementById('st_' + r.rowId).innerHTML = renderStatusBadge(newId);
     }

     log('Saving updated JSON files to device...');
     const savePayload = {
      updateEnabled: document.getElementById('opt-update-en').checked
     };
     const key = document.getElementById('api-key').value.trim();
     if (key) savePayload.apikey = key;
     if (localData.lg) savePayload.lg = localData.lg;
     if (localData.sensors) savePayload.sensors = localData.sensors;

     const sres = await fetch('/api/emon/save', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(savePayload)
     });
     const sj = await sres.json();
     if (!sj.success) throw new Error(sj.message || 'Device save failed');

     log('Done! Created: ' + created + ', Reused: ' + reused + ', Unassigned: ' + cleared + '.');
     log('Click "Restart Device" for the new feed IDs to take effect.');
     document.getElementById('btn-reboot').style.display = 'inline-flex';
    } catch (e) {
     log('ERROR: ' + e.message);
    } finally {
     btn.disabled = false;
    }
   }

   async function createHeatpumpApp() {
    clearLog();
    try {
     const findReg = (names) => {
      const m = rows.find(r => r.source === 'lg' && r.feedId > 0 && names.indexOf(r.regLower) !== -1);
      return m ? m.feedId : 0;
     };
     const elecSensor = rows.find(r => r.source === 'sensors' && r.feedId > 0 &&
      (r.sensorType === 'SHELLYPM' || r.sensorType === 'POWER' || r.sensorType === 'PWR'));

     const flowT = findReg(['outlet-temp','outlet']);
     const retT = findReg(['inlet-temp','inlet']);
     const outT = findReg(['outside-temp','outside']);
     const targetT = findReg(['heating-target','target']);
     const flowR = findReg(['flow-rate']);
     const dhwT = findReg(['dhw-temp','dhw']);
     const dhwTargetT = findReg(['dhw-target','dhwtarget']);
     const roomT = findReg(['room-temp','room-temp-c1','room']);
     const compAct = findReg(['compressor-active','compressor-on']);

     const makePublic = document.getElementById('opt-public').checked;
     let heatFeedId = 0;

     if (flowT && retT && flowR) {
      log('Checking for existing est_thermalW virtual feed...');
      const list = await emonApi('GET', '/feed/list.json');
      const existing = Array.isArray(list) ? list.find(f => Number(f.engine) === 7 && f.name === 'est_thermalW') : null;
      if (existing) {
       heatFeedId = Number(existing.id);
       log('Reusing virtual feed est_thermalW (#' + heatFeedId + ')');
      } else {
       const cr = await emonApi('GET',
        '/feed/create.json?tag=est_thermalWTag&name=est_thermalW&engine=7&options=' + encodeURIComponent('{}') + '&unit=W');
       if (!cr || !cr.success || !cr.feedid) {
        throw new Error('Failed to create est_thermalW virtual feed: ' + JSON.stringify(cr));
       }
       heatFeedId = Number(cr.feedid);
       log('Created virtual feed est_thermalW (#' + heatFeedId + ')');
      }
      if (makePublic) {
       await emonApi('GET', '/feed/set.json?id=' + heatFeedId + '&fields=' + encodeURIComponent('{"public":1}'));
      }

      const plist = [
       { fn: 'process__source_feed_data_time', args: [flowT] },
       { fn: 'process__sub_source_feed', args: [retT] },
       { fn: 'process__multiply_by_source_feed', args: [flowR] },
       { fn: 'process__scale', args: [65] }
      ];
      if (compAct) {
       plist.push({ fn: 'process__multiply_by_source_feed', args: [compAct] });
      }

      log('Setting virtual feed process list' + (compAct ? ' (with compressor-active gate)' : '') + '...');
      const pRes = await emonApi('POST', '/feed/process/set.json?id=' + heatFeedId,
       'processlist=' + encodeURIComponent(JSON.stringify(plist)));
      log('Virtual feed process response: ' + JSON.stringify(pRes));
     } else {
      log('Skipping virtual est_thermalW feed (needs outlet-temp, inlet-temp, and flow-rate).');
     }

     const appName = document.getElementById('app-name').value.trim() || 'TVMG Heatpump';
     const cfg = {
      app_name: appName,
      starting_power: '0',
      start_date: String(Math.floor(Date.now() / 1000))
     };
     if (elecSensor) {
      cfg.heatpump_elec = String(elecSensor.feedId);
      cfg.heatpump_elec_kwh = String(elecSensor.feedId);
     }
     if (heatFeedId) cfg.heatpump_heat = String(heatFeedId);
     if (flowT) cfg.heatpump_flowT = String(flowT);
     if (retT) cfg.heatpump_returnT = String(retT);
     if (outT) cfg.heatpump_outsideT = String(outT);
     if (targetT) cfg.heatpump_targetT = String(targetT);
     if (flowR) cfg.heatpump_flowrate = String(flowR);
     if (dhwT) cfg.heatpump_dhwT = String(dhwT);
     if (dhwTargetT) cfg.heatpump_dhwTargetT = String(dhwTargetT);
     if (roomT) cfg.heatpump_roomT = String(roomT);

     if (Object.keys(cfg).length <= 3) {
      log('No matching heat pump feeds assigned yet.');
      return;
     }

     let appId = 0;
     const apps = await emonApi('GET', '/app/list.json');
     const existingApp = Array.isArray(apps) ? apps.find(a => a.app === 'myheatpump' && a.name === appName) : null;
     if (existingApp) {
      appId = Number(existingApp.id);
      log('Reusing existing MyHeatpump app "' + appName + '" (#' + appId + ')...');
     } else {
      log('Adding MyHeatpump app "' + appName + '"...');
      const added = await emonApi('GET', '/app/add?app=myheatpump&name=' + encodeURIComponent(appName));
      appId = (typeof added === 'object' && added !== null) ? Number(added.id || added.appid) : Number(added);
      if (!appId) throw new Error('Could not determine new app id: ' + JSON.stringify(added));
     }
     log('Configuring app #' + appId + '...');
     const setRes = await emonApi('GET', '/app/setconfig?id=' + appId + '&config=' + encodeURIComponent(JSON.stringify(cfg)));
     log('App config response: ' + JSON.stringify(setRes));
     if (makePublic) {
      await emonApi('GET', '/app/setpublic?id=' + appId + '&public=1');
     }
     log('Done! Open Apps in emoncms.org to view "' + appName + '".');
    } catch (e) {
     log('ERROR: ' + e.message);
    }
   }

   window.addEventListener('load', async () => {
    await loadLocal();
    if (localData && localData.hasApiKey) {
     checkAccount();
    }
   });
  </script>
 </body>
</html>
)rawliteral";
