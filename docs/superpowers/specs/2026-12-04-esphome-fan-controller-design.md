# CR-Box Fan Controller — Design

Date: 2026-12-04
Status: draft, awaiting approval (builder check done)

## Intent

A Corsi-Rosenthal-style box air purifier with 1–4 12V 4-pin PWM PC fans,
driven by an Apollo DEV-2 (ESP32-C6) running ESPHome. Home Assistant (HA)
sends a **single percentage** for the whole box; all "when to run" logic
(occupancy, post-occupancy purge, run high while the robot vacuum runs,
off when the room has been empty a while) lives in HA automations, not on
the device.

The device's one job beyond following that percentage is **noise
reduction**: identical fans at near-identical RPM produce an audible slow
beating ("wub-wub"). The device keeps every fan at a deliberately
different RPM, with the gaps chosen so the beating is fast enough not to
be perceived as throbbing.

## Goals

- One HA control: a fan entity with a 0–100% speed.
- Per-fan speed control (PWM) and speed sensing (tach) for up to 4 fans.
- Rank the fans by top speed; the fastest leads, the others hold fixed
  RPM gaps below the one ranked above them, using slow closed-loop
  adjustment.
- Works with any number of connected fans, 0–4, without errors. Testing
  starts with **2 fans**.
- Gap sizes tunable from HA without reflashing.
- Quiet across reboots: no full-speed blast on an ordinary reboot.

## Non-goals

- Power switching of the 12V rail. "Off" sends 0% duty. Whether that
  stops the fans or leaves them idling depends on the fan model; either
  is accepted (see Fans).
- Fast speed changes. Followers may take several seconds to settle.
- On-device air-quality or occupancy logic.
- Fan fault alarms. A fan that can't reach its target (e.g. at its
  minimum speed) just runs where it can; no error.
- Thread for now (see Networking).

## Anti-goals

- Audible hunting/wobble from the control loop. A loop that oscillates
  defeats the purpose; it must be slow and have a deadband.
- Loud surprises: a random reboot at night must not blast the fans.
- The status LED on during normal operation.

## Hardware

### Board: Apollo DEV-2 (ESP32-C6), rev 1

ESPHome config: `esp32: variant: esp32c6`, `framework: type: esp-idf`,
`flash_size: 8MB` (older units shipped with 4MB; builder should confirm
the flash size from the boot log on first USB flash and adjust).

