# Apollo-style Provisioning Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship secret-free normal and factory firmware images that HA's ESPHome add-on can adopt, a GitHub Pages web installer, and CI that checks PRs and releases on version bumps.

**Architecture:** A shared `cr-box-core.yaml` holds everything; thin `cr-box.yaml` (normal) and `cr-box-factory.yaml` (factory = normal + improv) wrap it. `cr_fans` is loaded from a substitution that defaults to GitHub `@main` and is overridden to the local `components` path for local and CI builds. Two GitHub workflows on hosted runners: `ci.yml` (PRs) and `release.yml` (main).

**Tech Stack:** ESPHome 2026.11.2 (pinned), esp-idf, ESP32-C6, GitHub Actions + Pages, ESP Web Tools 10.x, Python 3 stdlib.

**Spec:** `docs/superpowers/specs/2026-12-05-apollo-style-provisioning-design.md`

## Global Constraints

- No `!secret`, key or password in any committed YAML or published image.
- `api:` has no `encryption`; `ota: - platform: esphome` has no password.
- Hotspot: `ap: ssid: "CR-Box Hotspot"`, no password; `captive_portal:` present.
- `esphome: name: ${name}`, `friendly_name: ${friendly_name}`, `name_add_mac_suffix: true`; substitutions default `name: cr-box`, `friendly_name: CR-Box`. (The add-on's adopted config overrides exactly these two substitutions.)
- `project: name: cadejager.cr-box`, `version: ${version}`; `version: "1.0.0"` lives only in `cr-box-core.yaml` substitutions. Tags are `v1.0.0`.
- `dashboard_import: package_import_url: github://cadejager/esp-cr-box/cr-box.yaml@main`, `import_full_config: false` (in both images).
- Factory adds `improv_serial:` and `esp32_improv: authorizer: none`. Nothing else differs.
- No `update:` entity, no `ota: http_request`, no beta channel, no version text sensor.
- Don't touch `components/cr_fans/*` or fan behaviour. Calibration **must** still survive a power cycle (existing flash persistence; don't break it). Surviving a firmware update is nice-to-have: write no extra code for it.
- CI uses GitHub-hosted `ubuntu-latest` only. ESPHome pinned to `2026.11.2` in every workflow.
- Firmware paths for the version check: root `*.yaml`, `packages/**`, `components/**`.
- Never read, print or commit `secrets.yaml`.

## Review Focus

1. **PR CI builds the PR's own C++, not main's.** Every CI/local compile passes `-s cr_fans_source components`; Task 1 verifies the override wins over the YAML default.
2. **Adopted config resolves.** The add-on writes `substitutions: {name, friendly_name}` + `packages: {cadejager.cr-box: github://cadejager/esp-cr-box/cr-box.yaml@main}`; Task 1 compiles exactly that shape against the pushed branch.
3. **Version check edge cases:** no tags yet, `1.0.10` vs `1.0.9` (numeric not string compare), docs-only PR, firmware PR with equal version. Task 2 tests all four.
4. **Release reruns:** a push to main with an already-tagged version must not fail or retag. Task 3 gates on tag existence.
5. **Web installer chip family:** manifest must say `ESP32-C6` and point at the factory (full-flash, offset 0) image, not the OTA one. Task 3 checks the manifest.

---

### Task 1: Split YAML into core, normal and factory images; drop secrets

**Files:**
- Create: `cr-box-core.yaml` (current `cr-box.yaml` contents minus the `esphome:` identity bits; see below)
- Rewrite: `cr-box.yaml` (normal), Create: `cr-box-factory.yaml`
- Modify: `packages/network-wifi.yaml`
- Delete: `secrets.yaml.example`

**Interfaces:**
- Produces: substitutions `name`, `friendly_name`, `version`, `cr_fans_source` (default `github://cadejager/esp-cr-box@main`). Local/CI build command form: `_venv/bin/esphome -s cr_fans_source components compile <file>.yaml`. Build output: `.esphome/build/cr-box/build/firmware.factory.bin` and `firmware.ota.bin` (both images share the `cr-box` build dir; copy outputs before building the other).

