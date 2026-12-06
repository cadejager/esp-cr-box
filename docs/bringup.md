# Hardware bring-up checklist

Run this on the 2-fan box (Noctua NF-A14x25 G2). Fill in the blanks as you go.
Adjust tuning defaults only if a check fails.

Board / date / firmware: Apollo DEV-2 rev 1 / 2026-12-05 / feat/fan-controller
(minimum-duty firmware, before the review fixes in fe68f67)

## 1. Flash

- [x] Regulator and diode not fitted yet; DEV-2 powered from USB-C, 12 V on the jack for the fans only.
- [x] `_venv/bin/esphome upload cr-box.yaml --device /dev/ttyACM0` flashes successfully.
- [ ] Flash size in the boot log matches `flash_size: 8MB` (older units shipped with 4 MB; fix the config if not).
  - Reported flash size: ________
- [ ] After testing: fit regulator + diode, unplug USB for good, run on 12 V alone.

## 2. Checks

Record pass/fail and notes in the table.

| # | Check | Pass / Fail | Notes |
|---|-------|-------------|-------|
| 1 | Both fans (and "Fans Detected" = 2) appear in HA | | |
| 2 | Fan 2 RPM is as steady as fan 1: smoothed values within +/-20 RPM at a fixed duty | Pass | Both within about +/-2 RPM at every speed |
| 3 | Calibration ranks the faster fan first (Fan N Rank sensors) | Pass | Fan 2 (1536 RPM) > Fan 1 (1471 RPM) at 100 % |
| 4 | The follower settles 75 +/- 15 RPM below the leader within 60 s, with no hunting | Pass | Gap 66 at 30 %, 65-75 at 60 %, 69 at about 66 %, 65 at 100 %; settled within 10-15 s; follower PWM steady (no oscillation) |
| 5 | Setting Gap = 150 makes the follower retarget to about 150 RPM below the leader | Pass | At 50 %: gap 147 (844 / 697 RPM); back to 75 gave 77; each settled within about 15 s |
| 6 | A reboot does not run calibration (LED does not pulse blue; ranks unchanged) | Pass | Saved ranking loaded on reboot |
| 7 | A 5 s long press on BT runs calibration | Pass | From both off and on; LED pulsed blue throughout. HA Recalibrate button also works |
| 8 | Status LED switch on: solid green when all is well; off: dark | Pass | Green with switch on (also while the purifier is off); dark with it off; after calibration returns to green / dark as set |
| 9 | LED is amber when Wi-Fi is down | Pass | Amber after the fresh install, before Wi-Fi details were entered, with the Status LED switch off |
| 11 | Fresh install (full flash erase, review-fix firmware fe68f67) | Pass | No saved ranking, so it calibrated: 15 s at 100 %, minimum search, Running after 44 s; same ranking and 10 % minimums. Defaults: purifier off, Gap 75, Gap increase 25, Status LED off; no errors in the log |
| 10 | 1 % runs every fan at its minimum; off stops the fans; back on at 30 % resettles | Pass | 1 %: both at their 10 % floor (296 / 307 RPM, gap collapses as intended). Off: 0 RPM within 5 s. On at 30 %: resettled within 15 s |

## 3. RPM versus speed

Measured 2026-12-05. "HA %" is the Air Purifier setting; each fan's duty is that
mapped onto its minimum-100 % range (both minimums: 10 %), and the follower
(Fan 1) is then trimmed to hold the gap.

| HA %   | Fan 1 duty / RPM | Fan 2 duty / RPM |
|--------|------------------|------------------|
| 0 %    | 0 % / 0          | 0 % / 0          |
| 1 %    | 10 % / 296       | 10 % / 307       |
| 30 %   | 33 % / 494       | 36 % / 560       |
| ~60 %  | 61 % / 910       | 64 % / 980       |
| ~66 %  | 67 % / 998       | 69 % / 1067      |
| 100 %  | 98 % / 1471      | 100 % / 1536     |

Stops at 0 %?  Fan 1: yes  Fan 2: yes

Lowest duty at which each fan starts (calibration): Fan 1 9 %, Fan 2 9 %
(saved minimum 10 % each, with the +1 % margin)

## 4. Reporting (Fan Diagnostics switch)

Flashed over USB; the config change wiped Wi-Fi credentials. Row 1 was checked
from USB logs; rows 2-6 in HA by the owner after re-entering Wi-Fi (2026-12-05).

