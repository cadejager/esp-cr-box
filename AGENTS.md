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
- Provisioning design (web installer, adoption, releases):
  `docs/superpowers/specs/2026-12-05-apollo-style-provisioning-design.md`. It
  supersedes the 2026-12-04 spec's networking, security (API key/secrets) and
  USB/OTA parts.
- Built board, pin-by-pin: `docs/protoboard-layout.md`
- Hardware test checklist: `docs/bringup.md`

## Layout

| Path | What |
|---|---|
| `cr-box-core.yaml` | Everything shared: `version`, pins, sensors, HA entities, status LED logic, `cr_fans` source |
| `cr-box.yaml` | Normal image (what adopted devices build): name, `project:`, `dashboard_import`, includes core |
| `cr-box-factory.yaml` | Factory image (what the web installer flashes): normal plus `improv_serial` and `improv_ble` |
| `cr-box-thread.yaml` | Thread image: core plus `packages/network-thread.yaml`. Needs substitution `thread_tlv` (CI passes a dummy) |
| `packages/network-wifi.yaml`, `packages/network-thread.yaml` | All networking; each image includes exactly one. No Wi-Fi or BLE in the Thread one |
| `components/cr_fans/fan_logic.*` | Pure maths: gaps, follower step, ranking, `map_percent` |
| `components/cr_fans/fan_supervisor.*` | Pure state machine: Booting, Calibrating (Rank, Stop, Search), Running |
| `components/cr_fans/cr_fans.*`, `__init__.py` | ESPHome glue and codegen; keep logic out of here |
| `tests/` | Host tests for the pure C++ (tiny `check.h` framework, no deps) |
| `scripts/` | `check_version_bump.py` (+ its test), `build_release.sh` (builds both images and the Pages site) |
| `static/index.html` | Install page (ESP Web Tools), published to GitHub Pages |
| `.github/workflows/` | `ci.yml` (PR checks), `release.yml` (main: build, Pages, tag, release) |

Keep new control logic in `fan_logic`/`fan_supervisor` with no ESPHome includes,
and test it on the host. The glue only reads sensors, writes outputs, persists and
publishes.

## Commands

