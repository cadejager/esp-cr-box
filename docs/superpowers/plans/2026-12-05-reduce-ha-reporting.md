# Reduce Reporting to Home Assistant Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Per-fan RPM/PWM become diagnostic and reported only while a "Fan Diagnostics" switch is on; "Fan RPM" reports on a ≥10 RPM change plus a 15 min heartbeat.

**Architecture:** YAML only, in `cr-box.yaml`. The tach `pulse_meter` sensors become internal (the `cr_fans` supervisor keeps reading them); HA-facing `copy` sensors carry the names. A filter lambda gated on the switch sits on those copies and on the `cr_fans` `duty:` sensors. No C++ changes.

**Tech Stack:** ESPHome 2026.11.2 (`/home/chris/src/esp-cr-box-impl/_venv`, or create `_venv` per AGENTS.md), ESP32-C6, esp-idf.

**Spec:** `docs/superpowers/specs/2026-12-05-reduce-ha-reporting-design.md`

## Global Constraints

- Switch name exactly `Fan Diagnostics`; `entity_category: diagnostic`; `optimistic: true`; `restore_mode: RESTORE_DEFAULT_OFF`.
- HA entity names unchanged: `Fan 1 RPM` … `Fan 4 RPM`, `Fan 1 PWM` … `Fan 4 PWM`, `Fan RPM`.
- Switch off = drop values (filter returns `{}`); never publish NaN/unknown.
- Fan RPM: pass changes of 10 RPM or more (`delta` passes `> threshold`, values are whole RPM, so use `delta: 9.5`), plus `heartbeat: 15min`.
- Rank, Fans Detected, Uptime: unchanged.
- The supervisor's inputs (`rpm_sensor: fanN_rpm`) must stay the raw tach sensors, unaffected by the switch.
- Flash over USB only; a config change wipes Wi-Fi credentials (expected; tell the owner).

## Review Focus

- Switch off at boot (fresh install): fans must still be ranked/calibrated and gap-controlled — check the 5 s `cr_fans` DEBUG log shows RPM for each fan with the switch off (Task 3).
- Switch toggled on while running: Fan N RPM appears within ~2 s; PWM appears on its next change (acceptable per spec) (Task 3).
- Fan stops (HA off): Fan RPM drops to 0 promptly, not after 15 min — delta passes it (Task 3).
- Unpopulated channel (fan 3/4): copy sensors stay at 0 / don't error with switch on (Task 3).
- HA history carry-over: object IDs still `sensor.cr_box_fan_1_rpm` etc. — confirm via `esphome config` output names (Task 1).

---

### Task 1: Fan Diagnostics switch gating per-fan RPM and PWM

**Files:**
- Modify: `cr-box.yaml` (`sensor:` pulse_meter blocks, `cr_fans:` `duty:` blocks, `switch:`)

**Interfaces:**
- Produces: switch id `fan_diagnostics`; raw tach ids stay `fan1_rpm`…`fan4_rpm`; new copy ids `fan1_rpm_report`…`fan4_rpm_report`.

- [ ] **Step 1: Add the switch** under `switch:` — `name: "Fan Diagnostics"`, `id: fan_diagnostics`, `icon: mdi:fan-alert`, plus the Global Constraints values.
- [ ] **Step 2: Make tachs internal.** In each of the four `pulse_meter` sensors, remove `name:` and add `internal: true`. Keep `id`, pin, filters and everything else. Update the comment to say these feed the controller and HA sees the copies.
- [ ] **Step 3: Add four copy sensors**, one per fan:

```yaml
  - platform: copy
    source_id: fan1_rpm
    id: fan1_rpm_report
    name: "Fan 1 RPM"
    entity_category: diagnostic
    filters:
      - lambda: |-
          if (!id(fan_diagnostics).state) return {};
          return x;
```

- [ ] **Step 4: Gate PWM.** Add the same `filters: - lambda` block to each `duty:` under `cr_fans: fans:`.
- [ ] **Step 5: Validate.** Run `_venv/bin/esphome config cr-box.yaml`. Expected: exits 0; output shows four `copy` sensors named `Fan N RPM` with `entity_category: diagnostic`, and the four pulse_meters with `internal: true`.
- [ ] **Step 6: Commit** `cr-box.yaml` — "Gate per-fan RPM and PWM reports behind Fan Diagnostics switch".

### Task 2: Throttle Fan RPM

**Files:**
- Modify: `cr-box.yaml` (`cr_fans:` `fan_rpm:`), `README.md` ("Before final release" section and entity list)

- [ ] **Step 1: Add filters** to `fan_rpm:` and replace its comment with one saying it's the main speed entity, reported on a ≥10 RPM change or every 15 min:

```yaml
    filters:
      - or:
          - delta: 9.5
          - heartbeat: 15min
```

- [ ] **Step 2: Update README.** Remove the `disabled_by_default` instruction from "Before final release" (keep the DEBUG-log note). Document the Fan Diagnostics switch (off by default, gates Fan 1–4 RPM/PWM) and the Fan RPM reporting rule wherever the README lists entities.
- [ ] **Step 3: Validate and compile.** `_venv/bin/esphome config cr-box.yaml` exits 0, then `_venv/bin/esphome compile cr-box.yaml` ends with `SUCCESS`. Host tests are unaffected but run them: `cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests --output-on-failure` → all pass.
- [ ] **Step 4: Commit** `cr-box.yaml README.md` — "Report Fan RPM on 10 RPM changes plus a 15 min heartbeat".

### Task 3: On-device check (owner present, USB)

- [ ] **Step 1:** If `/dev/ttyACM0` exists, `_venv/bin/esphome upload cr-box.yaml --device /dev/ttyACM0`. Tell the owner Wi-Fi credentials need re-entering. If no board is attached, skip to Step 3 and say so in the PR.
- [ ] **Step 2:** `PYTHONUNBUFFERED=1 timeout 60 _venv/bin/esphome logs cr-box.yaml --device /dev/ttyACM0 > _logs.log 2>&1`; `grep cr_fans _logs.log`. Expected: state reaches Running, DEBUG lines show per-fan RPM with the switch off; no `[sensor]` publish lines for `Fan N RPM`/`Fan N PWM`.
- [ ] **Step 3:** Add a short "Reporting" section to `docs/bringup.md` listing the Review Focus checks above as rows (Pass/Not yet run), filled in from what was observed. Commit — "Bring-up: reporting checks".
