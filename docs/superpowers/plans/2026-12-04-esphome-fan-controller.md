# CR-Box Fan Controller Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** ESPHome firmware for an Apollo DEV-2 (ESP32-C6) that runs 1–4 PWM fans from one HA percentage, holding each fan a set RPM gap below the next-faster one.

**Architecture:** All decision logic (gap maths, follower stepping, ranking, boot/calibration state machine) is plain C++ with no ESPHome includes, unit-tested on the host with g++/CMake. A thin ESPHome external component (`cr_fans`) feeds it RPM readings and `millis()`, writes its duties to `ledc` outputs, and persists the ranking. YAML wires HA entities, the status LED and the BT button to the component.

**Tech Stack:** ESPHome (latest stable, installed with `uv`), ESP-IDF framework, C++17, CMake + g++ for host tests.

**Spec:** `docs/superpowers/specs/2026-12-04-esphome-fan-controller-design.md`

## Global Constraints

- Board: `esp32: variant: esp32c6`, `framework: type: esp-idf`, `flash_size: 8MB` (fall back to 4MB if the first USB boot log says so).
- Pins: PWM fans 1–4 = GPIO18, 19, 20, 21; tach fans 1–4 = GPIO22, 23, 2, 6; RGB LED (WS2812, GRB) = GPIO3; BT button = GPIO9. Don't use GPIO 4, 5, 15; leave 0, 1, 16, 17 free.
- PWM: `ledc`, 25 kHz, `inverted: true` (2N3904 open-collector stage).
- Tach: `pulse_meter`, 2 pulses/rev (RPM = pulses/min × 0.5), input pull-up enabled on every tach pin.
- Gaps: `gap_k = base + (k−1) × increase`; defaults base 75, increase 25; HA ranges base 50–300, increase 0–100, step 5.
- Tuning defaults: presence 200 RPM, spin-up 10 s, calibration average 5 s, control tick 2 s, deadband 15 RPM, gain 0.02 %/RPM, max step 2 %.
- HA 0%/off → 0% duty, passed straight through. No minimum-duty floor.
- Never save an empty ranking. Only a fan **added** at boot triggers calibration; a missing fan keeps the saved ranking.
- Status LED is off in normal operation.
- Networking lives only in `packages/network-wifi.yaml` (future Thread swap).
- `secrets.yaml`, `.esphome/` and `_*` are gitignored.

## Review Focus

- Tach glitches (fan 2 on the weak internal pull-up) producing absurd RPM spikes → ignore implausible readings instead of chasing them (Task 1 `sanitize_rpm` test).
- HA changes the percentage during calibration → calibration finishes at 100%, then the new percentage applies (Task 2 test).
- Recalibrate pressed while already calibrating → ignored, no restart loop (Task 2 test).
- A fan unplugged or stalled while running → the fan below it chains to the next spinning fan above instead of dropping to 0 (Task 2 test).
- Gap numbers changed while running → followers retarget on the next tick without a reset or jump (Task 2 test).

## File Structure

```
.gitignore
README.md                         # what it is, wiring, build/flash commands
cr-box.yaml                       # main ESPHome config
packages/network-wifi.yaml        # wifi + fallback AP (the only network file)
secrets.yaml.example
components/cr_fans/
  __init__.py                     # ESPHome codegen/schema
  fan_logic.h / fan_logic.cpp     # pure maths (Task 1)
  fan_supervisor.h / .cpp         # pure state machine (Task 2)
  cr_fans.h / cr_fans.cpp         # ESPHome glue (Task 3)
tests/
  CMakeLists.txt
  check.h                         # ~20-line assert macro harness
  test_fan_logic.cpp
  test_fan_supervisor.cpp
docs/bringup.md                   # hardware bring-up checklist (Task 5)
```

---

### Task 1: Pure fan maths + host test harness

**Files:**
- Create: `components/cr_fans/fan_logic.h`, `components/cr_fans/fan_logic.cpp`
- Create: `tests/CMakeLists.txt`, `tests/check.h`, `tests/test_fan_logic.cpp`
- Create: `.gitignore` (`secrets.yaml`, `.esphome/`, `build/`, `_*`)

