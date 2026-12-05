# Apollo-style provisioning, web installer and releases

Date: 2026-12-05. Branch: `feat/apollo-provisioning`.

## Intent

Make CR-Box something anyone can install and run the way Apollo Automation's
devices work (reference: `ApolloAutomation/MSR-2`):

1. Open a web page in Chrome, plug the DEV-2 in over USB, click **Install**.
2. The firmware ships with **no secrets**. On first boot it has no Wi-Fi details
   and opens an **open** hotspot (captive portal). Wi-Fi details can also be
   given over USB (from the install page) or Bluetooth (HA's companion app).
3. Home Assistant discovers it. The ESPHome add-on (Device Builder) offers
   **Adopt**. Adopting writes a small local config that pulls this repo's YAML
   from GitHub and adds the owner's own API encryption key. From then on the
   add-on owns the device and updates it over Wi-Fi.

The owner wants this so other people can build a CR-Box from this repo. It also
fixes their own maintenance: the dev machine can't reach the board over the
network, but HA can, so adoption gives working OTA updates.

> **Update (owner decision, 2026-12-05, after implementation):** the fallback
> hotspot and captive portal are removed. Wi-Fi is set only through Improv:
> `improv_ble` moves into `packages/network-wifi.yaml` (every image) and
> `improv_serial` stays factory-only. Mentions of the hotspot below are historical.

## Goals

- Two firmware images built from shared config, like Apollo:
  - **factory**: what the web installer flashes. Adds `improv_serial` and
    `esp32_improv` (Wi-Fi setup over USB and Bluetooth).
  - **normal**: what a device becomes after adoption. Same, minus improv.
- Both images: no `!secret`, open fallback hotspot, `captive_portal`, API with no
  encryption key, OTA (`platform: esphome`) with no password, `safe_mode`,
  `esphome: project:` (name + version) and `dashboard_import` so Adopt works.
- Device name gets a MAC suffix (`name_add_mac_suffix: true`), so several boxes
  don't clash.
- Versioning: plain semver, `1.0.0` to start, in **one** place in the YAML. Git
  tags are `v1.0.0`.
- GitHub Pages site with an ESP Web Tools install button.
- GitHub Actions on GitHub-hosted runners (free for a public repo, no runner
  setup): PR checks, and on main a build + Pages deploy + tag + GitHub Release.
- AGENTS.md and README updated for the new flow, including a manual
  build-and-release fallback if Actions ever can't do it.

## Non-goals

- No built-in update entity (`update: http_request`, `ota: http_request`). The
  owner decided updates come only from the ESPHome add-on. Don't add it "for
  completeness".
- No beta channel, no "Firmware Channel" select, no second branch. Main is the
  only release line.
- No factory self-test script, no legacy-BLE image (Apollo-specific).
- No Firmware Version text sensor: HA's device page already shows the project
  version from `project:`. (Builder's call to revisit only if it doesn't.)
- No change to fan behaviour, pins, entities or the C++ logic.
- Thread is a later PR; keep all Wi-Fi bits in `packages/network-wifi.yaml`.

## Anti-goals (failure even if it "works")

- Any secret, key or password baked into a published image or committed.
- A PR's CI building the C++ from `main` instead of the PR's own code (CI would
  pass while testing the wrong thing).
- Relying on self-hosted runners or paid GitHub features. If GitHub-hosted
  Actions can't do the builds, fall back to the manual release process
  (option 3) instead of adding infrastructure.
- Copying Apollo's reusable workflow (`ApolloAutomation/Workflows`): we write our
  own so builds don't depend on a third party's repo.

## Constraints

- Board: Apollo DEV-2, ESP32-C6, 8 MB flash, esp-idf. ESP Web Tools must support
  ESP32-C6 (use a current version).
- Repo is public: `cadejager/esp-cr-box`. Pages URL will be
  `https://cadejager.github.io/esp-cr-box/`.
- The agent GitHub account is not an admin. The **owner** must, once:
  - Settings → Pages → Source: **GitHub Actions**.
  - Settings → Actions → General → Workflow permissions: read and write
    (done by the owner on 2026-12-05).
  The PR description must list these steps.
- Adopted configs pull this repo from GitHub, so they can't see a local
  `components/` folder. The shared config must load `cr_fans` from
  `github://cadejager/esp-cr-box` (ref `main`).
- Local development must still build the working tree's C++ (the owner flashes
  over USB from this machine), and PR CI must build the PR's C++.
