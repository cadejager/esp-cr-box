# AGENTS.md

Guidance for AI coding agents working in this repo. Read `README.md` for what the
device does; this file covers how to work on it without breaking things.

## What this is

ESPHome firmware for an Apollo DEV-2 (ESP32-C6, rev 1) driving up to 4 Noctua
4-pin PWM fans in a Corsi-Rosenthal air purifier. Home Assistant (HA) sends one
percentage; the device ranks fans by top speed, holds RPM gaps between them to
avoid audible beating, and never lets a fan drop below its calibrated minimum
duty while on. All "when to run" logic lives in HA automations, not here.

- Design spec (the authority for behaviour):
  `docs/superpowers/specs/2026-12-04-esphome-fan-controller-design.md`
- Built board, pin-by-pin: `docs/protoboard-layout.md`
- Hardware test checklist: `docs/bringup.md`

## Layout

| Path | What |
|---|---|
| `cr-box.yaml` | Device config: pins, sensors, HA entities, status LED logic |
| `packages/network-wifi.yaml` | All networking. Swap this one file to move to Thread |
| `components/cr_fans/fan_logic.*` | Pure maths: gaps, follower step, ranking, `map_percent` |
| `components/cr_fans/fan_supervisor.*` | Pure state machine: Booting, Calibrating (Rank, Stop, Search), Running |
| `components/cr_fans/cr_fans.*`, `__init__.py` | ESPHome glue and codegen; keep logic out of here |
| `tests/` | Host tests for the pure C++ (tiny `check.h` framework, no deps) |

Keep new control logic in `fan_logic`/`fan_supervisor` with no ESPHome includes,
and test it on the host. The glue only reads sensors, writes outputs, persists and
publishes.

## Commands

Run from the repo root. ESPHome lives in a local venv (`_venv/`, gitignored).

```sh
uv venv _venv && uv pip install --python _venv esphome   # first time only
cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests --output-on-failure
_venv/bin/esphome config cr-box.yaml     # validate YAML
_venv/bin/esphome compile cr-box.yaml
_venv/bin/esphome upload cr-box.yaml --device /dev/ttyACM0
PYTHONUNBUFFERED=1 timeout 60 _venv/bin/esphome logs cr-box.yaml --device /dev/ttyACM0 > _logs.log 2>&1
```

Tests build with `-Werror`, including `missing-field-initializers`: aggregate
`Ranking{...}` literals must give every field (use `{}` for `min_duty`).

Before calling firmware work done: host tests pass, `esphome compile` succeeds,
and, if the board is attached, flash it and read the log.

## Flashing and the board

- **Flash over USB only.** The board is on a different network from the dev
  machine, so OTA can't reach it. Don't try to "fix" that.
- **Every config change wipes the Wi-Fi credentials** entered through the
  fallback hotspot. ESPHome keys them on the config hash. This is expected and
  the owner re-enters them; mention it after a flash, don't work around it.
- Credentials in `secrets.yaml` survive flashes. Never read, print or commit
  `secrets.yaml` (gitignored); never read flash to recover credentials.
- **Read logs into a file.** Piped `esphome logs` output gets lost under
  `timeout` unless you set `PYTHONUNBUFFERED=1` and redirect to a file. Then grep
  `cr_fans`. A DEBUG line every 5 s shows each fan's duty and RPM.
- If the serial port is missing, the board may be in a USB reconnect loop;
  retry when `/dev/ttyACM0` reappears.
- During testing the DEV-2 runs from USB and 12 V feeds the fans only. Once the
  5 V regulator is fitted, USB must never be connected at the same time.
- A fresh calibration runs all fans at 100 % for about 15 s (loud), then stops
  them and ramps up to find minimums (about a minute total, up to ~3 min if a
  fan won't start). Warn the owner before
  flashing a change that forces one, such as a new preference key.

## Hardware facts that constrain code

- Pins (as built; change only with the owner): fan 1 PWM GPIO18 / tach GPIO14,
  fan 2 21/7, fan 3 22/6, fan 4 23/2. LED GPIO3 (WS2812, GRB); BT button GPIO9.
  Avoid strapping pins 4, 5, 15; keep 0/1 (I2C) and 16/17 (UART) free.
- PWM is driven straight from the GPIO (no transistor), so `inverted: false`.
  25 kHz `ledc`.
- Tach: `pulse_meter`, 2 pulses/rev (`multiply: 0.5`), external 10k pull-ups.
- These Noctuas stop at 0 % duty and start around 9 %.

## Gotchas

- Codegen namespace must be fully qualified (`esphome::cr_fans`); a bare
  `cr_fans::` collides with the pure `::cr_fans::logic` namespace in generated
  `main.cpp`.
- `.gitignore` ignores `_*` (scratch files) with `!__init__.py` as the exception.
  Put scratch output in `_something`.
- The persisted `logic::Ranking` struct is stored raw. If you change its layout,
  bump the preference key in `cr_fans.cpp` (currently `cr_fans_ranking_v2`) so
  old data isn't misread. This forces a recalibration.
- HA entity categories: tuning and actions are `config`; ranks, PWM duty and
  counts are `diagnostic`. Follow the same split for new entities.
- Before a final release, apply the README's "Before final release" checklist.

## Git workflow

- Never commit to `main`. Work on a branch and open a PR; don't merge it
  yourself (the owner reviews and merges).
- Commit as the agent identity configured in the repo, never as the owner.
- Keep `secrets.yaml`, `.esphome/`, `build/`, `_venv/` and `_*` out of commits.
