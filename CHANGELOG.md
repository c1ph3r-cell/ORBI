# ORBI changelog

Public release labels are v0.01, v0.02, v0.03 and v0.04; firmware filenames and internal OS versions are separate. The first three labels are assigned retrospectively to the HQ milestones. These are development releases, not hardware-certified builds.

## Update v0.05 — Idle Studio & Wake Animations

**Added:** OS 2.4, configurable face inactivity timeout (5–3600 seconds), uploaded monochrome wallpaper and looping clips (first 15 seconds, 2 FPS sampling), local saved media, moving moon fallback, sleeping face, two-touch wake flow and selectable Uh oh / Ummmm / Shy reactions. Live mirroring includes screensaver and wake screens; answer pixels remain private.

**Changed:** Idle frame transport reuses acknowledged video packets. Touch wakes instead of opening menus during idle states; timer resets on return to the regular face. Other menus and AI thinking are protected. Public v0.05 is now Idle Studio; Automation Studio moves to v0.06.

**Removed / replaced:** No existing features intentionally removed.

**Verification:** User reported v0.04.1 passed physical tests. 29 mock backend tests and syntax checks passed for v0.05. Full Vite build, firmware compilation and actual v0.05 hardware testing pending.

## Update v0.04.1 — Video Playback Hotfix

**Added:** OS 2.3, video mode acknowledgement, per-chunk acknowledgement, OLED render acknowledgement, confirmed frame counter and checkerboard test.
**Changed:** Compatible HQ sends eleven short chunks (up to 96 data bytes per chunk) instead of one large frame. Early frames are skipped; actual frame rate depends on USB throughput.
**Removed / replaced:** Unconfirmed large-frame transmission on OS 2.3; retained for legacy firmware. No other features intentionally removed.
**Verification:** 21 mock backend tests and TypeScript syntax checks passed; Arduino compilation, full Vite build and physical playback unverified.

## Update v0.04 — Emotion Engine 2 + laptop telemetry
**Added**
- Firmware OS 2.2 (`ORBI_Single_22`): blink-style mood transitions, damped spring gaze, sleepy blink cadence and animated thinking dots.
- HQ Face Studio: remote selection of 15 existing firmware moods and return to Auto.
- Opt-in local CPU, RAM, NVIDIA GPU utilization, battery/charging and network throughput monitoring; unavailable values stay unavailable.
- Laptop Status OLED page (CPU, RAM, GPU, battery), with live HQ mirroring.
- Capability negotiation (`ORBI22 STATS`) and numeric telemetry commands.

**Changed**
- HQ release label is v0.04; firmware OS label is 2.2.
- Mood changes use a transition instead of immediately switching ordinary eye geometry.
- HQ can recognize screen 8 and mirror it; physical answer screen 6 remains private.

**Removed / replaced**
- Replaced the instant standard-eye transition and first-order gaze smoothing.
- Replaced the old firmware-only mood selection restriction on compatible hardware.
- No existing game, video, AI navigation, or weather feature intentionally removed.

**Verification:** Firmware source and HQ upgrade source published; Windows execution, Arduino compilation and physical tests pending.

## Update v0.03 — Live Display + monochrome video
**Added:** OS 2.1 (`ORBI_Single_21`), local video file playback, threshold/dithering/invert, play/pause/seek/stop, video capability detection.
**Changed:** Meet ORBI preview mirrors clock, weather, focus, games and video, as well as faces. Approximate video target 3 FPS at 128×64, without audio.
**Removed / replaced:** Replaced face-only preview restriction; AI answer pixels remain excluded. No other features intentionally removed.
**Distribution:** HQ v0.03 was distributed as a ZIP in chat, not as a full source tree in this repo.

## Update v0.02 — Live Face Sync
**Added:** OS 2.0 (`ORBI_Single_20`), actual face framebuffer, OLED page acknowledgements, thinking expression, physical triple-tap to first answer page.
**Changed:** Delivery status follows firmware state; HQ enables Auto mood for activity sync.
**Removed / replaced:** Independent decorative delivery face; unacknowledged delivery claims on compatible firmware.

## Update v0.01 — ORBI HQ foundation
**Added:** React/TypeScript control center, local Python bridge, Ollama, USB device controls, forward/back response navigation and diagnostics.
**Changed:** Desktop asks questions; physical OLED presents answers.
**Removed / replaced:** Laptop answer transcript; legacy desktop interface superseded by HQ but archived for compatibility.

## Legacy
Firmware v12 and Windows companion v13 predate the public HQ release labels. They remain available as historical backups.