Header GPIOs (from Apollo's pinout): 0, 1, 2, 4, 5, 6, 7, 14 (left),
15–23 (right). Onboard RGB LED (WS2812) on GPIO3. BT (boot) button on
GPIO9. Avoid strapping pins 4, 5, 15. Keep 0/1 (I2C) and 16/17 (UART)
free for future use.

### Pin assignment

| Fan | PWM (via 2N3904) | Tach |
|-----|------------------|------|
| 1   | GPIO18           | GPIO22 |
| 2   | GPIO19           | GPIO23 |
| 3   | GPIO20           | GPIO2  |
| 4   | GPIO21           | GPIO6  |

### Fans

Currently 2× Noctua NF-A14x25 G2 PWM (140mm, ~1500 RPM max). A future
4-fan box would use the same model in 120mm. Whether these stop at 0%
duty is **unknown and gets tested** on the 2-fan box during bring-up
(record RPM at 0%, 1%, 5%, 10%, 20%). If they stop at 0%, HA "off" stops
them, which the user wants. If they stop at an awkward duty (e.g. below
8%), revisit with the user; don't add a minimum-duty floor pre-emptively.

### Parts on hand (DigiKey order)

- 3× 2N3904 NPN transistors
- 3× 10kΩ ¼W resistors
- 2× Recom R-78E5.0-0.5 (12V→5V, 500mA switching regulator)
- 2× XP Power VEL24US120 12V 24W (2A) wall adapter
- 2× SparkFun barrel-jack breadboard adapters
- 10× Molex 47053-1000 4-pin 2.54mm headers (standard PC fan header)

### Wiring

- **Power:** 12V adapter → fan header pin 2 (+12V) for every fan, and →
  R-78E5.0 input. R-78E5.0 output → DEV-2 `5V` pin; common ground
  everywhere. **Never have USB-C and the 5V pin powered at the same
  time** (Apollo's warning). During USB flashing, disconnect the
  regulator output from the 5V pin. After the first flash, update over
  Wi-Fi (OTA) so USB isn't needed.
- **PWM (per fan):** GPIO → 10kΩ → 2N3904 base; emitter → GND;
  collector → fan header pin 4 (PWM). Open-collector: the fan's own
  internal pull-up sets the high level, so the ESP never sees the fan's
  5V. The transistor inverts, so the ESPHome output uses
  `inverted: true`. Useful side effect: while the ESP is booting or
  unpowered the transistor is off, the PWM line floats high, and the fans
  run at full speed (fail-safe on). **Accepted by the user:** a brief
  (~1 s) full-duty burst on every reboot until ESPHome takes over the
  outputs. Set the PWM outputs as early in boot as possible to keep it
  short. No extra base pull-up resistor.
- **Tach (per fan):** fan header pin 3 → GPIO, with a 10kΩ pull-up to
  3.3V. Fan tach is open-collector, 2 pulses per revolution.
- **Resistor shortfall for 2 fans:** 2 base resistors + 2 pull-ups = 4,
  and only 3 are on hand. Fan 2's tach uses the ESP's internal pull-up
  for now; verify its readings match fan 1's quality during bring-up.
  Buy more 10kΩ before going to 4 fans (4 transistors, 8 resistors total).
- 12V 2A is enough for 4 typical 120/140mm fans. 500mA at 5V is enough
  for the DEV-2 including Wi-Fi.

## Approaches considered

How the follower fans reach their target RPM:

- **A. Live closed-loop adjustment (chosen).** Each follower periodically
  nudges its duty toward its target RPM. Self-corrects as filters load or
  temperature changes. Slower to settle after big changes, and must be
  tuned so it doesn't hunt. The user doesn't need instant speed changes.
- B. Speed map built at calibration (duty→RPM curve per fan), open-loop
  lookup at runtime. Rock steady and instant, but slower boot calibration,
  and drifts as filters load. Not chosen.
- C. Hybrid (map for the jump, loop for the trim). Most code. Not chosen;
  A is enough given relaxed settling time.

Gap rule: a pure percentage gap was considered and rejected. Beat rate
depends on absolute ΔRPM, and 5% at a "quiet" 700 RPM is only 35 RPM
(~4–5 Hz beat, the most annoying rate). Fixed RPM gaps, growing down the
ranking, were chosen.

## Behaviour

### Speed sensing

Use ESPHome `pulse_meter` (measures time between pulses), not
`pulse_counter`. At 2 pulses/rev, 1-second pulse counting has ~30 RPM
resolution, too coarse for 75 RPM gaps. RPM = pulses/min ÷ 2. Apply
smoothing (e.g. average ~1 s of readings). Use a short `timeout` so a
stopped/absent fan reads 0.

### PWM

25 kHz (Intel 4-wire fan spec) via `ledc`, `inverted: true`.

### Fan detection and ranking

- A fan is **present** if it reads above a small RPM threshold
  (e.g. 200 RPM) while being driven.
- **Calibration:** drive every channel at 100%, wait for spin-up
  (~10 s), average each fan's RPM over ~5 s, rank present fans fastest
  first. Absent channels are ignored.
- **Persisted ranking:** the ranking and the set of present fans are
  saved to flash. On boot, the device **does not** calibrate if a saved
  ranking exists. It goes straight to the restored HA speed, waits for
  the fans to spin up, and checks which channels have a spinning fan.
  - Same set as saved → use the saved ranking.
  - A fan **added** (a channel spinning that wasn't saved) → run
    calibration.
  - A fan **missing** (saved but not spinning) → keep the saved ranking,
    run the remaining fans in their saved order, and don't save anything.
    A slow spin-up or loose tach wire must not trigger a full-speed
    calibration or overwrite the ranking. A missing fan that starts
    spinning later rejoins in its saved rank. *(Builder's call.)*
  - Nothing saved → run calibration.
- **Manual recalibration** (e.g. after moving fans between headers):
  - an HA button "Recalibrate", and
  - a 5-second long press on the board's BT button (GPIO9).

### Control

- HA sets one percentage `P` (0–100). HA "off" is treated as 0%.
  The HA fan entity already provides on/off plus percentage, so no
  separate switch.
- **Leader** (rank 1) runs at duty `P`, passed straight through (0% =
  0% duty on the wire). No closed loop on the leader.
- **Followers:** target for rank n (n ≥ 2) is
  `target_n = actual_RPM_(n-1) − gap_(n-1)`, where
  `gap_k = base_gap + (k−1) × gap_increase`.
  Defaults: base_gap 75, gap_increase 25, giving gaps 75 / 100 / 125 RPM
  (300 RPM spread across 4 fans). Each follower chases the **measured**
  RPM of the fan ranked just above it, so the chain cascades.
- **Adjustment loop:** every ~2 s, for each follower: if
  |actual − target| > deadband (~15 RPM), step duty toward the target by
  an amount proportional to the error, capped at a small max step
  (e.g. 2% duty). Clamp duty to 0–100%. On a change of `P`, a follower
  starts from duty `P` (not its old duty), so big jumps converge sooner.
- **Can't reach target:** if a follower is at 0% duty and still above
  target (fan floor), or at 100% and below target, it just stays there.
  No error. Matching speeds at the very low end is accepted. At
  `P` = 0 all fans go to 0% duty. A stopped or missing leader (0 RPM) at
  `P` > 0 hands the lead to the next spinning fan, which runs at `P`
  (same as the missing-fan rule); a ranked fan whose tach reads below the
  presence threshold is held at no more than `P`.

### HA entities

- `fan`: "Air Purifier" with percentage speed (the single control).
  Restores its last state after reboot.
- `number`: "Gap" (RPM, min 50, max ~300, default 75), restored.
- `number`: "Gap increase" (RPM, min 0, max ~100, default 25), restored.
- `button`: "Recalibrate".
- `switch`: "Status LED" (enable/disable the error/status LED), restored.
- `sensor` per fan: RPM.
- `sensor` per fan: rank (or unavailable when absent).
- `sensor`: fans detected.
- Diagnostic: Wi-Fi signal, uptime, firmware version.

### Status LED (GPIO3, WS2812)

**Off whenever everything is normal.** It is on only when:

- **Booting:** a brief colour sequence (~2 s) to show it booted, then off.
- **Calibrating:** e.g. pulsing blue, until done.
- **No Wi-Fi / HA API disconnected:** e.g. amber.
- **Error** (e.g. no fans detected): e.g. red.

Exact colours are the builder's call. The HA "Status LED" switch can
suppress all of it.

### Failure behaviour

- Losing Wi-Fi or HA: keep running at the last speed.
- Reboot: restore the last HA speed and the saved ranking (no blast).

## Networking

Wi-Fi with OTA updates for now (fast reflashing during tuning).
ESPHome's `api` with encryption; secrets in `secrets.yaml` (gitignored).
The user has a robust Thread network and plans to move to Thread
(`openthread:` on the C6) once it's stable. Keep networking config in
its own section or package so the switch touches only that. The C6 has
one 2.4 GHz radio, so Wi-Fi and Thread are not configured together.

## Code layout

- ESPHome YAML for the board, outputs, sensors and HA entities.
- The ranking/control logic as a small C++ external component in this
  repo (`components/`). It's too much logic for clean YAML lambdas, and a
  component can be unit-tested on the host.
- The control maths (gap computation, the follower step, presence and
  ranking from RPM samples) should live in plain C++ with no ESPHome
  dependencies, so it can be tested without hardware.

## Left to the builder

- Exact tuning constants: spin-up wait, averaging windows, deadband, step
  size, loop period, presence threshold. Pick sensible starts and expose
  the important ones as HA numbers if tuning on the box needs it.
- LED colours and animations.
- Exact component structure and entity naming.
- How the persisted ranking is stored (ESPHome preferences).

## Builder's calls (flagged for the user)

- Pin assignment above.
- Fan 2 tach uses the internal pull-up until more resistors arrive.
- Channels not in the ranking run at the HA percentage (so a fan
  plugged in later doesn't blast at full speed).
- BT button long press = 5 s.
- Presence at boot is checked at the restored speed (no extra
  mid-speed burst). If the fans stop at low duty and the restored speed
  is 0%, they all read as missing, so the saved ranking is kept and the
  fans rejoin when they spin up.
- Missing-fan rule (see Fan detection and ranking).