- [ ] **Step 1: Set up the venv** (gitignored): `uv venv _venv && uv pip install --python _venv esphome==2026.11.2`.
- [ ] **Step 2: Create `cr-box-core.yaml`.** Move everything from `cr-box.yaml` here. Keep `esphome: on_boot:` in **list form** so it merges with wrappers. Add `substitutions` (above). Replace `external_components` source with `${cr_fans_source}` (string shorthand; ESPHome tries it as a local path first, then `github://`). `api:` with no `encryption`. `ota: - platform: esphome` with no password. Add `safe_mode:`. Keep `packages: network: !include packages/network-wifi.yaml`.
- [ ] **Step 3: Rewrite `cr-box.yaml`** with only `esphome:` (name, friendly_name, `name_add_mac_suffix: true`, `project:`), `dashboard_import:`, and `packages: core: !include cr-box-core.yaml`.
- [ ] **Step 4: Create `cr-box-factory.yaml`**: same as `cr-box.yaml` plus `improv_serial:` and `esp32_improv: authorizer: none`. (`esp32_improv` needs BLE; add `esp32_ble:` only if config validation asks.)
- [ ] **Step 5: Edit `packages/network-wifi.yaml`**: `wifi:` with no ssid/password; `ap: ssid: "CR-Box Hotspot"` and no password; keep `captive_portal:` and the WiFi Signal sensor. `git rm secrets.yaml.example`.
- [ ] **Step 6: Verify no secrets:** `grep -rn '!secret' *.yaml packages/` → no output.
- [ ] **Step 7: Verify the override wins:** `_venv/bin/esphome -s cr_fans_source components config cr-box.yaml | grep -A3 external_components` → shows the local `components` path, not `github://`. If it shows github, CLI substitutions don't override YAML ones: move the default out of the YAML `substitutions:` and use `${cr_fans_source}` with a `!include`/package fallback instead; re-run this step until it passes.
- [ ] **Step 8: Compile both:** `_venv/bin/esphome -s cr_fans_source components compile cr-box.yaml` then the same for `cr-box-factory.yaml` → both end `SUCCESS`. Host tests still pass (`cmake ... && ctest`).
- [ ] **Step 9: Commit and push the branch** (needed for the next step).
- [ ] **Step 10: Simulate adoption.** In `_adopt/adopted.yaml`, write the add-on's shape against the branch:
  ```yaml
  substitutions: {name: cr-box-test, friendly_name: CR-Box Test}
  packages:
    cadejager.cr-box: github://cadejager/esp-cr-box/cr-box.yaml@feat/apollo-provisioning
  esphome: {name: "${name}", name_add_mac_suffix: false}
  api: {encryption: {key: "<output of openssl rand -base64 32>"}}
  wifi: {ssid: test, password: testtest}
  ```
  Also override `cr_fans_source` to `github://cadejager/esp-cr-box@feat/apollo-provisioning` in its substitutions. Run `_venv/bin/esphome config _adopt/adopted.yaml` → valid, `cr_fans` from git, `api.encryption` present. Then `compile` → `SUCCESS`. Delete `_adopt/` afterwards (it's gitignored anyway).

### Task 2: Version-bump check and PR CI

**Files:**
- Create: `scripts/check_version_bump.py`, `scripts/test_check_version_bump.py`
- Create: `.github/workflows/ci.yml`

**Interfaces:**
- Produces (in `check_version_bump.py`):
  - `read_version(core_yaml_text: str) -> str`: the `version:` substitution value (regex on the `substitutions:` line; no YAML lib).
  - `parse(v: str) -> tuple[int, int, int]`: accepts `1.2.3` or `v1.2.3`; raises `ValueError` otherwise.
  - `is_firmware_path(path: str) -> bool`
  - `check(changed: list[str], version: str, latest_tag: str | None) -> str | None`: error message or `None`.
  - CLI: `python3 scripts/check_version_bump.py <base-ref>`: runs `git diff --name-only <base-ref>...HEAD`, `git tag -l 'v*' --sort=-v:refname`, reads `cr-box-core.yaml`; exit 1 with the message on error.

- [ ] **Step 1: Write failing tests** (`unittest`, stdlib only):
  - `read_version('substitutions:\n  name: cr-box\n  version: "1.0.0"\n') == "1.0.0"`
  - `parse("v1.0.10") > parse("1.0.9")`; `parse("1.0") ` raises `ValueError`
  - `is_firmware_path` true for `cr-box.yaml`, `packages/network-wifi.yaml`, `components/cr_fans/cr_fans.cpp`; false for `README.md`, `docs/x.md`, `tests/a.cpp`, `.github/workflows/ci.yml`, `static/index.html`, `scripts/check_version_bump.py`
  - `check(["README.md"], "1.0.0", "v1.0.0") is None`
  - `check(["cr-box.yaml"], "1.0.0", "v1.0.0")` is a message containing `1.0.0`
  - `check(["cr-box.yaml"], "1.0.1", "v1.0.0") is None`
  - `check(["cr-box.yaml"], "1.0.0", None) is None`
- [ ] **Step 2:** `python3 -m unittest scripts/test_check_version_bump.py` → fails (module missing).
- [ ] **Step 3: Implement** the four functions and CLI.
- [ ] **Step 4:** same command → `OK`. `python3 scripts/check_version_bump.py main` on this branch → exit 0 (no tags yet).
- [ ] **Step 5: Write `ci.yml`**: `on: pull_request`, `permissions: contents: read`, one job on `ubuntu-latest`: checkout with `fetch-depth: 0` (tags + base), run the unittest, run `check_version_bump.py origin/${{ github.base_ref }}`, cmake host tests, `pip install esphome==2026.11.2`, `esphome -s cr_fans_source components config` + `compile` for both YAMLs. Cache `~/.platformio` and `.esphome` keyed on the ESPHome version.
- [ ] **Step 6: Commit and push**; open the PR as a draft now so CI runs. Expected: CI green. If hosted runners can't build (they should), stop and tell the owner; fallback is option 3 (manual release in AGENTS.md).

### Task 3: Web installer and release workflow

**Files:**
- Create: `static/index.html`, `.github/workflows/release.yml`

**Interfaces:**
- Consumes: Task 1 build command and output paths; Task 2's `read_version`.
- Produces: Pages site layout `index.html`, `firmware-factory/manifest.json`, `firmware-factory/cr-box-factory.bin`. Release assets `cr-box-factory-v<version>.bin` (full flash) and `cr-box-v<version>.ota.bin` (normal OTA).

- [ ] **Step 1: `static/index.html`**: plain page, title "CR-Box installer", ESP Web Tools `<esp-web-install-button manifest="./firmware-factory/manifest.json">` loaded from `https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module`, a note that it needs Chrome/Edge on desktop, and the steps: install → set Wi-Fi in the installer (improv) or join the open "CR-Box Hotspot" → adopt in HA's ESPHome add-on. Link to the repo README.
- [ ] **Step 2: `release.yml`**: `on: push: branches: [main]` and `workflow_dispatch`. `permissions: contents: write, pages: write, id-token: write`. `concurrency: pages`. Steps:
  1. checkout `fetch-depth: 0`; `VERSION=$(python3 -c "import sys; sys.path.insert(0,'scripts'); from check_version_bump import read_version; print(read_version(open('cr-box-core.yaml').read()))")`.
  2. If `git rev-parse -q --verify refs/tags/v$VERSION` succeeds and the event is `push`, end the job successfully (no build). `workflow_dispatch` continues but skips the tag/release steps when the tag exists.
  3. Host tests; `pip install esphome==2026.11.2`; compile `cr-box.yaml`, copy `firmware.ota.bin` to `dist/cr-box-v$VERSION.ota.bin`; compile `cr-box-factory.yaml`, copy `firmware.factory.bin` to `dist/cr-box-factory-v$VERSION.bin`.
  4. Build `site/`: copy `static/*`; `site/firmware-factory/cr-box-factory.bin`; write `site/firmware-factory/manifest.json`:
     ```json
     {"name": "CR-Box", "version": "<VERSION>", "new_install_prompt_erase": true,
      "builds": [{"chipFamily": "ESP32-C6", "parts": [{"path": "cr-box-factory.bin", "offset": 0}]}]}
     ```
  5. `actions/upload-pages-artifact` (path `site`) and `actions/deploy-pages` (job with `environment: github-pages`).
  6. If the tag is new: `git tag -a v$VERSION -m "v$VERSION"` as `github-actions[bot]`, push it, `gh release create v$VERSION dist/* --title v$VERSION --generate-notes`.
- [ ] **Step 3: Lint locally**: `python3 -c "import yaml,sys;[yaml.safe_load(open(f)) for f in sys.argv[1:]]" .github/workflows/*.yml` → no error. Generate the manifest locally with the same shell as step 4 and `python3 -m json.tool` it → valid, `chipFamily` is `ESP32-C6`.
- [ ] **Step 4: Commit and push.** (Release only runs after merge; the owner verifies it then, see Task 5.)

### Task 4: Docs

**Files:** Modify `README.md`, `AGENTS.md`, `docs/bringup.md`.

- [ ] **Step 1: README**: new "Install" section (Pages URL `https://cadejager.github.io/esp-cr-box/`, hotspot/improv, adopt in the add-on; updates come from the add-on). Replace the `secrets.yaml` Setup with "Build it yourself" using the `-s cr_fans_source components` command. Replace the USB warning with: USB is fine for flashing **only with the 12 V supply disconnected**. Update "Switching to Thread later" (no Wi-Fi secrets to drop).
- [ ] **Step 2: AGENTS.md**: layout table (core/normal/factory, `scripts/`, `static/`, workflows); commands with `-s cr_fans_source components` and both YAMLs; how `cr_fans` is sourced and why; releasing (bump `version` in `cr-box-core.yaml` in any PR touching firmware paths, CI enforces it; merge → tag, release, Pages); manual fallback (build both, `gh release create`, Pages won't update); testing after adoption (USB flash with 12 V off drops an adopted box out of HA until the owner reinstalls from the add-on, tell them; HA-side pre-merge tests: owner points adopted config `@main` → branch); remove `secrets.yaml`/`api_key` mentions except "never read it"; replace "USB must never be connected" with the 12 V-disconnected rule; pinned ESPHome version.
- [ ] **Step 3: bringup.md**: new section with checks: web install from Pages; "CR-Box Hotspot" open and captive portal saves Wi-Fi; improv over USB from the installer; device appears as `cr-box-xxxxxx` and Adopt works; add-on install over Wi-Fi; recalibration after update is acceptable.
- [ ] **Step 4: Commit and push.**

### Task 5: Hardware check and PR

- [ ] **Step 1:** Ask the owner to disconnect 12 V if the regulator is fitted. Flash factory over USB: `_venv/bin/esphome -s cr_fans_source components upload cr-box-factory.yaml --device /dev/ttyACM0`.
- [ ] **Step 2:** `PYTHONUNBUFFERED=1 timeout 60 _venv/bin/esphome -s cr_fans_source components logs cr-box-factory.yaml --device /dev/ttyACM0 > _logs.log 2>&1`; grep: name `cr-box-` + MAC suffix, AP `CR-Box Hotspot` started, improv serial/BLE set up, `cr_fans` calibrating/running lines.
- [ ] **Step 3: Power-cycle check:** after calibration finishes (log shows Running), unplug USB, replug, re-read the log: no recalibration (ranking restored from flash).
- [ ] **Step 4:** Mark the PR ready. Description: summary, owner steps (Pages source = **GitHub Actions**; Actions write permission already done), post-merge checks (release run green, tag `v1.0.0`, Pages installer works), migration notes (Wi-Fi re-entry, new `cr-box-xxxxxx` device, adopt in add-on, recalibration may run).
- [ ] **Step 5:** Tell the owner what landed and what to do on the board.