- Fan calibration **must** survive power failures (existing flash persistence;
  don't break it). It need not survive firmware updates (owner: recalibrating
  after an update is cheap and fine). Don't add code to preserve it. Leaving the `cr_fans_ranking_v2` key
  unchanged costs nothing, so leave it as is.
- AGENTS.md rules still apply: host tests pass, `esphome compile` succeeds for
  every image, flash over USB and read the log if the board is attached.
- USB flashing stays possible after the 5 V regulator is fitted, as long as the
  12 V supply is **disconnected** while USB is plugged in (owner's statement;
  replaces the current "USB must never be connected once the regulator is
  fitted" wording in AGENTS.md and README).

## Approaches considered

1. **Own GitHub workflow (chosen).** PR workflow runs host tests and compiles
   both images. Main workflow, when the version changed, builds, deploys Pages,
   tags and releases. Everything lives in this repo and follows the owner's
   tagging rule.
2. **Reuse Apollo's shared workflow.** Less code, but tied to their naming, beta
   channel and repo; their changes could break our builds. Rejected.
3. **No CI; build locally and upload to a release.** Simple, but PRs aren't
   checked and Pages depends on someone remembering. Kept only as the fallback
   if option 1 can't run on free hosted runners.

The owner picked option 1, with option 3 as fallback.

## Design

### Files

Layout follows Apollo's pattern (shared core + thin per-image files). Exact
names are the builder's call; proposal:

| File | Role |
|---|---|
| `cr-box-core.yaml` | Everything shared: `substitutions` (`name: cr-box`, `version: "1.0.0"`), `esp32`, pins, sensors, entities, LED logic, `logger`, `api:` (no key), `ota` (no password), `safe_mode`, the network package, and `external_components` for `cr_fans`. |
| `cr-box.yaml` | **Normal** image: `esphome:` name/friendly name, `name_add_mac_suffix`, `project:` (`name: cadejager.cr-box`, `version: ${version}`), `dashboard_import` (`package_import_url: github://cadejager/esp-cr-box/cr-box.yaml@main`, `import_full_config: false`), includes core. |
| `cr-box-factory.yaml` | **Factory** image: same as normal plus `improv_serial:` and `esp32_improv: authorizer: none`. Its `dashboard_import` points at `cr-box.yaml`, so adopting a factory-flashed device gives the normal config. |
| `packages/network-wifi.yaml` | `wifi:` with no SSID/password, `ap: ssid: "CR-Box Hotspot"` with **no password**, `captive_portal`, WiFi Signal sensor. |
| `static/index.html` | Install page (ESP Web Tools button → factory manifest), a short "what happens next" (join hotspot or use improv, then Adopt in HA), link to the repo. |
| `.github/workflows/ci.yml` | PR: host tests, `esphome config` + `esphome compile` both images. |
| `.github/workflows/release.yml` | Push to main (+ manual run): see below. |

Whether `cr-box.yaml` stays the file name used for local dev or a separate dev
file is added is the builder's call, as long as the two constraints below hold.

`secrets.yaml.example` is deleted; nothing reads `secrets.yaml` any more (leave
the owner's local file alone; it stays gitignored).

### Loading `cr_fans` from local vs GitHub

Requirements: adopted devices load it from `github://cadejager/esp-cr-box@main`;
local builds and PR CI build the checked-out code. Mechanism is the builder's
call. One workable option: make the external component source a substitution
defaulting to the GitHub URL, and override it on the command line for local/CI
builds (`esphome -s <key> <value> compile ...`). Verify that ESPHome accepts the
chosen form before building on it, and document the local command in AGENTS.md.

### Release workflow (`release.yml`)

On push to `main` (and `workflow_dispatch`):

1. Read `version` from the core YAML.
2. If tag `v<version>` already exists, stop (no release, no Pages deploy).
   Manual dispatch may force a Pages redeploy without a new tag.
3. Run host tests. Build both images on a GitHub-hosted runner (ESPHome's
   official `esphome/build-action` or plain `pip install esphome`; builder's
   call). Pin the ESPHome version used in CI and record it in AGENTS.md.
4. Assemble the Pages site: `static/` + the factory image's ESP Web Tools
   manifest and binary (e.g. `firmware-factory/manifest.json`). Deploy with
   `actions/upload-pages-artifact` + `actions/deploy-pages`.
5. Create annotated tag `v<version>` on that commit and a GitHub Release with
   both images attached (factory full-flash `.bin` and the normal OTA `.bin`).

If GitHub-hosted runners turn out unable to do this (they should be able to),
drop `release.yml` and document option 3 in AGENTS.md instead.

### Releasing (for AGENTS.md)

Bump `version` in the core YAML in the PR. When the owner merges it, CI tags,
releases and redeploys Pages. Adopted devices pick it up when the owner
clicks **Install** on the device in the ESPHome add-on (the add-on's update badge
tracks ESPHome versions, not CR-Box releases). Fallback (no CI): build both images locally, create the tag and
a GitHub Release with the `.bin` files, and note Pages won't update.

### Version-bump check (owner decision)

`ci.yml` fails a PR that changes firmware without raising `version`. Firmware
paths: `*.yaml` at the repo root, `packages/**`, `components/**`. Docs, tests,
workflows and `static/` don't count. "Raised" means the PR's `version` is greater
(semver compare) than the newest `v*` tag; with no tag yet, any valid version
passes. The check must work for PRs from branches in this repo (fetch tags in
checkout).

### Testing on hardware after adoption (owner decision)

Owner expects few changes after this one. The process for now is manual:

- **Bench (USB) testing** stays as today: the agent builds from the working tree
  and flashes over USB (12 V disconnected), and reads the serial log. That image
  has no API key, so an adopted box drops out of HA until the owner reinstalls
  it from the add-on. Tell the owner this after any USB flash of an adopted box.
- **HA-side testing before merge**: the owner changes `@main` to the PR branch in
  the `packages:` URL of their adopted config and also adds
  `cr_fans_source: github://cadejager/esp-cr-box@<branch>` under `substitutions:`
  (otherwise the C++ still comes from `@main`), installs, then reports back and
  removes both changes after merge. AGENTS.md describes this.
- Giving agents direct access to HA logs (e.g. an ESPHome/HA MCP server) is the
  owner's to investigate later; out of scope here.

### Docs

- README: replace the `secrets.yaml` setup with: install from the Pages link,
  connect to Wi-Fi (hotspot or improv), adopt in HA. Keep a "build it yourself"
  section for developers. Update "Switching to Thread later" (no Wi-Fi secrets
  to drop any more).
- AGENTS.md: new file layout, local build/flash commands, how `cr_fans` is
  sourced, release process and fallback, remove `secrets.yaml` mentions.
- `docs/bringup.md`: add checks for web install, hotspot setup, improv, adoption,
  and OTA from HA after adoption.

### Migrating the owner's existing box

After flashing the new normal image over USB: Wi-Fi details are wiped (expected;
re-enter via the hotspot), the device appears as `cr-box-xxxxxx` (new HA
device), and it needs adopting in the add-on. Calibration may or may not
survive; either is fine. Tell
the owner this after the flash.

## Left to the builder

- Exact file names and how the core/normal/factory split is expressed.
- The local-vs-GitHub component mechanism (within the constraints above).
- ESPHome version to pin, build-action vs pip, workflow structure.
- Install page styling (keep it plain).
