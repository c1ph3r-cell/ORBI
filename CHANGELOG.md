# ORBI changelog

Public release labels are v0.01, v0.02, v0.03 and v0.04; firmware filenames and internal OS versions are separate. The first three labels are assigned retrospectively to the HQ milestones. These are development releases, not hardware-certified builds.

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
