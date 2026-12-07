# ORBI — Startup Guide | Update v0.04

**HQ v0.04 · Firmware OS 2.2 (ORBI_Single_22) · Windows 10/11**

Start here if you have never used ORBI. Allow internet access for the initial installation and model download. After setup, local AI and the dashboard can work offline; weather and clock synchronization need Wi-Fi.

## 1. What you need

- A Windows computer and a USB-C **data** cable.
- An assembled ORBI: Seeed XIAO ESP32-C3, 128×64 SH1106 I²C OLED and compatible digital touch sensor. See the main README for wiring. If the device is already assembled, do not change its wiring.
- The complete ORBI HQ v0.04 ZIP (distributed with the update in chat). GitHub currently contains the firmware and HQ upgrade files, not the full standalone HQ ZIP.
- [Node.js 22 LTS](https://nodejs.org/en/download), [Python 3.12](https://www.python.org/downloads/) (3.11 or newer), and optionally [Ollama for Windows](https://ollama.com/download/windows) for AI.
- [Arduino IDE](https://www.arduino.cc/en/software) if you need to upload the firmware.

Install Node and Python with their PATH/launcher options enabled. Open a new Command Prompt and check `node --version`, `npm --version` and `py --version`. For AI, check `ollama --version`. If you use a managed computer, ask the administrator for installation permission; do not bypass restrictions.

## 2. Extract the software

Right-click the HQ ZIP → Extract All. Open the extracted folder containing Start_ORBI.cmd, backend.py and package.json. Do not run from inside the ZIP. This full ZIP is already upgraded; do not run upgrade_v004.py.

## 3. Prepare the physical ORBI

Skip this section if OS 2.2 is already uploaded. Otherwise:

1. Run Download_Firmware.cmd. It downloads the pinned OS 2.2 sketch.
2. Open firmware/ORBI_Single_22/ORBI_Single_22.ino in Arduino IDE.
3. In Boards Manager install esp32 by Espressif Systems; if the package is not listed, follow the [official XIAO setup](https://wiki.seeedstudio.com/XIAO_ESP32C3_Getting_Started/).
4. In Library Manager install Adafruit SH110X, Adafruit GFX Library and ArduinoJson 7.x; accept dependencies.
5. Select XIAO_ESP32C3 and the device COM port. Enable USB CDC On Boot if available. For clock/weather, optionally set the local sketch's WIFI_NAME and WIFI_PASS to your own 2.4 GHz network; keep credentials private.
6. Verify, then Upload. If it fails, read the Arduino error before retrying. Close Serial Monitor after upload.

The new sketch is available at [OS 2.2](../firmware/ORBI_Single_22/ORBI_Single_22.ino). Keep older firmware as a backup. Full compilation and physical upload have not been verified by the project assistant.

## 4. Start HQ

Close old ORBI companions and Serial Monitor. Double-click Start_ORBI.cmd. It creates/repairs the .venv, installs Python and Node dependencies, builds the web app and starts the local backend. Keep the command window open. The browser should open automatically; if not, go to http://127.0.0.1:8765.

## 5. Connect and test

Plug ORBI in with a data cable. Select the COM port in HQ and click Connect. If unsure which port belongs to ORBI, unplug and reconnect it and compare the list. Wait for the connected status. On OS 2.2, the Meet ORBI panel should display the actual sampled OLED screen. Tap the touch sensor to open Clock or Weather and check that the preview follows. The preview is sampled, not video-rate.

## 6. Ask your first question (optional AI setup)

Open a separate CMD. Install the default model once:

```cmd
ollama pull gemma3:1b
ollama list
```

Keep Ollama running (if it is not already serving, run `ollama serve` in a separate CMD). In HQ → Ask ORBI select gemma3:1b and enter "What is photosynthesis? Answer in two sentences." Send the question. The laptop displays delivery status only; the answer appears on the physical OLED. Use Previous/Next in HQ or single/double taps on ORBI. Triple tap returns to page one; hold exits. Answer pixels are never mirrored.

## 7. Try the new features

- **Activity Sync:** enable Auto, then open a recognized app. This is opt-in. For optional background music support, run Install_Media_Support.cmd after initial HQ setup and restart HQ.
- **Face Studio:** select one of 15 emotions or restore Auto.
- **Device Monitor:** enable telemetry, then Show on ORBI. CPU, RAM, supported NVIDIA GPU and battery appear on OLED; network rates remain in HQ. Disable telemetry when no longer wanted.
- **Video Player:** choose a local browser-supported MP4/WebM, press Play on ORBI, adjust threshold/dithering. Target ~3 FPS, monochrome, no audio. Stop or hold the touch sensor to exit.

## 8. Troubleshooting

| Problem | What to check |
| --- | --- |
| node, npm or py not recognized | Install missing prerequisite with permission, then reopen CMD. |
| Setup failed | Read the command window error; confirm internet access and run Start_ORBI.cmd again. |
| No module named pip | Launcher tries ensurepip. If it still fails, rename the extracted folder's .venv to .venv_backup and rerun the launcher. |
| No COM port | Try a known data cable, reconnect, check Device Manager; seek administrator help if drivers are required. |
| Access denied / port busy | Close Serial Monitor and all older ORBI programs. |
| No handshake / limited features | Verify the correct COM port, OS 2.2 firmware and USB CDC On Boot. |
| Browser does not open | Keep the launcher window open; visit http://127.0.0.1:8765 manually. |
| AI fails | Check Ollama is running and ollama list includes gemma3:1b. |
| Weather or clock missing | Configure 2.4 GHz Wi-Fi locally in the sketch and upload again. |
| GPU unavailable | NVIDIA driver utility may be missing; unavailable is not zero. |
| No video or telemetry OLED screen | Confirm OS 2.2 capability and exit the active answer/video session before switching. |

## 9. Shutdown and future updates

Disconnect through HQ, then press Ctrl+C in the launcher window. For the next release, extract its full HQ ZIP into a new folder and follow that release's startup guide. Reflash only when required by that release; never publish Wi-Fi passwords or API keys. Do not delete your working backup until the new version is tested.

**Verification:** This guide matches the v0.04 source and scripts. Full Vite build, Arduino compilation, Windows execution and physical OLED tests are not yet verified. See [CHANGELOG.md](../CHANGELOG.md) for changes and release status.