**Interfaces (namespace `cr_fans::logic`):**
- Produces:
  - `constexpr int kMaxFans = 4; constexpr float kMaxPlausibleRpm = 5000.0f;`
  - `using RpmArray = std::array<float, kMaxFans>; using DutyArray = std::array<float, kMaxFans>;` (duty in percent 0–100)
  - `struct Gaps { float base = 75.0f; float increase = 25.0f; };`
  - `struct StepTuning { float deadband_rpm = 15.0f; float gain_pct_per_rpm = 0.02f; float max_step_pct = 2.0f; };`
  - `float gap_at(int position, const Gaps &g);` position 1 = gap between 1st and 2nd fan.
  - `float follower_step(float duty_pct, float actual_rpm, float target_rpm, const StepTuning &t);`
  - `float sanitize_rpm(float raw, float previous);`
  - `uint8_t present_mask(const RpmArray &rpm, float threshold_rpm);` bit i set if `rpm[i] >= threshold`.
  - `std::vector<uint8_t> rank_by_rpm(const RpmArray &rpm, uint8_t mask);` channels in `mask`, fastest first, ties broken by lower channel index.
  - `enum class BootAction { UseSaved, Calibrate };`
  - `BootAction decide_boot(bool saved_valid, uint8_t saved_mask, uint8_t now_mask);`

- [ ] **Step 1: Write `tests/check.h` and `tests/CMakeLists.txt`**

`check.h`: a `CHECK(cond)` and `CHECK_NEAR(a, b, eps)` macro that print file:line on failure and bump a global failure count, plus a `TEST(name)` registration and `main` that runs all tests and returns non-zero on any failure. CMake: C++17, `-Wall -Wextra -Werror`, one executable per `test_*.cpp`, each linking the `.cpp` files under `components/cr_fans/` whose names start with `fan_`, registered with `add_test`.

- [ ] **Step 2: Write the failing tests in `tests/test_fan_logic.cpp`**

```cpp
TEST(gap_at_defaults) {
  Gaps g;  // 75 / 25
  CHECK_NEAR(gap_at(1, g), 75, 1e-3);
  CHECK_NEAR(gap_at(2, g), 100, 1e-3);
  CHECK_NEAR(gap_at(3, g), 125, 1e-3);
  CHECK_NEAR(gap_at(2, Gaps{100, 25}), 125, 1e-3);
  CHECK_NEAR(gap_at(3, Gaps{75, 0}), 75, 1e-3);
}
TEST(follower_step_deadband) {
  StepTuning t;
  CHECK_NEAR(follower_step(40, 1010, 1000, t), 40, 1e-3);   // within 15 RPM: no change
}
TEST(follower_step_direction_and_cap) {
  StepTuning t;
  CHECK_NEAR(follower_step(40, 1050, 1000, t), 39, 1e-3);   // 50 RPM fast → −1 %
  CHECK_NEAR(follower_step(40, 900, 1000, t), 42, 1e-3);    // 100 RPM slow → +2 % (cap)
  CHECK_NEAR(follower_step(40, 500, 1000, t), 42, 1e-3);    // capped at 2 %
}
TEST(follower_step_clamps) {
  StepTuning t;
  CHECK_NEAR(follower_step(1, 900, 500, t), 0, 1e-3);
  CHECK_NEAR(follower_step(99, 500, 900, t), 100, 1e-3);
}
TEST(sanitize_rpm_rejects_junk) {
  CHECK_NEAR(sanitize_rpm(NAN, 800), 0, 1e-3);      // no reading yet / timed out = stopped
  CHECK_NEAR(sanitize_rpm(-5, 800), 0, 1e-3);
  CHECK_NEAR(sanitize_rpm(9000, 800), 800, 1e-3);   // glitch: keep previous
  CHECK_NEAR(sanitize_rpm(1200, 800), 1200, 1e-3);
}
TEST(present_mask_threshold) {
  CHECK(present_mask({1500, 0, 199, 200}, 200) == 0b1001);
}
TEST(rank_by_rpm_orders_and_skips_absent) {
  auto r = rank_by_rpm({1480, 1510, 0, 1490}, 0b1011);
  CHECK(r == (std::vector<uint8_t>{1, 3, 0}));
  CHECK(rank_by_rpm({1500, 1500, 0, 0}, 0b0011) == (std::vector<uint8_t>{0, 1}));
  CHECK(rank_by_rpm({0, 0, 0, 0}, 0).empty());
}
TEST(decide_boot_rules) {
  CHECK(decide_boot(false, 0, 0b0011) == BootAction::Calibrate);
  CHECK(decide_boot(true, 0b0011, 0b0011) == BootAction::UseSaved);
  CHECK(decide_boot(true, 0b0011, 0b0001) == BootAction::UseSaved);   // missing fan
  CHECK(decide_boot(true, 0b0011, 0b0000) == BootAction::UseSaved);   // all stopped at 0 %
  CHECK(decide_boot(true, 0b0011, 0b0111) == BootAction::Calibrate);  // fan added
}
```

