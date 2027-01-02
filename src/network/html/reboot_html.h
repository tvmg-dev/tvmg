/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

const char reboot_html[]  = R"rawliteral(
<!DOCTYPE HTML>
<html lang="en">
 <head>
  <title>Rebooting</title>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  %STYLE%

  <script>
   function pingServer() {
     fetch('/manager', { mode: 'no-cors' })
      .then(() => {
        document.getElementById('status').innerHTML = "System online! Redirecting...";
        setTimeout(() => { window.location.href = "/manager"; }, 1000);
      })
      .catch(() => { setTimeout(pingServer, 2000); });
   }
   window.onload = function() { setTimeout(pingServer, 5000); };
  </script>
 </head>
 <body>
  <div class="container">
   <fieldset>
    <h2>Rebooting</h2>
    <p>The device is restarting to apply changes.</p>
    <div id="status">
     Connecting to device <div class="spinner"></div>
    </div>
    <div style="display:none">%VERSION%</div>
   </fieldset>
  </div>
 </body>
</html>
)rawliteral";

const char reset_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html lang="en">
 <head>
  <title>Factory Reset</title>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  %STYLE%
 </head>
 <body>
  <div class="container">
   <fieldset style="text-align:center;">
    <legend>Factory Reset</legend>
    <h2>Resetting to Defaults</h2>
    <p>Default configuration files are being restored and the device is restarting into Access Point mode.</p>
    <p>Connect your phone or tablet to the <b>ThermaV-Monitor</b> WiFi network and follow the sign-in prompt (or open <b>http://192.168.4.1/wifi</b>) to configure the device.</p>
   </fieldset>
   <div id="last-upd">Firmware %VERSION% &copy; 2026 Peter Walton</div>
  </div>
 </body>
</html>
)rawliteral";