| # | Check | Result | Notes |
|---|-------|--------|-------|
| 1 | Switch off at boot (reflash): fans still ranked/calibrated and gap-controlled | Pass (log only) | Reflash with the saved ranking kept (the log showed no recalibration). Booting -> Running; 5 s `cr_fans` log shows F1 ~915 / F2 ~980 RPM, F3/F4 0 (unpopulated). Gating can't be seen in DEBUG logs (`Sensor::publish_state` logs only at VERBOSE), so it is covered by row 2 |
| 2 | Switch toggled on while running: Fan N RPM appears within ~2 s; PWM on its next change | Pass | On: Fan 1-4 RPM updated within a second or two and PWM followed a speed change. Off: per-fan values froze while Fan RPM kept following the speed |
| 3 | Fan stops (HA off): Fan RPM drops to 0 promptly, not after 15 min | Pass | Dropped to 0 within seconds and rose as quickly on restart; history at a steady speed shows sparse points (~15 min heartbeat) |
| 4 | Unpopulated channel (fan 3/4): copy sensors stay at 0 / don't error with switch on | Pass | Fan 3/4 RPM read 0 with the switch on, no errors |
| 5 | HA history carry-over: entity object IDs still `sensor.cr_box_fan_1_rpm` etc. | Pass | No duplicate or unavailable Fan 1-4 RPM entities; Fan 1 RPM history continuous across the update |
| 6 | Switch state survives a power cycle | Pass | Switched on, power-cycled: came back on, fans went straight to Running without recalibrating |

## 5. Install and adoption

Checks for the web installer, Wi-Fi setup and adoption. Record pass/fail and notes.

| # | Check | Result | Notes |
|---|-------|--------|-------|
| 1 | Web install: <https://cadejager.github.io/esp-cr-box/> loads and **Install** flashes the factory image over USB (12 V disconnected) | | |
| 2 | With no Wi-Fi saved, HA shows an **Improv via BLE** discovery and entering Wi-Fi there connects the box; no hotspot appears | Pass (2026-12-05) | Improv via BLE from HA: Wi-Fi connected ~6 s after credentials, HA API client connected; no reboots |
| 3 | Improv over USB: the installer's Wi-Fi prompt connects the box | | |
| 4 | The box appears in HA as `cr-box-xxxxxx` and **Adopt** works in the ESPHome add-on | Pass (2026-12-05) | Adopted in the add-on after merging PR #4 |
| 5 | After adopting, clicking **Install** on the device in the add-on rebuilds from `main` and updates it over Wi-Fi (note whether the add-on flags an update by itself; it should only on ESPHome updates, not CR-Box releases) | Pass (2026-12-05) | Install over Wi-Fi from the add-on built from `main` (so the add-on cloned the SHA-256 repo) and the box reconnected |
| 6 | Calibration re-running after the update is acceptable (about a minute); fans end up Running with the same ranking or a fresh one | Pass (2026-12-05) | Add-on Install over Wi-Fi (OTA): box rebooted, "Loaded saved ranking: 2 fan(s)", Booting -> Running in 10 s with no recalibration; also kept across the earlier USB flashes from factory to normal image |

## 6. Thread image

Switching an adopted box from Wi-Fi to `cr-box-thread.yaml` in the add-on (README,
"Switching to Thread"). Tested on PR #6 with the package URL and `cr_fans_source`
on `@feat/thread-image`.

| # | Check | Result | Notes |
|---|-------|--------|-------|
| 1 | Add-on **Install** (wireless, last upload over Wi-Fi) builds the Thread image with `thread_tlv` from the add-on's secrets and no `wifi:` block | Pass (2026-12-05) | Bathroom Purifier; built and uploaded over Wi-Fi, then rebooted onto Thread |
| 2 | The box joins Thread and HA controls it (fans respond to speed changes) | Pass (2026-12-05) | Connected within a few minutes; control from HA worked |
| 3 | A second add-on **Install** uploads over Thread through the border router | Pass (2026-12-05) | Update over Thread worked |
| 4 | **Thread Role** shows `router` (or `child` if the mesh has enough routers), never `detached` | Pass (2026-12-05) | `router`, steady |
| 5 | No Wi-Fi or Bluetooth entities or discoveries (no WiFi Signal, no Improv via BLE) | Pass (2026-12-05) | None seen in HA by the owner |

## 7. Notes / follow-ups

____________________________________________________________
