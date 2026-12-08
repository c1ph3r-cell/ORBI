# ORBI v0.05 — Beginner Startup Guide

**HQ v0.05 · Firmware OS 2.4 · Windows 10/11**

1. If new to ORBI, install [Python 3.12](https://www.python.org/downloads/), [Node.js 22 LTS](https://nodejs.org/en/download), and [Arduino IDE](https://www.arduino.cc/en/software). See the [original beginner guide](STARTUP_v0.04.md) for wiring and prerequisites. Existing users can skip prerequisite installation. Use a USB-C data cable.
2. Extract the complete v0.05 HQ ZIP distributed in chat into a new folder. Keep v0.04.1 as a backup. Close old HQ and Serial Monitor.
3. Run Download_Firmware.cmd, or open [OS 2.4](../firmware/ORBI_Single_24/ORBI_Single_24.ino) in Arduino IDE. Install ESP32 board support, Adafruit SH110X, Adafruit GFX, and ArduinoJson 7.x if missing. Select XIAO ESP32C3, correct COM port and USB CDC On Boot. Restore local 2.4 GHz Wi-Fi credentials if needed, verify and upload. Reflash required; wiring unchanged.
4. Close Serial Monitor. Run Start_ORBI.cmd. Keep its command window open. Visit http://127.0.0.1:8765 if the browser doesn't open. Select COM port, Connect and check OS 2.4 in Device Monitor.
5. Return to the face and open **Idle Studio**. Set 10 seconds and choose Random, Uh oh!, Ummmm..., or Shy. Click **Enable / Save idle settings**.
6. Choose a local PNG/JPEG/WebP image or supported MP4/WebM video. Select threshold and dithering before upload. Video uses up to the first 15 seconds, sampled at 2 FPS and played as a silent loop at the rate USB permits. Maximum source file 100 MB; GIF is treated as a static image. Click **Test screensaver now** or wait for the timeout.
7. Touch once and release: sleeping face. Touch again and release: wake reaction, then regular face after about 1.6 seconds. HQ mirrors the physical screen; AI answers are still private.
8. Set a longer timeout for daily use. Use Disable to turn off the feature, or Use built-in screensaver to replace the media with the moving moon animation.

## Notes and troubleshooting

- Idle timer runs only on the face and does not interrupt other menus or active AI thinking. The touch sensor needs two distinct presses; release between them.
- Local converted media and settings are stored in `.orbi_idle.json` in the HQ folder. The browser tab can close, but HQ backend and USB must remain connected for custom media. When communication stops while powered, the firmware falls back to its built-in animation. After a power cycle reconnect HQ to apply settings. Do not publish the local media file.
- If Idle Studio doesn't work, check firmware OS 2.4, enable/save idle settings, return to face and check the stored frame count. For video decoding try a short H.264 MP4 or WebM.
- For prior features and troubleshooting see [v0.04.1 startup guide](STARTUP_v0.04.1.md). Use the new v0.05 firmware and HQ ZIP.
- To shut down, disconnect and press Ctrl+C in the HQ launcher. Keep the prior working installation.

**Verification:** User reported v0.04.1 system checks passed. 29 simulated backend tests, Python syntax and TypeScript transpilation checks passed for v0.05. Full Vite build, Arduino compilation and physical v0.05 wake/media testing remain pending. GitHub contains firmware and documentation; complete integrated HQ source is distributed in the ZIP.