- [ ] **Step 3: Configure and run; verify failure**

Run: `cmake -S tests -B build && cmake --build build`
Expected: build fails, `fan_logic.h` not found.

- [ ] **Step 4: Implement `fan_logic.h/.cpp`** to the Interfaces above. `follower_step`: `err = target − actual`; if `|err| <= deadband` return `duty`; else `duty + clamp(err × gain, −max_step, +max_step)`, then clamp to [0, 100]. No ESPHome includes.

- [ ] **Step 5: Run tests**

Run: `cmake --build build && ctest --test-dir build --output-on-failure`
Expected: all tests pass.

- [ ] **Step 6: Commit**

```bash
git add .gitignore components/cr_fans/fan_logic.* tests/
git commit -m "feat: pure fan gap/step/ranking logic with host tests"
```

---

### Task 2: Pure supervisor state machine

**Files:**
- Create: `components/cr_fans/fan_supervisor.h`, `components/cr_fans/fan_supervisor.cpp`
- Test: `tests/test_fan_supervisor.cpp`

**Interfaces (namespace `cr_fans::logic`):**
- Consumes: everything from Task 1.
- Produces:
  - `enum class State : uint8_t { Booting, Calibrating, Running };`
  - `struct Ranking { uint8_t order[kMaxFans]; uint8_t count; uint8_t mask; };` (POD, persisted as-is)
  - `struct Timing { uint32_t spinup_ms = 10000; uint32_t average_ms = 5000; uint32_t tick_ms = 2000; float presence_rpm = 200.0f; };`
  - `class Supervisor` with:
    - `Supervisor(Timing timing = {}, StepTuning tuning = {});`
    - `void begin(uint32_t now_ms, std::optional<Ranking> saved);`
    - `void set_percent(float pct);` valid any time, including before `begin`.
    - `void set_gaps(Gaps g);`
    - `void request_calibration(uint32_t now_ms);` no-op while `Calibrating`.
    - `void update(uint32_t now_ms, const RpmArray &rpm);` (rpm already sanitized)
    - `const DutyArray &duties() const; State state() const; const Ranking &ranking() const;`
    - `bool take_ranking_to_save(Ranking *out);` true exactly once after a calibration that found ≥ 1 fan.

**Behaviour the tests pin:**
- **Booting:** all duties = percent. Once `spinup_ms` has passed since `begin`, take `present_mask(rpm)`, then `decide_boot`. UseSaved → Running with the saved ranking. Calibrate → Calibrating.
- **Calibrating:** all duties 100. Wait `spinup_ms`, then average each channel's rpm over every `update` in the next `average_ms`. Then mask = present over the averages, ranking = `rank_by_rpm`, flag for save if count ≥ 1, and go to Running with all duties = percent.
- **Running:** every `tick_ms`, walk `ranking.order`, with `ref` unset and `pos = 0`:
  - no `ref`: duty = percent.
  - `ref` set: target = ref − `gap_at(pos)`; duty = `follower_step(duty, rpm, target)`.
  - When this fan is active (rpm ≥ presence): `ref` = its rpm and `pos++`.
  - Channels not in the ranking: duty = percent.
- `set_percent` while Running also resets every follower duty to the new percent immediately.

- [ ] **Step 1: Write the failing tests**

Test helpers in the test file:
- `run(sup, from_ms, to_ms, rpm)` calls `update` every 100 ms from `from_ms` up to and including `to_ms`.
- `running_with(order, pct)` builds a `Ranking` from `order` (mask = its channels), calls `set_percent(pct)` and `begin(0, ranking)`, then `run`s 0–10100 with 600 RPM on those channels. It returns a Supervisor in `Running`.

