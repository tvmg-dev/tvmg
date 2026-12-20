---
# ESP32 Factory Firmware Flasher
permalink: /docs/install/flash/
---
[← Installation]({{ '/docs/install/installation/' | relative_url }})

# TVMG Web Flasher (Factory Image)

Use this page to flash the initial **TVMG factory firmware** directly from your web browser over USB using [esptool-js](https://github.com/espressif/esptool-js){:target="_blank" rel="noopener noreferrer"} and the browser's Web Serial API.

**Supported Device:** [Waveshare ESP32-S3-Relay-1CH](https://www.waveshare.com/esp32-s3-relay-1ch.htm){:target="_blank" rel="noopener noreferrer"} (`tvmg_wsrelay`)  
**Factory Image Version:** <code id="fw-version">v26.12.01</code> (16 MB full flash image)

---

<div style="border-left: 4px solid #d73a49; background-color: #ffeef0; color: #24292e; padding: 12px 16px; margin: 16px 0; border-radius: 4px;">
  <strong>Warning — Destructive Factory Flash:</strong><br>
  Flashing this 16 MB factory image will <strong>completely erase and overwrite all contents</strong> of the ESP32-S3 flash memory, including existing firmware, Wi-Fi credentials, configuration settings, and stored data.<br><br>
  This tool is intended for <strong>initial installation or full factory recovery only</strong>. If your device is already running TVMG, use the built-in <strong>OTA update</strong> feature to install newer firmware releases instead.
</div>

---

## Flash Device

<div id="flasher-unsupported" style="display: none; border-left: 4px solid #b31d28; background-color: #ffeef0; color: #b31d28; padding: 12px 16px; margin: 16px 0; border-radius: 4px; font-weight: 600;"></div>

<div id="flasher-ui" style="margin: 16px 0;">
  <div style="display: flex; flex-wrap: wrap; gap: 10px; align-items: center; margin-bottom: 14px;">
    <button
      id="btn-flash"
      type="button"
      style="background-color: #0366d6; color: #ffffff; border: none; border-radius: 6px; padding: 11px 22px; font-size: 15px; font-weight: 600; cursor: pointer;"
    >
      Install TVMG Factory Firmware
    </button>
    <button
      id="btn-monitor"
      type="button"
      style="background-color: #24292e; color: #ffffff; border: none; border-radius: 6px; padding: 11px 16px; font-size: 14px; font-weight: 600; cursor: pointer;"
    >
      Serial Monitor
    </button>
    <button
      id="btn-clear"
      type="button"
      style="background-color: #f6f8fa; color: #24292e; border: 1px solid #d1d5da; border-radius: 6px; padding: 10px 14px; font-size: 14px; cursor: pointer;"
    >
      Clear Logs
    </button>
    <label style="font-size: 14px; margin-left: auto; display: flex; align-items: center; gap: 6px;">
      Baud rate:
      <select id="baud-select" style="padding: 6px 8px; border-radius: 4px; border: 1px solid #d1d5da; font-size: 14px;">
        <option value="921600" selected>921600 (fastest)</option>
        <option value="460800">460800</option>
        <option value="115200">115200 (fallback)</option>
      </select>
    </label>
  </div>

  <div id="status-bar" style="font-size: 14px; font-weight: 600; margin-bottom: 6px; color: #24292e;">
    Ready. Connect your Waveshare ESP32-S3-Relay-1CH via USB and click Install.
  </div>

  <div style="width: 100%; height: 14px; background-color: #e1e4e8; border-radius: 7px; overflow: hidden; margin-bottom: 14px;">
    <div id="progress-fill" style="width: 0%; height: 100%; background-color: #0366d6; transition: width 0.15s ease;"></div>
  </div>

  <pre
    id="flash-log"
    style="background-color: #0d1117; color: #c9d1d9; font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace; font-size: 12px; line-height: 1.45; padding: 12px; border-radius: 6px; height: 320px; overflow-y: auto; white-space: pre-wrap; word-break: break-word; margin: 0;"
  ></pre>
</div>

<script type="module">
  import { ESPLoader, Transport } from "https://unpkg.com/esptool-js@0.7.1/bundle.js";

  const MANIFEST_URL = "{{ '/docs/install/firmware/manifest.json' | relative_url }}";

  const unsupportedEl = document.getElementById("flasher-unsupported");
  const uiEl = document.getElementById("flasher-ui");
  const btnFlash = document.getElementById("btn-flash");
  const btnMonitor = document.getElementById("btn-monitor");
  const btnClear = document.getElementById("btn-clear");
  const baudSelect = document.getElementById("baud-select");
  const statusEl = document.getElementById("status-bar");
  const progressFill = document.getElementById("progress-fill");
  const logEl = document.getElementById("flash-log");
  const fwVersionEl = document.getElementById("fw-version");

  let busy = false;
  let monitorPort = null;
  let monitorReader = null;
  let monitorActive = false;

  if (!window.isSecureContext) {
    unsupportedEl.textContent = "Web Serial is only available when this page is accessed over HTTPS (or localhost).";
    unsupportedEl.style.display = "block";
    uiEl.style.display = "none";
  } else if (!("serial" in navigator)) {
    unsupportedEl.textContent = "Your browser does not support Web Serial. Please open this page in Google Chrome, Microsoft Edge, or Mozilla Firefox on desktop (or Chrome on Android).";
    unsupportedEl.style.display = "block";
    uiEl.style.display = "none";
  }

  function timestamp() {
    return new Date().toLocaleTimeString("en-GB", { hour12: false });
  }

  function appendRaw(text) {
    logEl.textContent += text;
    logEl.scrollTop = logEl.scrollHeight;
  }

  function logLine(msg) {
    appendRaw(`[${timestamp()}] ${msg}\n`);
  }

  function setStatus(msg, pct = null, color = "#0366d6") {
    statusEl.textContent = msg;
    if (pct !== null) {
      const clamped = Math.max(0, Math.min(100, pct));
      progressFill.style.width = `${clamped}%`;
      progressFill.style.backgroundColor = color;
    }
  }

  function setControlsDisabled(disabled) {
    btnFlash.disabled = disabled;
    btnFlash.style.opacity = disabled ? "0.6" : "1";
    btnFlash.style.cursor = disabled ? "not-allowed" : "pointer";
    baudSelect.disabled = disabled;
  }

  const espTerminal = {
    clean() {
      logEl.textContent = "";
    },
    writeLine(data) {
      appendRaw(`${data}\n`);
    },
    write(data) {
      appendRaw(data);
    },
  };

  async function loadManifest() {
    const resp = await fetch(MANIFEST_URL, { cache: "no-cache" });
    if (!resp.ok) {
      throw new Error(`Failed to fetch manifest (${resp.status})`);
    }
    const manifest = await resp.json();
    if (manifest.version) {
      fwVersionEl.textContent = manifest.version;
    }
    return manifest;
  }

  async function downloadWithProgress(url, label) {
    const resp = await fetch(url, { cache: "no-cache" });
    if (!resp.ok) {
      throw new Error(`Failed to download ${label} (HTTP ${resp.status})`);
    }
    const contentLength = Number(resp.headers.get("Content-Length") || 0);
    const isEncoded = Boolean(resp.headers.get("Content-Encoding"));
    const knownTotal = !isEncoded && contentLength > 0 ? contentLength : 0;

    if (!resp.body) {
      const buf = new Uint8Array(await resp.arrayBuffer());
      logLine(`Downloaded ${label} (${(buf.length / (1024 * 1024)).toFixed(2)} MB)`);
      return buf;
    }

    const reader = resp.body.getReader();
    const chunks = [];
    let received = 0;
    let lastLoggedPct = -1;
    let lastLoggedMB = 0;

    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      chunks.push(value);
      received += value.length;

      const receivedMB = received / (1024 * 1024);
      if (knownTotal && received <= knownTotal) {
        const pct = Math.floor((received / knownTotal) * 100);
        setStatus(
          `Downloading ${label}: ${receivedMB.toFixed(2)} / ${(knownTotal / (1024 * 1024)).toFixed(2)} MB (${pct}%)`,
          pct
        );
        if (pct >= lastLoggedPct + 25) {
          lastLoggedPct = pct;
          logLine(`Download ${pct}% (${receivedMB.toFixed(2)} MB)`);
        }
      } else {
        setStatus(`Downloading ${label}: ${receivedMB.toFixed(2)} MB...`, 100);
        if (receivedMB >= lastLoggedMB + 4) {
          lastLoggedMB = Math.floor(receivedMB);
          logLine(`Downloaded ${receivedMB.toFixed(2)} MB...`);
        }
      }
    }

    const result = new Uint8Array(received);
    let offset = 0;
    for (const chunk of chunks) {
      result.set(chunk, offset);
      offset += chunk.length;
    }
    logLine(`Download complete: ${(received / (1024 * 1024)).toFixed(2)} MB`);
    return result;
  }

  async function stopMonitor() {
    monitorActive = false;
    try {
      if (monitorReader) {
        await monitorReader.cancel();
        monitorReader.releaseLock();
        monitorReader = null;
      }
    } catch (_) {}
    try {
      if (monitorPort) {
        await monitorPort.close();
        monitorPort = null;
      }
    } catch (_) {}
    btnMonitor.textContent = "Serial Monitor";
    btnMonitor.style.backgroundColor = "#24292e";
    if (!busy) {
      setControlsDisabled(false);
    }
  }

  btnClear.addEventListener("click", () => {
    logEl.textContent = "";
  });

  btnMonitor.addEventListener("click", async () => {
    if (busy) return;
    if (monitorActive) {
      logLine("Stopping serial monitor...");
      await stopMonitor();
      setStatus("Serial monitor stopped.");
      return;
    }

    try {
      monitorPort = await navigator.serial.requestPort();
      await monitorPort.open({ baudRate: 115200 });
      monitorActive = true;
      setControlsDisabled(true);
      btnMonitor.textContent = "Stop Monitor";
      btnMonitor.style.backgroundColor = "#d73a49";
      setStatus("Serial monitor connected at 115200 baud.");
      logLine("Serial monitor connected (115200 baud).");

      const decoder = new TextDecoderStream();
      monitorPort.readable.pipeTo(decoder.writable).catch(() => {});
      monitorReader = decoder.readable.getReader();

      while (monitorActive) {
        const { value, done } = await monitorReader.read();
        if (done) break;
        if (value) appendRaw(value);
      }
    } catch (err) {
      if (err.name !== "NotFoundError") {
        logLine(`Serial monitor error: ${err.message}`);
        setStatus(`Serial monitor error: ${err.message}`, null, "#d73a49");
      }
    } finally {
      await stopMonitor();
    }
  });

  btnFlash.addEventListener("click", async () => {
    if (busy) return;
    if (monitorActive) {
      await stopMonitor();
    }

    let manifest;
    try {
      manifest = await loadManifest();
    } catch (err) {
      logLine(`Error: ${err.message}`);
      setStatus(err.message, 0, "#d73a49");
      return;
    }

    const ok = window.confirm(
      `WARNING: Flashing ${manifest.name} (${manifest.version}) will completely ERASE and OVERWRITE all firmware, Wi-Fi credentials, configuration, and data on the connected ESP32-S3.\n\nContinue?`
    );
    if (!ok) return;

    let port;
    try {
      port = await navigator.serial.requestPort();
    } catch (err) {
      if (err.name !== "NotFoundError") {
        logLine(`Port selection error: ${err.message}`);
      }
      return;
    }

    busy = true;
    setControlsDisabled(true);
    btnMonitor.disabled = true;

    let transport = null;
    let eraseTimer = null;
    const totalStart = performance.now();

    try {
      const baudrate = Number(baudSelect.value);
      logLine(`Starting factory flash for ${manifest.name} (${manifest.version}) at ${baudrate} baud...`);
      setStatus("Connecting to ESP32-S3 bootloader...", 0);

      transport = new Transport(port, false);
      const esploader = new ESPLoader({
        transport,
        baudrate,
        romBaudrate: 115200,
        terminal: espTerminal,
      });

      const chipDesc = await esploader.main();
      const chipFamily = esploader.chip.CHIP_NAME;
      await esploader.flashId();
      logLine(`Connected to chip: ${chipDesc} (family: ${chipFamily})`);

      const build = manifest.builds.find((b) => b.chipFamily === chipFamily);
      if (!build) {
        throw new Error(`Connected chip "${chipFamily}" does not match supported target (${manifest.builds.map((b) => b.chipFamily).join(", ")}).`);
      }

      const manifestAbsUrl = new URL(MANIFEST_URL, window.location.href).toString();
      const fileArray = [];
      let totalBytes = 0;

      for (const part of build.parts) {
        const partUrl = new URL(part.path, manifestAbsUrl).toString();
        logLine(`Downloading ${part.path}...`);
        const data = await downloadWithProgress(partUrl, part.path);
        fileArray.push({ data, address: part.offset });
        totalBytes += data.length;
      }

      logLine("Erasing entire flash memory (this typically takes 30–60 seconds on 16 MB flash)...");
      const eraseStart = performance.now();
      setStatus("Erasing 16 MB flash... 0s elapsed", 0, "#e36209");
      eraseTimer = setInterval(() => {
        const secs = Math.floor((performance.now() - eraseStart) / 1000);
        setStatus(`Erasing 16 MB flash... ${secs}s elapsed`, 100, "#e36209");
      }, 1000);

      await esploader.eraseFlash();
      clearInterval(eraseTimer);
      eraseTimer = null;
      const eraseSecs = ((performance.now() - eraseStart) / 1000).toFixed(1);
      logLine(`Flash erase complete in ${eraseSecs}s.`);

      logLine(`Writing ${(totalBytes / (1024 * 1024)).toFixed(2)} MB to flash (compressed)...`);
      const writeStart = performance.now();
      let lastLogPct = -1;
      let bytesCompleted = 0;

      await esploader.writeFlash({
        fileArray,
        flashSize: "keep",
        flashMode: "keep",
        flashFreq: "keep",
        eraseAll: false,
        compress: true,
        reportProgress(fileIndex, written, total) {
          const partSize = fileArray[fileIndex].data.length;
          const partWritten = (written / total) * partSize;
          const currentBytes = bytesCompleted + partWritten;
          const pct = Math.floor((currentBytes / totalBytes) * 100);
          const elapsed = Math.max((performance.now() - writeStart) / 1000, 0.1);
          const speedKBs = (currentBytes / 1024 / elapsed).toFixed(0);

          setStatus(
            `Writing flash: ${pct}% (${(currentBytes / (1024 * 1024)).toFixed(2)} / ${(totalBytes / (1024 * 1024)).toFixed(2)} MB — ${speedKBs} KB/s)`,
            pct,
            "#0366d6"
          );

          if (pct >= lastLogPct + 10) {
            lastLogPct = pct;
            logLine(`Writing: ${pct}% (${elapsed.toFixed(1)}s elapsed, ~${speedKBs} KB/s effective)`);
          }

          if (written === total) {
            bytesCompleted += partSize;
          }
        },
      });

      const writeSecs = ((performance.now() - writeStart) / 1000).toFixed(1);
      logLine(`Write & verification complete in ${writeSecs}s. Rebooting device...`);
      setStatus("Rebooting device...", 100, "#28a745");

      await transport.setRTS(true);
      await new Promise((r) => setTimeout(r, 100));
      await esploader.after("hard_reset");
      await transport.disconnect();
      transport = null;

      const totalSecs = ((performance.now() - totalStart) / 1000).toFixed(1);
      logLine(`Factory installation complete in ${totalSecs}s! Device has rebooted.`);
      setStatus(`Installation complete (${totalSecs}s). Click "Serial Monitor" to view boot logs.`, 100, "#28a745");
    } catch (err) {
      if (eraseTimer) {
        clearInterval(eraseTimer);
        eraseTimer = null;
      }
      logLine(`ERROR: ${err.message || err}`);
      setStatus(`Installation failed: ${err.message || err}`, null, "#d73a49");
      try {
        if (transport) {
          await transport.disconnect();
        }
      } catch (_) {}
    } finally {
      busy = false;
      setControlsDisabled(false);
      btnMonitor.disabled = false;
    }
  });

  // Preload manifest version label on page load
  loadManifest().catch(() => {});
</script>

---

## Before You Start

- **Supported Browser:** Google Chrome, Microsoft Edge, or Mozilla Firefox on desktop (or Google Chrome on Android). Safari and iOS browsers are not supported.
- **USB Cable:** Use a USB Type-C **data** cable (charge-only cables will not work).
- **Close Other Serial Tools:** Make sure no other serial monitor or flashing utility is connected to the board.

## Flashing Steps

1. Connect the **Waveshare ESP32-S3-Relay-1CH** to your computer via USB.
2. Click **Install TVMG Factory Firmware** above and confirm the destructive flash warning.
3. In the browser popup, select the serial port corresponding to the ESP32-S3 (typically shown as *USB JTAG/serial debug unit* or similar) and click **Connect**.
4. Watch the progress bar and live log output as the tool downloads the 16 MB factory image, erases flash, writes and verifies the image, and reboots the board. **Do not disconnect the USB cable or close the browser tab** while flashing is in progress.

## Troubleshooting

- **Board not detected or fails to enter download mode:** Hold the **BOOT** button on the Waveshare board, press and release **RESET** (or plug in the USB cable while holding **BOOT**), then release **BOOT** and click **Install TVMG Factory Firmware** again.
- **Transfer errors at high speed:** Select a lower baud rate (e.g. `460800` or `115200`) from the dropdown and retry.
- **Viewing boot logs:** Once flashing completes, click **Serial Monitor** to watch the device's 115200-baud boot output directly in the log console.

## Next Steps

After flashing finishes and the device reboots:

1. Connect a computer, phone, or tablet to the device's **2.4 GHz Wi-Fi Access Point** to perform initial configuration.
2. Once connected to your home Wi-Fi network, future firmware updates can be installed automatically or manually via the device's **OTA update** feature without needing USB.
3. If you have not already wired the heat pump, follow the [LG Setup]({{ '/docs/install/lg-connection/' | relative_url }}) instructions.

[Next: TVMG Commissioning →]({{ '/docs/install/commissioning/' | relative_url }})