Run from the repo root. ESPHome lives in a local venv (`_venv/`, gitignored).
The version is pinned to match CI (`ESPHOME_VERSION` in both workflows, the
README's venv command and the one below); bump all of them together.

```sh
uv venv _venv && uv pip install --python _venv esphome==2026.11.2   # first time only
cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests --output-on-failure
_venv/bin/esphome -s cr_fans_source components config cr-box.yaml     # validate YAML
_venv/bin/esphome -s cr_fans_source components compile cr-box.yaml
_venv/bin/esphome -s cr_fans_source components -s log_initial_level DEBUG compile cr-box.yaml   # bench build: boots at DEBUG
_venv/bin/esphome -s cr_fans_source components upload cr-box.yaml --device /dev/ttyACM0   # flashes the last build; doesn't compile
PYTHONUNBUFFERED=1 timeout 60 _venv/bin/esphome -s cr_fans_source components logs cr-box.yaml --device /dev/ttyACM0 > _logs.log 2>&1
```

Do the same with `cr-box-factory.yaml` for the factory image, and with
`cr-box-thread.yaml` plus `-s thread_tlv 0e080000000000010000` (a dummy dataset,
as in CI) for the Thread image; check all three validate and compile. Never use the
owner's real Thread dataset: it is a secret that lives only in the add-on.
Always pass `-s cr_fans_source components`.

**How `cr_fans` is sourced.** `cr-box-core.yaml` has a substitution
`cr_fans_source` defaulting to `github://cadejager/esp-cr-box@main`, used by
`external_components`. Adopted devices build in the add-on from
`github://cadejager/esp-cr-box/cr-box.yaml@main` and cannot see a local
`components/` folder, so they must pull the component from GitHub. Local builds
and CI override it with `-s cr_fans_source components` so they compile the
checked-out code, not `main`. Never drop the override from CI.

`scripts/build_release.sh` (set `ESPHOME=_venv/bin/esphome`) builds both images
into `dist/` and the Pages site into `site/`; both are gitignored.

Tests build with `-Werror`, including `missing-field-initializers`: aggregate
`Ranking{...}` literals must give every field (use `{}` for `min_duty`).

Before calling firmware work done: host tests pass, `esphome compile` succeeds,
and, if the board is attached, flash it and read the log.

## Flashing and the board

- **Flash over USB only.** The board is on a different network from the dev
  machine, so OTA can't reach it. Don't try to "fix" that.
- **No Wi-Fi credentials and no fallback hotspot (owner decision).** Wi-Fi is set
  only through Improv: over Bluetooth from HA (`improv_ble`, in every image via
  `packages/network-wifi.yaml`; it restarts by itself when Wi-Fi is lost) or over
  USB from the installer (`improv_serial`, factory image only). With no networks
  in the config, ESPHome stores Improv credentials under a fixed key, so they
  survive flashes of these images. Adopted devices get Wi-Fi from the add-on
  config instead. Don't add an `ap:`/`captive_portal` back without the owner.
- Never read, print or commit `secrets.yaml` (gitignored; nothing uses it now, but
  the owner's old local copy may exist); never read flash to recover credentials.
- **Read logs into a file.** Piped `esphome logs` output gets lost under
  `timeout` unless you set `PYTHONUNBUFFERED=1` and redirect to a file. Then grep
  `cr_fans`. A DEBUG line every 5 s shows each fan's duty and RPM (the bench build above boots at DEBUG; release builds boot at INFO).
- If the serial port is missing, the board may be in a USB reconnect loop;
  retry when `/dev/ttyACM0` reappears.
- USB flashing is fine as long as the 12 V supply is **disconnected** while USB is
  plugged in. Before the 5 V regulator is fitted, the DEV-2 can run from USB with
  12 V on the jack for the fans only.
- A fresh calibration runs all fans at 100 % for about 15 s (loud), then stops
  them and ramps up to find minimums (about a minute total, up to ~3 min if a
  fan won't start). Warn the owner before
  flashing a change that forces one, such as a new preference key.

## Releasing

- Bump `version` in `cr-box-core.yaml` (plain semver) in any PR that touches
  firmware: root `*.yaml`, `packages/**`, `components/**`. CI fails the PR
  otherwise (`scripts/check_version_bump.py`: the version must be greater than
  the newest `v*` tag). Docs, tests, workflows and `static/` don't need a bump.
- This matters because adopted devices build from `@main` and pull `cr_fans` from
  `@main` (fetched fresh each install, `refresh: 0s`), so every merge reaches them
  once the owner clicks **Install** on the device in the ESPHome add-on. The add-on
  does not flag the device as out of date after a CR-Box release: its update badge
  tracks ESPHome versions, not the `project:` version or remote package changes.
- On merge to `main`, `release.yml` runs three jobs: **build** (host tests, both
  images, Pages site), **deploy** (Pages), **release** (annotated tag `vX.Y.Z`
  and a GitHub Release with both `.bin` files). It does nothing if release
  `v<version>` already exists. Tag and release are idempotent, so after a failure
  use "Re-run failed jobs" on the run.
- `static/`-only changes don't redeploy Pages automatically (the release job skips
  when the tag exists, and no version bump is needed). Run the Release workflow
  manually (workflow_dispatch on `main`) to redeploy.
- Caveats: rapid successive version-bump merges can cancel a pending release run
  (the concurrency group keeps only one pending); recover by manual dispatch, only
  for the latest version. Two open PRs could bump to the same version, so rebase and
  bump before merging so each merge has a unique version.
- One-time owner settings: Settings, Pages, Source = **GitHub Actions**. Actions
  write permission is already enabled.
- **Manual fallback** (no Actions): `ESPHOME=_venv/bin/esphome scripts/build_release.sh`,
  then `git tag -a vX.Y.Z -m vX.Y.Z <commit>`, push the tag, and
  `gh release create vX.Y.Z dist/*`. Pages won't update this way.

## Testing on hardware after adoption

- **Bench (USB):** build from the working tree, flash with 12 V disconnected, read
  the log. That image has no API key, so an adopted box drops out of HA until the
  owner reinstalls from the add-on. Tell the owner after any USB flash of an
  adopted box. A flash also wipes Wi-Fi details (above), and a fresh box shows up
  as a new `cr-box-xxxxxx` device that needs adopting.
- **HA side, before merge:** in the adopted config in the add-on the owner changes
  `@main` to the PR branch in the `packages:` URL (this only moves the YAML) and
  ALSO adds `cr_fans_source: github://cadejager/esp-cr-box@<branch>` under
  `substitutions:` (the `cr_fans` C++ otherwise still comes from `@main`). Then
  install, set **Log Level** to DEBUG in HA, and send the device's logs from
  the add-on's **Logs** view (grep `cr_fans`). After merge, remove both changes.
- The device boots at log level INFO (`initial_level`); DEBUG is compiled in.
  For bench flashes over USB compile with `-s log_initial_level DEBUG` (then
  `upload`) so the 5 s `cr_fans` line shows in `esphome logs`.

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
  old data isn't misread. This forces a recalibration. Calibration survives power
  cycles; it may re-run after a firmware update, which is acceptable.
- HA entity categories: tuning and actions are `config`; ranks, PWM duty and
  counts are `diagnostic`. Follow the same split for new entities.
- The repo uses the SHA-256 git object format. `actions/checkout` can't clone it,
  so both workflows check out by hand (`git init --object-format=sha256`, then
  fetch). This only works for PRs from branches in this repo, not forks.
- Don't add `update: http_request` or `ota: http_request`; updates come from the
  ESPHome add-on only. No beta channel either.

## Git workflow

- Never commit to `main`. Work on a branch and open a PR; don't merge it
  yourself (the owner reviews and merges).
- Commit as the agent identity configured in the repo, never as the owner.
- Keep `secrets.yaml`, `.esphome/`, `build/`, `dist/`, `site/`, `_venv/` and `_*` out of commits.