```cpp
TEST(no_saved_ranking_calibrates_and_ranks) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 620, 0, 0});           // boot spin-up
  CHECK(s.state() == State::Calibrating);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run(s, 10000, 25100, {1480, 1510, 0, 0});     // calibration spin-up + average
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().count == 2 && s.ranking().order[0] == 1 && s.ranking().order[1] == 0);
  Ranking saved; CHECK(s.take_ranking_to_save(&saved)); CHECK(!s.take_ranking_to_save(&saved));
  CHECK_NEAR(s.duties()[1], 30, 1e-3);
}
TEST(saved_ranking_skips_calibration_and_missing_fan_keeps_it) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{1, 0, 0, 0}, 2, 0b0011});
  run(s, 0, 10100, {0, 700, 0, 0});              // fan 0 missing
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().mask == 0b0011);
  Ranking r; CHECK(!s.take_ranking_to_save(&r));
}
TEST(added_fan_triggers_calibration) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{0, 0, 0, 0}, 1, 0b0001});
  run(s, 0, 10100, {700, 690, 0, 0});
  CHECK(s.state() == State::Calibrating);
}
TEST(follower_steps_toward_leader_minus_gap) {
  Supervisor s = running_with({1, 0}, 50);       // helper: saved ranking, percent 50, booted
  run(s, 20000, 22100, {800, 1000, 0, 0});       // target for fan 0 = 1000 − 75 = 925
  CHECK(s.duties()[0] > 50);
  CHECK_NEAR(s.duties()[1], 50, 1e-3);           // leader open-loop
}
TEST(stalled_leader_followers_chain_past_it) {
  Supervisor s = running_with({1, 0, 3}, 50);
  run(s, 20000, 22100, {900, 0, 0, 980});        // leader (1) unplugged
  CHECK_NEAR(s.duties()[0], 50, 1e-3);           // fan 0 is effectively the leader
  CHECK(s.duties()[3] < 50);                     // fan 3 chases 900 − 75
}
TEST(leader_stopped_at_zero_percent_followers_zero) {
  Supervisor s = running_with({1, 0}, 0);
  run(s, 20000, 22100, {0, 0, 0, 0});
  CHECK_NEAR(s.duties()[0], 0, 1e-3);
}
TEST(percent_change_during_calibration_applies_after) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 12000, {600, 620, 0, 0});
  s.set_percent(80);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run(s, 12000, 25100, {1480, 1510, 0, 0});
  CHECK_NEAR(s.duties()[1], 80, 1e-3);
}
TEST(recalibrate_while_calibrating_ignored) {
  Supervisor s; s.begin(0, std::nullopt);
  run(s, 0, 12000, {600, 620, 0, 0});
  s.request_calibration(12000);
  run(s, 12000, 25100, {1480, 1510, 0, 0});
  CHECK(s.state() == State::Running);           // didn't restart the 15 s
}
TEST(gap_change_retargets_without_reset) {
  Supervisor s = running_with({1, 0}, 50);
  run(s, 20000, 22100, {925, 1000, 0, 0});       // on target: unchanged
  float before = s.duties()[0];
  s.set_gaps(Gaps{150, 25});
  run(s, 22100, 24200, {925, 1000, 0, 0});       // now target 850 → step down ≤ 2 %
  CHECK(s.duties()[0] < before && s.duties()[0] >= before - 4.0f);  // ≤ 2 ticks × 2 %
}
```

- [ ] **Step 2: Run; verify failure**

Run: `cmake -S tests -B build && cmake --build build`
Expected: fails, `fan_supervisor.h` not found.

- [ ] **Step 3: Implement `Supervisor`** to the Interfaces and Behaviour above. Wrap-safe time comparisons (`now - start >= dur` on `uint32_t`).

- [ ] **Step 4: Run tests**

Run: `cmake --build build && ctest --test-dir build --output-on-failure`
Expected: all Task 1 and Task 2 tests pass.

- [ ] **Step 5: Commit**

```bash
git add components/cr_fans/fan_supervisor.* tests/test_fan_supervisor.cpp tests/CMakeLists.txt
git commit -m "feat: boot/calibration/control supervisor with host tests"
```

