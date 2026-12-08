![ORBI desk companion and its headphone face](assets/orbi-hero.svg)

ORBI is a palm-sized desk companion with a 1.3-inch OLED face. Double-tap its touch pad and hearts float up. Start music on a connected Windows laptop and it puts on headphones. Ask a question in the desktop app and ORBI displays the answer one page at a time.

[Legacy Windows companion v13](downloads/ORBI_Desktop_13.zip?raw=true) · [Build ORBI](#build-orbi) · [Wire the modules](#wiring) · [Connect your computer](#desktop-companion) · [Learn the gestures](#touch-controls)

## Update v0.05 — Idle Studio & Wake Animations

**Latest development release: v0.05 · firmware OS 2.4**

| Added | Changed | Removed / replaced |
| --- | --- | --- |
| Configurable idle timeout, uploaded monochrome wallpaper/video loop, built-in moving moon | First touch shows sleeping face; second shows Uh oh, Ummmm or Shy, then regular face | No existing features intentionally removed |
| Local media storage and selectable wake reactions | Meet ORBI mirrors screensaver and wake states | Automation Studio milestone deferred to v0.06 |
| Acknowledged idle frames using the video hotfix transport | Idle applies to face only; AI responses remain private | — |

[OS 2.4 firmware](firmware/ORBI_Single_24/ORBI_Single_24.ino) · [Beginner Startup Guide v0.05](docs/STARTUP_v0.05.md) · [Full changelog](CHANGELOG.md)

Use the full v0.05 HQ ZIP distributed in chat and reflash OS 2.4. Upload an image or short video via Idle Studio. Custom media is local and needs HQ running; the built-in screensaver works after loss of USB communication while powered. Reconnect HQ after power cycle. Video loops use at most the first 15 seconds, sampled at 2 FPS, actual playback speed depends on USB.

User reported all v0.04.1 system tests passed. 29 mock backend tests and syntax checks passed for v0.05; full Vite build, Arduino compilation and physical v0.05 testing remain unverified.

## Update v0.04.1 — Video Playback Hotfix

**Previous development release: v0.04.1 · firmware OS 2.3**

- **Added:** Checkerboard test, confirmed frame count, video-mode and chunk acknowledgements.
- **Changed:** Smaller acknowledged USB packets; frame rate depends on throughput.
- **Replaced:** Single unacknowledged frame transfer on compatible firmware. AI answer privacy and other features remain.

[OS 2.3 firmware](firmware/ORBI_Single_23/ORBI_Single_23.ino) · [Beginner Startup Guide v0.04.1](docs/STARTUP_v0.04.1.md) · [Full changelog](CHANGELOG.md)

Use the full v0.04.1 HQ hotfix ZIP distributed in chat. The old v0.04 HQ upgrade scripts are not the hotfix. Reflash OS 2.3 and test the checkerboard before playing a video.

21 mock backend tests and TypeScript syntax validation passed. Physical video playback, Arduino compile and full Vite build remain unverified.

## Update v0.04 — Emotion Engine 2 + Live Laptop Telemetry

**Previous development release:** v0.04 · firmware OS 2.2

| Added | Changed | Removed / replaced |
| --- | --- | --- |
| Spring-based gaze and blink-style transitions | HQ Face Studio can select all 15 existing moods | Instant standard-eye mood changes |
| CPU, RAM, NVIDIA GPU, battery and network telemetry (opt-in) | Meet ORBI mirrors the new laptop status screen | Old restriction to desktop activity presets on compatible firmware |
| Numeric OLED status bars and thinking dots | Release labels now tracked in the changelog | No existing gameplay, weather, video or AI features intentionally removed |

**Firmware:** [ORBI OS 2.2](firmware/ORBI_Single_22/ORBI_Single_22.ino). **HQ upgrade source:** [v0.04 upgrade](hq/updates/v0.04/upgrade_v004.py) and [telemetry sampler](hq/updates/v0.04/laptop_telemetry.py). The full standalone HQ ZIP is distributed in chat; these two files apply the upgrade to the previously distributed v0.03 HQ source. Copy both into the extracted v0.03 folder, run `py -3 upgrade_v004.py` once, then run `Start_ORBI.cmd`. The old desktop folder below is not the React HQ application.

### New to ORBI?

[Beginner Startup Guide — Update v0.04](docs/STARTUP_v0.04.md): prerequisites, firmware upload, first launch, AI setup, troubleshooting and upgrade instructions.

**Release documentation standard:** Every future update must include a version-specific beginner startup guide, prerequisites, first-run instructions, whether firmware reflash is required, feature tests, troubleshooting, and a changelog with Added / Changed / Removed and verification status. Include the guide in the full HQ package and link it from this README.

### Previous updates

| Release | Main additions | Firmware |
| --- | --- | --- |
| **Update v0.03** | Full OLED menu mirroring (except answers), monochrome local video player | [OS 2.1](firmware/ORBI_Single_21/ORBI_Single_21.ino) |
| **Update v0.02** | Live face pixels, delivery acknowledgements, thinking and triple-tap | [OS 2.0](firmware/ORBI_Single_20/ORBI_Single_20.ino) |
| **Update v0.01** | HQ foundation, OLED-only AI, response page navigation | [v12](firmware/ORBI_Single_12/ORBI_Single_12.ino) |

[Full changelog — Added / Changed / Removed](CHANGELOG.md)

Telemetry is opt-in, sampled locally; missing values are shown as unavailable. AI answers are never mirrored in HQ. The live OLED display is not a separate face animation.

## Meet the faces

![The 15 selectable ORBI expressions, from neutral and curious to starstruck and nervous](assets/face-gallery.svg)

Hold the touch pad on the Face screen to cycle moods. In Auto, the eyes glance around by themselves. The gallery and desktop illustrations use drawing commands from the v12 firmware, colorized here for the README. The physical OLED renders in monochrome.

## Wiring

![Labeled circuit diagram of the OLED, XIAO and touch module sharing 3.3 V and ground](assets/wiring.svg)

| XIAO pin | Connect to |
| --- | --- |
| 3V3 | OLED VCC and touch VCC |
| GND | OLED GND and touch GND |
| D4 / GPIO6 | OLED SDA |
| D5 / GPIO7 | OLED SCL |
| D2 / GPIO4 | Touch OUT or SIG |

Use a Seeed Studio XIAO ESP32C3, a four-pin 128 × 64 SH1106 I²C OLED and a 3.3 V-compatible active-high digital touch module. USB-C supplies power and carries desktop messages. [Seeed pinout](https://wiki.seeedstudio.com/XIAO_ESP32C3_Getting_Started/)

## Build ORBI

1. Open [ORBI_Single_24.ino](firmware/ORBI_Single_24/ORBI_Single_24.ino) in Arduino IDE. Install the **esp32 by Espressif Systems** board package and select **XIAO_ESP32C3**.
2. Install **Adafruit SH110X**, **Adafruit GFX Library** and **ArduinoJson 7.x**. Accept library dependencies when prompted.
3. For weather and clock sync, enter a 2.4 GHz network in the local sketch's `WIFI_NAME` and `WIFI_PASS` fields. Keep those values private. Blank credentials support offline faces, games and the focus timer.
4. Enable **USB CDC On Boot** when available. Select the board's COM port, verify and upload. If the application exceeds the default partition, the XIAO board menu offers **Minimal SPIFFS (1.9MB APP with OTA)**.
5. Try a double tap on the face. Floating hearts confirm that the touch input reaches the sketch.

## Desktop companion (legacy v13)

![Headphones for music, antenna for AI, glasses for coding, book for study and controller for gaming](assets/desktop-faces.svg)

Install 64-bit Python 3.12 and [Ollama for Windows](https://ollama.com/download/windows). Download the default local model once:

```powershell
ollama pull gemma3:1b
```

Close Arduino Serial Monitor. Run [Start_ORBI.cmd](desktop/Start_ORBI.cmd) **from the downloaded desktop folder**, select the XIAO's COM port and click **Connect**. Type a question and press Enter. For activity expressions, choose **Auto** in the app and **Auto mood** on the device. Windows app and player support varies. You can also select an activity manually.

Activity detection uses foreground app information and Windows media sessions locally. The laptop sends a mood number or answer page over USB. The original v13 displayed answers on the laptop; the current HQ does not. English and Roman Hindi work best with the OLED's built-in font. [Windows app source](desktop/companion.py) · [Setup and troubleshooting](desktop/README.txt)

## Touch controls

| Screen | Action |
| --- | --- |
| Face | Tap for Clock, double-tap for hearts, triple-tap for Moon Courier, hold to change mood |
| Clock | Hold for world clocks, double-tap in world view to switch city groups |
| Weather | Hold for the three-day forecast |
| Focus | Hold to start or pause. Double-tap before starting to cycle 5, 15 and 25 minutes |
| Moon Courier | Tap to jump. Hold briefly for a higher jump |
| Lantern Glider | From Face, make four separate taps to reach it. Tap to flap between lanterns |
| Either game | Hold for about 0.75 seconds to return to Face |
| AI answer | Tap for the next page, double-tap for the previous page, hold to exit |

## Print the enclosure

The USB-powered prototype has a 33.5 × 18.8 mm OLED window, a 23 × 29 mm touch pocket and a side opening for USB-C. Check the actual PCB, headers and plug dimensions before printing. Print both parts at 100% scale.

[Body STL](enclosure/ORBI_P1_Body.stl) · [Snap-fit back STL](enclosure/ORBI_P1_Back.stl)

**Build status.** This repository retains the v12 firmware and v13 Windows launcher alongside OS 2.0–2.2 and the HQ v0.04 upgrade sources. Full Vite build, Arduino compilation and end-to-end Windows/OLED hardware testing remain unverified.
