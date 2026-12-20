---
# ESP32 Factory Firmware Flasher
permalink: /docs/install/flash/
---
[Home]({{ '/' | relative_url }}) | [Installation]({{ '/docs/install/installation/' | relative_url }})

# TVMG Web Flasher (Factory Image)

Use this page to flash the initial **TVMG factory firmware** directly from your web browser over USB using [ESP Web Tools](https://esphome.github.io/esp-web-tools/){:target="_blank" rel="noopener noreferrer"}.

**Supported Device:** [Waveshare ESP32-S3-Relay-1CH](https://www.waveshare.com/esp32-s3-relay-1ch.htm){:target="_blank" rel="noopener noreferrer"} (`tvmg_wsrelay`)  
**Factory Image Version:** `v26.12.01` (16 MB full flash image)

---

<div style="border-left: 4px solid #d73a49; background-color: #ffeef0; color: #24292e; padding: 12px 16px; margin: 16px 0; border-radius: 4px;">
  <strong>Warning — Destructive Factory Flash:</strong><br>
  Flashing this 16 MB factory image will <strong>completely erase and overwrite all contents</strong> of the ESP32-S3 flash memory, including existing firmware, Wi-Fi credentials, configuration settings, and stored data.<br><br>
  This tool is intended for <strong>initial installation or full factory recovery only</strong>. If your device is already running TVMG, use the built-in <strong>OTA update</strong> feature to install newer firmware releases instead.
</div>

---

## Flash Device

<script
  type="module"
  src="https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module"
></script>

<div style="margin: 20px 0;">
  <esp-web-install-button
    manifest="{{ '/docs/install/firmware/manifest.json' | relative_url }}"
  >
    <button
      slot="activate"
      style="background-color: #0366d6; color: #ffffff; border: none; border-radius: 6px; padding: 12px 24px; font-size: 16px; font-weight: 600; cursor: pointer;"
    >
      Install TVMG Factory Firmware
    </button>
    <span slot="unsupported" style="color: #b31d28; font-weight: 600;">
      Your browser does not support Web Serial. Please open this page in Google Chrome, Microsoft Edge, or Mozilla Firefox on desktop (or Chrome on Android).
    </span>
    <span slot="not-allowed" style="color: #b31d28; font-weight: 600;">
      Web Serial is only available when this page is accessed over HTTPS (or localhost).
    </span>
  </esp-web-install-button>
</div>

---

## Before You Start

- **Supported Browser:** Google Chrome, Microsoft Edge, or Mozilla Firefox on desktop (or Google Chrome on Android). Safari and iOS browsers are not supported.
- **USB Cable:** Use a USB Type-C **data** cable (charge-only cables will not work).
- **Close Other Serial Tools:** Make sure no other serial monitor or flashing utility is connected to the board.

## Flashing Steps

1. Connect the **Waveshare ESP32-S3-Relay-1CH** to your computer via USB.
2. Click **Install TVMG Factory Firmware** above.
3. In the browser popup, select the serial port corresponding to the ESP32-S3 (typically shown as *USB JTAG/serial debug unit* or similar) and click **Connect**.
4. Confirm that you want to install **TVMG (Waveshare ESP32-S3 Relay 1CH)**.
5. Wait for the flash to complete. Because this writes the full 16 MB factory image, flashing may take **1–3 minutes**. **Do not disconnect the USB cable or close the browser tab** while flashing is in progress.

## Troubleshooting

- **Board not detected or fails to enter download mode:** Hold the **BOOT** button on the Waveshare board, press and release **RESET** (or plug in the USB cable while holding **BOOT**), then release **BOOT** and click **Install TVMG Factory Firmware** again.
- **Viewing boot logs:** Once flashing completes, you can select **Logs & Console** in the ESP Web Tools dialog to view the serial output from the device.

## Next Steps

After flashing finishes and the device reboots:

1. Disconnect from the flasher and connect a computer, phone, or tablet to the device's **2.4 GHz Wi-Fi Access Point** to perform initial configuration.
2. Once connected to your home Wi-Fi network, future firmware updates can be installed automatically or manually via the device's **OTA update** feature without needing USB.
3. If you have not already wired the heat pump, follow the [LG Setup]({{ '/docs/install/lg-connection' | relative_url }}) instructions.