---

### Task 3: ESPHome component + core YAML that compiles

**Files:**
- Create: `components/cr_fans/__init__.py`, `components/cr_fans/cr_fans.h`, `components/cr_fans/cr_fans.cpp`
- Create: `cr-box.yaml`, `packages/network-wifi.yaml`, `secrets.yaml.example`

**Interfaces:**
- Consumes: `Supervisor`, `Ranking`, `sanitize_rpm`, `Gaps` from Tasks 1–2.
- Produces (C++ class `esphome::cr_fans::CrFans : public Component`, used from YAML lambdas in Task 4):
  - `void set_percent(float pct);` `void set_gaps(float base, float increase);` `void recalibrate();`
  - `logic::State state() const;` `uint8_t fans_detected() const;`
- YAML schema (`cr_fans:`): `id`, and `fans:` a list of 1–4 entries with `output:` (FloatOutput id), `rpm_sensor:` (Sensor id), optional `rank:` (sensor schema). Optional top-level `fans_detected:` (sensor schema). `setup_priority::DATA`.

- [ ] **Step 1: Install ESPHome locally**

Run: `uv venv _venv && uv pip install --python _venv esphome && _venv/bin/esphome version`
Expected: prints a version (2025.x or later).

- [ ] **Step 2: Write `cr_fans.h/.cpp` and `__init__.py`**

- `setup()` loads `Ranking` from `global_preferences->make_preference<logic::Ranking>(fnv1_hash("cr_fans_ranking"))`. A loaded ranking is valid only if `count` is 1–4.
- `loop()`:
  - read each `rpm_sensor->state` through `sanitize_rpm`, then `update(millis(), rpm)`;
  - write each duty to its output as `duty/100`, only when it has changed;
  - save when `take_ranking_to_save` returns true;
  - publish the rank sensors (1-based, NaN for unranked channels) and `fans_detected` when the ranking changes.
