/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

const char wizard_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html lang="en">
 <head>
  <title>TVMG Configuration Wizard</title>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  %STYLE%
  <style>
   input[type="password"], input[type="number"], input[type="email"] {
     font-size: 12px; padding: 0 8px; border-radius: 5px; border: 1px solid #d1d5db;
     background: #fafafa; height: 26px; color: #374151; vertical-align: middle;
   }
   .ctrl-group { display: flex; gap: 6px; align-items: center; flex: 1; justify-content: flex-end; }
   .ctrl-group input[type="text"],
   .ctrl-group input[type="password"],
   .ctrl-group input[type="email"],
   .ctrl-group select { width: 230px; max-width: 100%%; }
   .ctrl-group input[type="number"] { width: 95px; }
   .hex-badge {
     display: inline-block; padding: 2px 6px; border-radius: 3px;
     background: #f3f4f6; border: 1px solid #e5e7eb;
     font-family: monospace; font-size: 11px; font-weight: 600; color: #374151;
     min-width: 44px; text-align: center;
   }
   .muted { color: #777; font-size: 11px; }
   .err-msg { color: #d32f2f; font-size: 11px; font-weight: 600; }
   details.adv-box { margin-top: 6px; padding-top: 6px; border-top: 1px dashed #e5e7eb; }
   details.adv-box summary {
     cursor: pointer; font-size: 11px; font-weight: 600; color: #666;
     user-select: none; padding: 2px 0;
   }
   .sub-section { margin-top: 4px; padding-left: 10px; border-left: 2px solid #e5e7eb; }
   .actions-bar {
     display: flex; justify-content: space-between; align-items: center;
     gap: 10px; margin-top: 8px;
   }
   /* Restart modal dialog */
   .modal-backdrop {
     position: fixed; inset: 0; background: rgba(0, 0, 0, 0.45);
     display: none; align-items: center; justify-content: center; z-index: 1000; padding: 12px;
   }
   .modal-card {
     background: #fff; border: 1px solid #ccc; border-radius: 6px;
     max-width: 420px; width: 100%%; padding: 16px;
     box-shadow: 0 8px 24px rgba(0, 0, 0, 0.2);
   }
   .modal-card h3 { margin: 0 0 8px; font-size: 1.05em; color: #222; }
   .modal-card p { margin: 0 0 12px; color: #444; line-height: 1.4; }
   .modal-actions { display: flex; justify-content: flex-end; gap: 8px; }
   @media (max-width: 560px) {
     .form-row { flex-direction: column; align-items: stretch; gap: 6px; }
     .ctrl-group { justify-content: stretch; }
     .ctrl-group input[type="text"],
     .ctrl-group input[type="password"],
     .ctrl-group input[type="email"],
     .ctrl-group select { flex: 1; width: auto; }
   }
  </style>
 </head>

 <body>
  <div class="container">
   <h2>Configuration Wizard</h2>

   <div id="wizard-ui">
    <!-- 1. Networking -->
    <fieldset>
     <legend>Networking</legend>
     <div class="form-row">
      <span class="form-label">WiFi SSID</span>
      <div class="ctrl-group">
       <input type="text" id="wifi-ssid" maxlength="79" spellcheck="false" autocomplete="off" placeholder="WiFi network name">
      </div>
     </div>
     <div class="form-row">
      <span class="form-label">WiFi Password</span>
      <div class="ctrl-group">
       <input type="password" id="wifi-pass" maxlength="79" spellcheck="false" autocomplete="new-password" placeholder="WiFi password">
       <button type="button" onclick="toggleVis('wifi-pass', this)">Show</button>
      </div>
     </div>
     <div class="form-row">
      <span class="form-label">mDNS Name</span>
      <div class="ctrl-group">
       <input type="text" id="mdns-name" maxlength="63" spellcheck="false" autocomplete="off" placeholder="tvmg">
       <span class="muted">.local</span>
      </div>
     </div>
    </fieldset>

    <!-- 2. OTA Update -->
    <fieldset>
     <legend>OTA Update</legend>
     <div class="form-row">
      <span class="form-label">Update Mode</span>
      <div class="ctrl-group">
       <select id="ota-mode" onchange="onOtaModeChange()">
        <option value="manual">Manual (default)</option>
        <option value="auto">Automatic</option>
       </select>
      </div>
     </div>
     <details class="adv-box">
      <summary>Advanced OTA Settings</summary>
      <div class="form-row" style="border:none;">
       <span class="form-label">OTA Group</span>
       <div class="ctrl-group">
        <select id="ota-group" onchange="onOtaGroupChange()">
         <option value="release">Release (default)</option>
         <option value="beta">Beta</option>
         <option value="alpha">Alpha</option>
        </select>
       </div>
      </div>
     </details>
    </fieldset>

    <!-- 3. Email -->
    <fieldset>
     <legend>Email</legend>
     <div class="form-row">
      <span class="form-label">Email Required</span>
      <div class="ctrl-group">
       <select id="email-enabled" onchange="onEmailToggle()">
        <option value="no">No (default)</option>
        <option value="yes">Yes</option>
       </select>
      </div>
     </div>
     <div id="email-details" class="sub-section" style="display:none;">
      <div class="form-row">
       <span class="form-label">SMTP Host / IP</span>
       <div class="ctrl-group">
        <input type="text" id="smtp-host" maxlength="79" spellcheck="false" placeholder="smtp.gmail.com">
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">SMTP Port</span>
       <div class="ctrl-group">
        <input type="number" id="smtp-port" min="1" max="65535" value="465">
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Sending Account</span>
       <div class="ctrl-group">
        <input type="email" id="acct-email" maxlength="79" spellcheck="false" placeholder="sender@example.com">
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Account Password</span>
       <div class="ctrl-group">
        <input type="password" id="acct-pass" maxlength="79" spellcheck="false" autocomplete="new-password" placeholder="App password">
        <button type="button" onclick="toggleVis('acct-pass', this)">Show</button>
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Receiving Email</span>
       <div class="ctrl-group">
        <input type="email" id="rcpt-email" maxlength="79" spellcheck="false" placeholder="recipient@example.com">
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Daily Update Hour</span>
       <div class="ctrl-group">
        <select id="daily-hour"></select>
       </div>
      </div>
     </div>
    </fieldset>

    <!-- 4. LG ThermaV Setup -->
    <fieldset>
     <legend>LG ThermaV Setup</legend>
     <div class="form-row">
      <span class="form-label">Active</span>
      <div class="ctrl-group">
       <select id="lg-active" onchange="onLgToggle()">
        <option value="yes">Yes (default)</option>
        <option value="no">No</option>
       </select>
      </div>
     </div>
     <div id="lg-details" class="sub-section">
      <div class="form-row">
       <span class="form-label">Model Series</span>
       <div class="ctrl-group">
        <select id="lg-series">
         <option value="3">Series 3</option>
         <option value="4" selected>Series 4 (default)</option>
        </select>
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Modbus Address</span>
       <div class="ctrl-group">
        <input type="number" id="lg-addr" min="0" max="255" value="8" oninput="updateAddrHex()">
        <span id="lg-addr-hex" class="hex-badge">0x08</span>
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Log Target Temp Changes</span>
       <div class="ctrl-group">
        <select id="lg-log-target">
         <option value="true" selected>True (default)</option>
         <option value="false">False</option>
        </select>
       </div>
      </div>
      <div class="form-row">
       <span class="form-label">Flow Rate when Inactive</span>
       <div class="ctrl-group">
        <input type="number" id="lg-flow-idle" min="0" max="100" value="0">
        <span class="muted">lpm (LG reports 5 when idle; 0 recommended)</span>
       </div>
      </div>
     </div>
    </fieldset>

    <div class="actions-bar">
     <span id="form-err" class="err-msg"></span>
     <div style="display:flex; gap:8px; align-items:center;">
      <button type="button" id="save-btn" class="primary-btn" onclick="saveAndPromptRestart()">Save &amp; Return to Manager</button>
     </div>
    </div>
   </div>

   <!-- Rebooting state -->
   <fieldset id="reboot-ui" style="display:none; text-align:center;">
    <legend>Rebooting</legend>
    <p>Configuration saved. The device is restarting to apply your settings.</p>
    <p id="reboot-status">Connecting to device... <span class="spinner"></span></p>
    <p class="muted" style="margin-top:8px;">
     Manager: <a id="manager-link" href="/manager">/manager</a>
    </p>
   </fieldset>

   <div id="last-upd">Firmware %VERSION% &copy; 2026 Peter Walton</div>
  </div>

  <!-- Restart confirmation dialog -->
  <div id="restart-modal" class="modal-backdrop">
   <div class="modal-card">
    <h3>Restart Device</h3>
    <p>Your settings have been saved. Restart the device now so the new configuration takes effect and open the Manager page?</p>
    <div class="modal-actions">
     <button type="button" onclick="goManagerWithoutReboot()">Later</button>
     <button type="button" class="primary-btn" onclick="confirmRestart()">Restart Now</button>
    </div>
   </div>
  </div>

  <script>
   let prevOtaMode = 'manual';
   let prevOtaGroup = 'release';
   let savedMdnsName = 'tvmg';

   function populateHours() {
     const sel = document.getElementById('daily-hour');
     for (let h = 0; h < 24; h++) {
       const opt = document.createElement('option');
       opt.value = String(h);
       const hh = (h < 10 ? '0' : '') + h + ':00';
       opt.textContent = h === 0 ? '00:00 (Midnight)' : hh;
       sel.appendChild(opt);
     }
     sel.value = '0';
   }

   function toggleVis(inputId, btn) {
     const inp = document.getElementById(inputId);
     if (inp.type === 'password') {
       inp.type = 'text';
       btn.textContent = 'Hide';
     } else {
       inp.type = 'password';
       btn.textContent = 'Show';
     }
   }

   function updateAddrHex() {
     const raw = parseInt(document.getElementById('lg-addr').value, 10);
     const badge = document.getElementById('lg-addr-hex');
     if (isNaN(raw) || raw < 0 || raw > 255) {
       badge.textContent = '---';
     } else {
       badge.textContent = '0x' + raw.toString(16).toUpperCase().padStart(2, '0');
     }
   }

   function onOtaModeChange() {
     const sel = document.getElementById('ota-mode');
     if (sel.value !== 'manual' && prevOtaMode === 'manual') {
       if (!confirm('Enable automatic OTA firmware updates? The device will download and install updates automatically without prompting.')) {
         sel.value = prevOtaMode;
         return;
       }
     }
     prevOtaMode = sel.value;
   }

   function onOtaGroupChange() {
     const sel = document.getElementById('ota-group');
     if (sel.value !== 'release' && sel.value !== prevOtaGroup) {
       if (!confirm('Switch OTA update group to "' + sel.value + '"? Pre-release builds may be unstable.')) {
         sel.value = prevOtaGroup;
         return;
       }
     }
     prevOtaGroup = sel.value;
   }

   function onEmailToggle() {
     const on = document.getElementById('email-enabled').value === 'yes';
     document.getElementById('email-details').style.display = on ? 'block' : 'none';
   }

   function onLgToggle() {
     const on = document.getElementById('lg-active').value === 'yes';
     document.getElementById('lg-details').style.display = on ? 'block' : 'none';
   }

   async function loadConfig() {
     try {
       const resp = await fetch('/api/wizard/config');
       const d = await resp.json();

       if (d.network) {
         document.getElementById('wifi-ssid').value = d.network.ssid || '';
         document.getElementById('wifi-pass').placeholder = d.network.hasPassword
           ? 'Leave blank to keep existing password'
           : 'WiFi password (blank if open)';
         document.getElementById('mdns-name').value = d.network.mdnsName || 'tvmg';
         savedMdnsName = d.network.mdnsName || 'tvmg';
       }

       if (d.update) {
         const mode = (d.update.mode === 'auto') ? 'auto' : 'manual';
         const grp = (d.update.group === 'alpha' || d.update.group === 'beta') ? d.update.group : 'release';
         document.getElementById('ota-mode').value = mode;
         document.getElementById('ota-group').value = grp;
         prevOtaMode = mode;
         prevOtaGroup = grp;
       }

       if (d.email) {
         document.getElementById('email-enabled').value = d.email.enabled ? 'yes' : 'no';
         document.getElementById('smtp-host').value = d.email.smtpHost || 'smtp.gmail.com';
         document.getElementById('smtp-port').value = d.email.smtpPort || 465;
         document.getElementById('acct-email').value = d.email.accountEmail || '';
         document.getElementById('acct-pass').placeholder = d.email.hasPassword
           ? 'Leave blank to keep existing password'
           : 'App password';
         document.getElementById('rcpt-email').value = d.email.recipientEmail || '';
         const hr = (typeof d.email.dailyHour === 'number' && d.email.dailyHour >= 0 && d.email.dailyHour <= 23)
           ? d.email.dailyHour : 0;
         document.getElementById('daily-hour').value = String(hr);
         onEmailToggle();
       }

       if (d.lg) {
         document.getElementById('lg-active').value = d.lg.active ? 'yes' : 'no';
         document.getElementById('lg-series').value = (d.lg.series === 3) ? '3' : '4';
         document.getElementById('lg-addr').value = (typeof d.lg.address === 'number') ? d.lg.address : 8;
         document.getElementById('lg-log-target').value = d.lg.logHeatingTargetChanges ? 'true' : 'false';
         document.getElementById('lg-flow-idle').value = (typeof d.lg.flowInNotHeating === 'number') ? d.lg.flowInNotHeating : 0;
         updateAddrHex();
         onLgToggle();
       }
     } catch (e) {
       document.getElementById('form-err').textContent = 'Failed to load current configuration.';
     }
   }

   async function saveAndPromptRestart() {
     const errEl = document.getElementById('form-err');
     const saveBtn = document.getElementById('save-btn');
     errEl.textContent = '';

     const ssid = document.getElementById('wifi-ssid').value.trim();
     const mdns = document.getElementById('mdns-name').value.trim();
     if (!ssid) { errEl.textContent = 'WiFi SSID cannot be empty.'; return; }
     if (!mdns) { errEl.textContent = 'mDNS name cannot be empty.'; return; }

     const emailEnabled = document.getElementById('email-enabled').value === 'yes';
     const smtpPort = parseInt(document.getElementById('smtp-port').value, 10);
     if (emailEnabled && (isNaN(smtpPort) || smtpPort < 1 || smtpPort > 65535)) {
       errEl.textContent = 'SMTP port must be between 1 and 65535.';
       return;
     }

     const lgActive = document.getElementById('lg-active').value === 'yes';
     const lgAddr = parseInt(document.getElementById('lg-addr').value, 10);
     const lgFlow = parseInt(document.getElementById('lg-flow-idle').value, 10);
     if (lgActive && (isNaN(lgAddr) || lgAddr < 0 || lgAddr > 255)) {
       errEl.textContent = 'LG Modbus address must be between 0 and 255.';
       return;
     }
     if (lgActive && (isNaN(lgFlow) || lgFlow < 0 || lgFlow > 100)) {
       errEl.textContent = 'Flow rate when inactive must be between 0 and 100.';
       return;
     }

     const payload = {
       network: {
         ssid: ssid,
         password: document.getElementById('wifi-pass').value,
         mdnsName: mdns
       },
       update: {
         mode: document.getElementById('ota-mode').value,
         group: document.getElementById('ota-group').value
       },
       email: {
         enabled: emailEnabled,
         smtpHost: document.getElementById('smtp-host').value.trim(),
         smtpPort: isNaN(smtpPort) ? 465 : smtpPort,
         accountEmail: document.getElementById('acct-email').value.trim(),
         accountPassword: document.getElementById('acct-pass').value,
         recipientEmail: document.getElementById('rcpt-email').value.trim(),
         dailyHour: parseInt(document.getElementById('daily-hour').value, 10) || 0
       },
       lg: {
         active: lgActive,
         series: parseInt(document.getElementById('lg-series').value, 10) || 4,
         address: isNaN(lgAddr) ? 8 : lgAddr,
         logHeatingTargetChanges: document.getElementById('lg-log-target').value === 'true',
         flowInNotHeating: isNaN(lgFlow) ? 0 : lgFlow
       }
     };

     saveBtn.disabled = true;
     saveBtn.textContent = 'Saving...';

     try {
       const resp = await fetch('/api/wizard/save', {
         method: 'POST',
         headers: { 'Content-Type': 'application/json' },
         body: JSON.stringify(payload)
       });
       const res = await resp.json();
       if (!resp.ok || !res.success) {
         errEl.textContent = res.message || 'Failed to save configuration.';
         saveBtn.disabled = false;
         saveBtn.textContent = 'Save & Return to Manager';
         return;
       }

       savedMdnsName = res.mdnsName || mdns;
       saveBtn.disabled = false;
       saveBtn.textContent = 'Save & Return to Manager';
       document.getElementById('restart-modal').style.display = 'flex';
     } catch (e) {
       errEl.textContent = 'Communication error while saving.';
       saveBtn.disabled = false;
       saveBtn.textContent = 'Save & Return to Manager';
     }
   }

   function goManagerWithoutReboot() {
     window.location.href = '/manager';
   }

   function pingManager(targetUrl) {
     fetch(targetUrl, { mode: 'no-cors' })
       .then(() => {
         document.getElementById('reboot-status').innerHTML = 'System online! Redirecting...';
         setTimeout(() => { window.location.href = targetUrl; }, 1000);
       })
       .catch(() => {
         setTimeout(() => pingManager(targetUrl), 2000);
       });
   }

   function confirmRestart() {
     document.getElementById('restart-modal').style.display = 'none';
     document.getElementById('wizard-ui').style.display = 'none';
     document.getElementById('reboot-ui').style.display = 'block';

     // If accessed via an mDNS hostname and user changed mDNS name, point to new .local URL
     let targetUrl = '/manager';
     if (window.location.hostname.endsWith('.local') && savedMdnsName) {
       const expectedHost = savedMdnsName + '.local';
       if (window.location.hostname.toLowerCase() !== expectedHost.toLowerCase()) {
         targetUrl = 'http://' + expectedHost + '/manager';
       }
     }

     const link = document.getElementById('manager-link');
     link.href = targetUrl;
     link.textContent = targetUrl;

     fetch('/reboot', { method: 'POST' }).catch(() => {});
     setTimeout(() => pingManager(targetUrl), 5000);
   }

   window.onload = function() {
     populateHours();
     updateAddrHex();
     loadConfig();
   };
  </script>
 </body>
</html>
)rawliteral";
