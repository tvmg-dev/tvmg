/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

const char wifi_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html lang="en">
 <head>
  <title>TVMG WiFi Setup</title>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  %STYLE%
  <style>
   input[type="password"] {
     font-size: 12px; padding: 0 8px; border-radius: 5px; border: 1px solid #d1d5db;
     background: #fafafa; height: 26px; color: #374151; vertical-align: middle;
   }
   .net-box {
     max-height: 180px; overflow-y: auto; background: #fafafa;
     border: 1px solid #eee; padding: 4px; border-radius: 3px;
   }
   .net-tbl tr.net-row { cursor: pointer; }
   .net-tbl tr.net-row:hover { background-color: #eef7ee; }
   .net-tbl tr.net-row.selected { background-color: #e8f5e9; font-weight: 600; }
   .rssi-good { color: #2e7d32; font-family: monospace; font-weight: 600; }
   .rssi-fair { color: #e65100; font-family: monospace; font-weight: 600; }
   .rssi-weak { color: #d32f2f; font-family: monospace; font-weight: 600; }
   .sec-badge {
     display: inline-block; padding: 1px 5px; border-radius: 3px;
     font-size: 10px; font-weight: 600;
   }
   .sec-locked { background: #f3f4f6; color: #4b5563; border: 1px solid #e5e7eb; }
   .sec-open   { background: #fff3e0; color: #e65100; border: 1px solid #ffe0b2; }
   .muted { color: #777; font-size: 11px; }
   .err-msg { color: #d32f2f; font-size: 11px; font-weight: 600; }
   .ctrl-group { display: flex; gap: 6px; align-items: center; flex: 1; justify-content: flex-end; }
   .ctrl-group select, .ctrl-group input[type="text"], .ctrl-group input[type="password"] {
     width: 220px; max-width: 100%%;
   }
   @media (max-width: 520px) {
     .form-row { flex-direction: column; align-items: stretch; gap: 6px; }
     .ctrl-group { justify-content: stretch; }
     .ctrl-group select, .ctrl-group input[type="text"], .ctrl-group input[type="password"] {
       flex: 1; width: auto;
     }
   }
  </style>
 </head>

 <body>
  <div class="container">
   <div class="header-nav">
    <a href="/manager" class="nav-btn">&larr; Manager</a>
    <h2 style="margin:0;">WiFi Setup</h2>
    <span style="width:70px;"></span>
   </div>

   <div id="setup-ui">
    <fieldset>
     <legend>Available WiFi Networks</legend>
     <div class="form-row" style="border:none; padding-top:0;">
      <span id="scan-status" class="muted">Scanning for networks... <span class="spinner"></span></span>
      <button type="button" id="rescan-btn" onclick="startScan(true)">Rescan</button>
     </div>
     <div class="net-box">
      <table class="net-tbl">
       <thead>
        <tr>
         <th>SSID</th>
         <th style="width:95px;">RSSI</th>
         <th style="width:75px;">Security</th>
        </tr>
       </thead>
       <tbody id="net-tbody">
        <tr><td colspan="3" class="muted" style="text-align:center; padding:10px;">Scanning...</td></tr>
       </tbody>
      </table>
     </div>
    </fieldset>

    <fieldset>
     <legend>WiFi Credentials</legend>
     <div class="form-row">
      <span class="form-label">WiFi Network (SSID)</span>
      <div class="ctrl-group">
       <select id="ssid-select" onchange="onSsidSelectChange()">
        <option value="__manual__">Enter manually...</option>
       </select>
      </div>
     </div>
     <div class="form-row" id="manual-row" style="display:none;">
      <span class="form-label">Manual SSID</span>
      <div class="ctrl-group">
       <input type="text" id="ssid-manual" maxlength="64" spellcheck="false" autocomplete="off" placeholder="Enter WiFi SSID" oninput="updatePassPlaceholder()">
      </div>
     </div>
     <div id="prefill-hint" class="muted" style="display:none; text-align:right; padding:2px 0 4px;"></div>
     <div class="form-row">
      <span class="form-label">Password</span>
      <div class="ctrl-group">
       <input type="password" id="wifi-pass" maxlength="64" autocomplete="new-password" spellcheck="false" placeholder="WiFi password (blank if open)">
       <button type="button" id="toggle-pass-btn" onclick="togglePassVis()">Show</button>
      </div>
     </div>
     <div class="form-row">
      <span class="form-label">mDNS Name</span>
      <div class="ctrl-group">
       <input type="text" id="mdns-name" maxlength="63" spellcheck="false" autocomplete="off" placeholder="tvmg">
       <span class="muted">.local</span>
      </div>
     </div>
     <div class="form-row">
      <span id="form-err" class="err-msg"></span>
      <button type="button" id="save-btn" class="primary-btn" onclick="saveWifi()">Save &amp; Reboot</button>
     </div>
    </fieldset>
   </div>

   <fieldset id="reboot-ui" style="display:none; text-align:center;">
    <legend>Rebooting</legend>
    <p>WiFi settings saved. The device is restarting and connecting to <b id="target-ssid"></b>.</p>
    <p id="reboot-status">Waiting for device to come online... <span class="spinner"></span></p>
    <p class="muted" style="margin-top:10px;">
     Once your phone reconnects to your WiFi, open:
     <a id="manager-link" href="/manager">/manager</a>
    </p>
   </fieldset>

   <div id="last-upd">Firmware %VERSION% &copy; 2026 Peter Walton</div>
  </div>

  <script>
   let pollTimer = null;
   let hasInitializedSelection = false;
   let lastNetworks = [];
   let configuredSsid = "";
   let configuredPassword = "";
   let hasConfiguredPassword = false;
   let mdnsName = "tvmg";
   let inApMode = true;

   function escHtml(s) {
     return String(s)
       .replace(/&/g, '&amp;')
       .replace(/</g, '&lt;')
       .replace(/>/g, '&gt;')
       .replace(/"/g, '&quot;');
   }

   function rssiClass(rssi) {
     if (rssi >= -65) return 'rssi-good';
     if (rssi >= -78) return 'rssi-fair';
     return 'rssi-weak';
   }

   function togglePassVis() {
     const inp = document.getElementById('wifi-pass');
     const btn = document.getElementById('toggle-pass-btn');
     if (inp.type === 'password') {
       inp.type = 'text';
       btn.innerText = 'Hide';
     } else {
       inp.type = 'password';
       btn.innerText = 'Show';
     }
   }

   function highlightRow(ssid) {
     const rows = document.querySelectorAll('#net-tbody tr.net-row');
     rows.forEach(r => {
       if (r.dataset.ssid === ssid) r.classList.add('selected');
       else r.classList.remove('selected');
     });
   }

   function updatePassPlaceholder() {
     const sel = document.getElementById('ssid-select');
     const currentSsid = (sel.value === '__manual__')
       ? document.getElementById('ssid-manual').value.trim()
       : sel.value;
     const passInp = document.getElementById('wifi-pass');
     const isSameSsid = (hasConfiguredPassword && configuredSsid && currentSsid === configuredSsid);
     passInp.placeholder = isSameSsid
       ? 'Leave blank to keep existing password'
       : 'WiFi password (blank if open)';
     if (isSameSsid && passInp.value === '' && configuredPassword) {
       passInp.value = configuredPassword;
     } else if (!isSameSsid && configuredPassword && passInp.value === configuredPassword) {
       passInp.value = '';
     }
   }

   function onSsidSelectChange() {
     const sel = document.getElementById('ssid-select');
     const manualRow = document.getElementById('manual-row');
     const hint = document.getElementById('prefill-hint');
     if (sel.value === '__manual__') {
       manualRow.style.display = 'flex';
       highlightRow('');
     } else {
       manualRow.style.display = 'none';
       hint.style.display = 'none';
       highlightRow(sel.value);
     }
     updatePassPlaceholder();
   }

   function selectNetworkFromTable(ssid) {
     const sel = document.getElementById('ssid-select');
     sel.value = ssid;
     onSsidSelectChange();
     document.getElementById('wifi-pass').focus();
   }

   function renderNetworks(networks) {
     lastNetworks = networks || [];
     const tbody = document.getElementById('net-tbody');
     const sel = document.getElementById('ssid-select');
     const prevValue = hasInitializedSelection ? sel.value : null;

     if (!lastNetworks.length) {
       tbody.innerHTML = '<tr><td colspan="3" class="muted" style="text-align:center; padding:10px;">No networks found. You can enter an SSID manually below.</td></tr>';
     } else {
       tbody.innerHTML = lastNetworks.map(n => {
         const sec = n.secure
           ? '<span class="sec-badge sec-locked">Secured</span>'
           : '<span class="sec-badge sec-open">Open</span>';
         return '<tr class="net-row" data-ssid="' + escHtml(n.ssid) + '">'
           + '<td>' + escHtml(n.ssid) + '</td>'
           + '<td class="' + rssiClass(n.rssi) + '">' + n.rssi + ' dBm</td>'
           + '<td>' + sec + '</td>'
           + '</tr>';
       }).join('');

       tbody.querySelectorAll('tr.net-row').forEach(tr => {
         tr.addEventListener('click', () => selectNetworkFromTable(tr.dataset.ssid));
       });
     }

     sel.innerHTML = '';
     if (lastNetworks.length) {
       const placeholder = document.createElement('option');
       placeholder.value = '';
       placeholder.textContent = '-- Select WiFi network --';
       sel.appendChild(placeholder);

       lastNetworks.forEach(n => {
         const opt = document.createElement('option');
         opt.value = n.ssid;
         opt.textContent = n.ssid + ' (' + n.rssi + ' dBm)';
         sel.appendChild(opt);
       });
     }

     const manualOpt = document.createElement('option');
     manualOpt.value = '__manual__';
     manualOpt.textContent = 'Enter manually...';
     sel.appendChild(manualOpt);

     const hint = document.getElementById('prefill-hint');
     hint.style.display = 'none';

     if (!hasInitializedSelection) {
       hasInitializedSelection = true;
       if (configuredSsid) {
         const found = lastNetworks.some(n => n.ssid === configuredSsid);
         if (found) {
           sel.value = configuredSsid;
         } else {
           sel.value = '__manual__';
           document.getElementById('ssid-manual').value = configuredSsid;
           hint.textContent = 'Pre-filled from config.json (not currently visible in scan)';
           hint.style.display = 'block';
         }
       } else if (!lastNetworks.length) {
         sel.value = '__manual__';
       } else {
         sel.value = '';
       }
     } else if (prevValue) {
       const stillExists = (prevValue === '__manual__') || lastNetworks.some(n => n.ssid === prevValue);
       sel.value = stillExists ? prevValue : '';
     }

     onSsidSelectChange();
   }

   async function fetchScan(rescan) {
     const statusEl = document.getElementById('scan-status');
     const rescanBtn = document.getElementById('rescan-btn');
     try {
       const url = rescan ? '/api/wifi/scan?rescan=1' : '/api/wifi/scan';
       const resp = await fetch(url);
       const data = await resp.json();

       if (data.scanning) {
         statusEl.innerHTML = 'Scanning for networks... <span class="spinner"></span>';
         rescanBtn.disabled = true;
         pollTimer = setTimeout(() => fetchScan(false), 1200);
         return;
       }

       if (typeof data.configuredSsid === 'string') configuredSsid = data.configuredSsid;
       if (typeof data.configuredPassword === 'string') configuredPassword = data.configuredPassword;
       if (typeof data.hasPassword === 'boolean') hasConfiguredPassword = data.hasPassword;
       if (data.mdnsName) {
         mdnsName = data.mdnsName;
         if (!hasInitializedSelection) {
           document.getElementById('mdns-name').value = mdnsName;
         }
       }
       if (typeof data.inApMode === 'boolean') inApMode = data.inApMode;

       const count = (data.networks || []).length;
       statusEl.textContent = data.scanError
         ? 'WiFi scan unavailable — enter SSID manually or try Rescan.'
         : ('Found ' + count + ' network' + (count === 1 ? '' : 's') + ' (click a row to select)');
       rescanBtn.disabled = false;
       renderNetworks(data.networks || []);
     } catch (e) {
       statusEl.textContent = 'Scan failed — you can still enter an SSID manually.';
       rescanBtn.disabled = false;
       if (!hasInitializedSelection) renderNetworks([]);
     }
   }

   function startScan(rescan) {
     if (pollTimer) { clearTimeout(pollTimer); pollTimer = null; }
     document.getElementById('scan-status').innerHTML = 'Scanning for networks... <span class="spinner"></span>';
     document.getElementById('rescan-btn').disabled = true;
     fetchScan(rescan);
   }

   function pollManager(targetUrl) {
     fetch(targetUrl, { mode: 'no-cors' })
       .then(() => {
         document.getElementById('reboot-status').innerHTML = 'Device online! Redirecting...';
         setTimeout(() => { window.location.href = targetUrl; }, 1000);
       })
       .catch(() => {
         setTimeout(() => pollManager(targetUrl), 2500);
       });
   }

   async function saveWifi() {
     const errEl = document.getElementById('form-err');
     const saveBtn = document.getElementById('save-btn');
     errEl.textContent = '';

     const selVal = document.getElementById('ssid-select').value;
     const ssid = (selVal === '__manual__')
       ? document.getElementById('ssid-manual').value.trim()
       : selVal;
     const password = document.getElementById('wifi-pass').value;
     const mdns = document.getElementById('mdns-name').value.trim();

     if (!ssid) {
       errEl.textContent = 'Please select or enter a WiFi SSID.';
       return;
     }
     if (!mdns) {
       errEl.textContent = 'Please enter an mDNS name.';
       return;
     }

     saveBtn.disabled = true;
     saveBtn.textContent = 'Saving...';

     try {
       const resp = await fetch('/api/wifi/save', {
         method: 'POST',
         headers: { 'Content-Type': 'application/json' },
         body: JSON.stringify({ ssid: ssid, password: password, mdnsName: mdns })
       });
       const data = await resp.json();
       if (!resp.ok || !data.success) {
         errEl.textContent = data.message || 'Failed to save WiFi settings.';
         saveBtn.disabled = false;
         saveBtn.textContent = 'Save & Reboot';
         return;
       }

       const host = (data.mdnsName || mdns || mdnsName || 'tvmg');
       let targetUrl = '/manager';
       if (data.inApMode) {
         targetUrl = 'http://' + host + '.local/manager';
       } else if (window.location.hostname.endsWith('.local') &&
                  window.location.hostname.toLowerCase() !== (host + '.local').toLowerCase()) {
         targetUrl = 'http://' + host + '.local/manager';
       }

       document.getElementById('target-ssid').textContent = ssid;
       const link = document.getElementById('manager-link');
       link.href = targetUrl;
       link.textContent = targetUrl;

       document.getElementById('setup-ui').style.display = 'none';
       document.getElementById('reboot-ui').style.display = 'block';

       setTimeout(() => pollManager(targetUrl), 6000);
     } catch (e) {
       errEl.textContent = 'Communication error while saving.';
       saveBtn.disabled = false;
       saveBtn.textContent = 'Save & Reboot';
     }
   }

   window.onload = function() { startScan(false); };
  </script>
 </body>
</html>
)rawliteral";
