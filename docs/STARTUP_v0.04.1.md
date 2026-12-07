# ORBI Startup Guide — Update v0.04.1
Firmware OS 2.3, Windows HQ v0.04.1. This is a video playback hotfix, not the planned Automation Studio release.

1. Install Node.js 22 LTS, Python 3.11+ and Arduino IDE if not already installed. Ollama is optional for AI, not required for video.
2. Extract the complete v0.04.1 HQ ZIP supplied in chat into a new folder. Close all old HQ instances and Arduino Serial Monitor.
3. Run Download_Firmware.cmd or open [OS 2.3](../firmware/ORBI_Single_23/ORBI_Single_23.ino) in Arduino IDE. Select XIAO ESP32C3, the correct COM port and USB CDC On Boot. Install Adafruit SH110X, Adafruit GFX and ArduinoJson 7.x if needed. Restore your local Wi-Fi settings if desired; keep credentials private. Verify and upload. No wiring changes.
4. Close Serial Monitor; run Start_ORBI.cmd. Open http://127.0.0.1:8765 if HQ does not open automatically.
5. Select the COM port and Connect. Open Video Player. The status should identify OS 2.3 and the confirmed frame count.
6. Click **Test OLED pattern**. Look for a checkerboard on the actual OLED and one confirmed frame. The test stops automatically after roughly 15 seconds. If it fails, record the exact HQ error and whether the physical device enters video mode.
7. Press Stop, select a local H.264 MP4 or WebM, then click **Play on ORBI** (not merely the laptop video controls). Keep the player page open. Use threshold/dithering/invert if the image is hard to see. Video is silent and low-frame-rate.
8. If no COM port appears, try a USB data cable; if the port is busy, close old HQ/Serial Monitor. If the test works but the clip does not, confirm that the browser itself plays the file. If the counter fails to increment, report the acknowledgement error.
9. For other features, see [v0.04 beginner guide](STARTUP_v0.04.md); use OS 2.3 and the new HQ package instead of the older release.

The full HQ ZIP is supplied in chat; the repository contains firmware and release documentation, not the complete standalone hotfix HQ package. 21 mock backend tests and TypeScript syntax checks passed. Physical playback, Arduino compilation and full Vite build remain unverified.