- Log every state transition and ranking at INFO. Add the files under `components/cr_fans/` whose names start with `fan_` to the build via the component sources (they're in the component dir, so ESPHome compiles them automatically).

- [ ] **Step 3: Write `cr-box.yaml`, the network package and the secrets example**

`cr-box.yaml`:
- `esphome:` `name: cr-box`; `external_components: [{source: {type: local, path: components}}]`; `packages: network: !include packages/network-wifi.yaml`.
- `api:` with `encryption: key: !secret api_key`; `ota: [{platform: esphome, password: !secret ota_password}]`; `logger:`.
- Board settings from Global Constraints.
- 4× `output: platform: ledc` (25 kHz, inverted).
- 4× `sensor: platform: pulse_meter`:
  - `pin` with `mode: {input: true, pullup: true}`, `internal_filter: 2ms`, `timeout: 2s`;
  - `filters: [multiply: 0.5, sliding_window_moving_average: {window_size: 4, send_every: 1}]`;
  - `unit_of_measurement: RPM`, named "Fan N RPM".
- `cr_fans:` listing all 4 fans, rank sensors "Fan N Rank", and `fans_detected: {name: Fans Detected}`.
- `fan: platform: template`:
  - `name: Air Purifier`, `speed_count: 100`, `restore_mode: RESTORE_DEFAULT_OFF`;
  - an `on_state` trigger calling `id(cr).set_percent(fan->state ? fan->speed : 0)`, using the trigger's fan handle.
- `number: platform: template`, both `optimistic: true` and `restore_value: true`, each `on_value` calling `id(cr).set_gaps(...)`:
  - "Gap": 50–300, step 5, initial 75;
  - "Gap increase": 0–100, step 5, initial 25.
- `button: platform: template` "Recalibrate", `on_press` calling `id(cr).recalibrate()`.
- Diagnostics: `wifi_signal`, `uptime`, `version`.

`packages/network-wifi.yaml`: `wifi:` with `ssid/password: !secret`, `ap:` fallback "CR-Box Fallback", plus `captive_portal:`. Nothing else.

- [ ] **Step 4: Validate and compile**

Run: `cp secrets.yaml.example secrets.yaml && _venv/bin/esphome config cr-box.yaml && _venv/bin/esphome compile cr-box.yaml`
Expected: `INFO Successfully compiled program.` (The first compile downloads the ESP-IDF toolchain, which takes several minutes.) If `on_state` or the template fan API differs in the installed version, adapt to it and note it in the commit message.

- [ ] **Step 5: Re-run host tests** (`ctest --test-dir build`); expected: pass.

- [ ] **Step 6: Commit**

```bash
git add components/cr_fans/__init__.py components/cr_fans/cr_fans.* cr-box.yaml packages/ secrets.yaml.example
git commit -m "feat: ESPHome cr_fans component and base config"
```

---

### Task 4: Status LED and BT-button recalibration

**Files:**
- Modify: `cr-box.yaml`

**Interfaces:**
- Consumes: `id(cr).state()`, `id(cr).fans_detected()`, `id(cr).recalibrate()` from Task 3.

- [ ] **Step 1: Add the LED**

- `light: platform: esp32_rmt_led_strip`, GPIO3, WS2812, GRB, `num_leds: 1`, `id: status_led`, `internal: true`, `default_transition_length: 0s`.
- `switch: platform: template` "Status LED": `optimistic`, `restore_mode: RESTORE_DEFAULT_ON`, `entity_category: config`.
- A `globals` `boot_done` bool.
- `esphome: on_boot` at priority −100: red, green, blue for ~0.6 s each, then off, then `boot_done = true`.
- An `interval: 500ms` lambda that sets the LED by priority:
  1. `!boot_done` → leave it alone;
  2. switch off → off;
  3. `state() == Calibrating` → blue, toggled each tick to pulse;
  4. `!wifi::global_wifi_component->is_connected() || !api::global_api_server->is_connected()` → amber;
  5. `state() == Running && fans_detected() == 0` → red;
  6. otherwise → off.

  Write to the LED only when the colour changes.

- [ ] **Step 2: Add the BT button**

`binary_sensor: platform: gpio`, `pin: {number: GPIO9, inverted: true, mode: {input: true, pullup: true}}`, `internal: true`, `on_multi_click: [{timing: ["ON for at least 5s"], then: lambda: id(cr).recalibrate();}]`.

- [ ] **Step 3: Compile**

Run: `_venv/bin/esphome compile cr-box.yaml`
Expected: `Successfully compiled program.`

- [ ] **Step 4: Commit**

```bash
git add cr-box.yaml
git commit -m "feat: status LED states and BT long-press recalibration"
```

---

### Task 5: README, bring-up checklist, flash and verify on the 2-fan box

**Files:**
- Create: `README.md`, `docs/bringup.md`

- [ ] **Step 1: Write `README.md`.** What it is; the wiring table and the per-fan transistor/pull-up circuit from the spec; the USB-vs-5V warning; commands (`uv venv _venv && uv pip install --python _venv esphome`, `_venv/bin/esphome run cr-box.yaml`, host tests via `cmake`/`ctest`); how to switch to Thread later (replace the network package).

- [ ] **Step 2: Write `docs/bringup.md`** as a checklist with a results table:
  - first USB flash with the regulator disconnected, then confirm the flash size in the boot log;
  - both fans reported in HA;
  - fan 2's RPM (internal pull-up) is as steady as fan 1's (smoothed values within ±20 RPM at a fixed duty);
  - record each fan's RPM at 0, 1, 5, 10, 20, 50 and 100 %, and whether it stops at 0 %;
  - calibration ranks the faster fan first;
  - at 40 % the follower settles 75 ± 15 RPM below the leader within 60 s, without audible hunting;
  - Gap = 150 retargets;
  - a reboot does not run calibration;
  - a long press on BT runs calibration;
  - LED is off when normal and amber when Wi-Fi is down.

- [ ] **Step 3: Commit, push, open PR**

```bash
git add README.md docs/bringup.md
git commit -m "docs: README and hardware bring-up checklist"
git push -u origin HEAD
gh pr create --fill
```

- [ ] **Step 4: Hardware bring-up with the user.** Flashing needs the user's board on USB. Walk through `docs/bringup.md` with them, record the results in it, and adjust tuning defaults only if the checklist fails. If the A14 G2s stop at an awkward duty, raise it with the user (spec: don't add a floor pre-emptively).
