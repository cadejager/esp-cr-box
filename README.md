# CR-Box fan controller

ESPHome firmware for an Apollo DEV-2 (ESP32-C6) that drives 1-4 Noctua 4-pin PWM
fans in a Corsi-Rosenthal air purifier box. Home Assistant (HA) sets one speed
percentage for the whole box. The device keeps each fan at a deliberately
different RPM so identical fans don't produce an audible beat ("wub-wub"):

- On first boot it calibrates: all fans at 100 % to rank them by top speed, then
  all stopped and raised 1 % at a time to find the lowest duty each fan starts at
  (+1 % margin). The ranking and minimums are saved, so ordinary reboots do not
  recalibrate. A calibration takes about a minute (up to about 3 minutes if a
  fan won't start). A fan whose minimum can't be measured gets a fallback (the
  highest minimum found for the other fans, else 12 %), with a warning in the log.
- HA 1-100 % maps onto each fan's minimum-100 % duty, so 1 % runs every fan at
  its minimum. While the purifier is on, no fan drops below its minimum, even if
  that breaks the RPM gaps. Off (0 %) is still 0 % duty.
- The fastest fan leads at the HA percentage. Each other fan chases the measured
  RPM of the fan ranked above it, minus a fixed gap (default 75 RPM, growing by
  25 RPM per rank).
- With 0-4 fans connected it runs without errors.
- All "when to run" logic stays in HA automations.

Design: `docs/superpowers/specs/2026-12-04-esphome-fan-controller-design.md`.
Hardware bring-up checklist: `docs/bringup.md`.

## Wiring

| Fan | PWM GPIO | Tach GPIO |
|-----|-----------------------|-----------|
| 1   | GPIO18   | GPIO14    |
| 2   | GPIO21   | GPIO7     |
| 3   | GPIO22   | GPIO6     |
| 4   | GPIO23   | GPIO2     |

Other pins: onboard RGB LED on GPIO3, BT button on GPIO9.

**Fan header** (standard 4-pin PC fan): pin 1 GND, pin 2 +12V, pin 3 tach, pin 4 PWM.

**PWM, per fan:** GPIO wired straight to fan header pin 4 (no transistor). Fans
read a 3.3 V signal fine. The fan's internal pull-up may be 5 V, which is slightly
outside the ESP's ratings; accepted for this build (spare DEV-2 on hand). While the
ESP is booting the pin floats and the fan's pull-up runs it at full speed, so expect
a brief (~1 s) burst on every reboot.

Board layout, hole by hole: [docs/protoboard-layout.md](docs/protoboard-layout.md).

**Tach, per fan:** fan header pin 3 -> GPIO, with a 10 kohm pull-up to 3.3 V.
The tach is open-collector, 2 pulses per revolution. Every fan has its own external
pull-up (4 resistors total). The internal pull-up is also enabled, only so an empty
channel reads 0 instead of floating.

**Power:** 12 V adapter -> every fan's pin 2 and the R-78E5.0 regulator input.
Regulator output -> 1N5817 Schottky diode -> DEV-2 `5V` pin. Common ground everywhere.

> **Warning: USB and 12 V.** Flash over USB only with the 12 V supply
> disconnected. Once the regulator is fitted, the 5 V rail is live whenever 12 V
> is on, so never have both connected. (During testing, before the regulator is
> fitted, the DEV-2 can run from USB with 12 V on the jack for the fans only.)

## Install

No secrets are built into the firmware, so anyone can install it.

1. Open <https://cadejager.github.io/esp-cr-box/> in Chrome or Edge, plug the DEV-2
   in over USB (12 V disconnected) and click **Install**.
2. Give the box your Wi-Fi details with Improv, either way:
   - Use the Wi-Fi prompt the installer shows after flashing (Improv over USB).
   - Or in Home Assistant: a box with no Wi-Fi shows up as an **Improv via BLE**
     discovery (HA needs Bluetooth: a built-in adapter or a Bluetooth proxy in
     range). Open it and enter your network and password.
   There is no fallback hotspot.
3. Home Assistant discovers the box as `cr-box-xxxxxx`. In the ESPHome add-on
   (Device Builder) click **Adopt**. Adopting writes a small local config that
   pulls this repo's YAML from GitHub and adds your own API encryption key.

After that the add-on owns the device. Updates come from the add-on over Wi-Fi:
after a CR-Box release, click **Install** on the device in the ESPHome add-on to
rebuild from `main`. The add-on also offers updates when ESPHome itself updates.
The fan calibration survives power cycles. It may re-run after a firmware
update, which takes about a minute and is fine.

### Upgrading a box flashed with an older build

Flash the new image once over USB (12 V disconnected), or use the installer. Wi-Fi
details entered earlier are wiped, so re-enter them with Improv. The
box appears in HA as a new `cr-box-xxxxxx` device: adopt it in the ESPHome add-on
and remove the old device entry. A recalibration may run (loud, about a minute);
that is expected.

Because it is a new device, entity IDs change (for example
`sensor.cr_box_xxxxxx_fan_rpm`), so HA automations and dashboards that reference
the old IDs break and history splits. Workaround: delete the old device first, then
rename the new entities back to the old IDs in HA (or update your automations).

### Security tip

Before adoption the API is unencrypted and OTA has no password (same as Apollo's
firmware); adopting adds an encryption key. You can harden the adopted config with
`ota: - platform: esphome` plus a `password:`. While the box has no working Wi-Fi,
anyone in Bluetooth range can give it Wi-Fi details over Improv (no button press
needed, same as Apollo).

### Changing Wi-Fi later

If the box loses Wi-Fi (new router, new password), Improv over Bluetooth starts
again by itself, so it shows up in Home Assistant as an **Improv via BLE**
discovery and you can enter the new details there. An adopted box's Wi-Fi also lives
in its add-on config: give the box the new network over Improv so it can connect,
then update the Wi-Fi secrets in the add-on and click **Install** so the two match.
Without Bluetooth in HA, re-run the web installer over USB and use its Wi-Fi
prompt.

## Build it yourself

For developers. ESPHome lives in a local venv; the pin matches CI.

```sh
uv venv _venv && uv pip install --python _venv esphome==2026.11.2
_venv/bin/esphome -s cr_fans_source components run cr-box.yaml
```

`-s cr_fans_source components` builds the `cr_fans` code in this working tree. The
configs load it from GitHub by default, which is what adopted devices use. Use
`cr-box-factory.yaml` instead of `cr-box.yaml` for the image the web installer
flashes (it adds Wi-Fi setup over USB and Bluetooth). Neither contains any
secret. The first flash is over USB; adopt the device afterwards, or flash again
over USB.

## Home Assistant entities

- `fan` **Air Purifier**: the single speed control (0-100 %), restored after reboot.
- `sensor` **Fan RPM**: the fastest fan's RPM. Reported on a change of 10 RPM or
  more, plus a 15 min heartbeat.
- `switch` **Fan Diagnostics** (diagnostic, off by default, remembered across
  reboots): gates **Fan 1-4 RPM** (each fan's tach reading) and **Fan 1-4 PWM**
  (the duty actually sent; use it to spot oscillation). While it is off those
  values simply stop updating.
- Configuration: **Gap** (RPM, 50-300, default 75), **Gap increase** (RPM, 0-100,
  default 25), **Recalibrate** (a 5 s press of the BT button does the same), and
  **Status LED** (default off). Gaps are tunable live and restored after reboot.
  **Log Level** starts at INFO after every boot; set it to DEBUG to get a line
  every 5 s with each fan's duty and RPM (view it under **Logs** for the device
  in the ESPHome add-on).
- Diagnostic: **Fan 1-4 Rank**, **Fans Detected**, WiFi Signal, Uptime and
  ESPHome Version.

Status LED: problems always show, whatever the switch says: pulsing blue while
calibrating, amber when Wi-Fi or the HA API is down, red when no fans are found.
With nothing wrong it is solid green if the **Status LED** switch is on, off if
it is off. With the switch on it also shows a red-green-blue check at boot.

## Host tests

The control logic is plain C++ and tests run on your computer:

```sh
cmake -S tests -B build/tests
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

## Switching to Thread

There is a third image, `cr-box-thread.yaml`. It joins your Thread network instead
of Wi-Fi and is router-eligible (a Full Thread Device), so it can repeat for
battery-powered Thread devices. It has no Wi-Fi and no Bluetooth: no Improv, no
Bluetooth proxy. The C6 has one 2.4 GHz radio, so Wi-Fi and Thread are never in the
same image. It adds one diagnostic entity, **Thread Role**, which reports only when
the role changes.

Thread can't be set up over Improv, and your Thread dataset never goes in this repo,
so the installer can't flash it. Switch a box that is already adopted over Wi-Fi:

1. In HA, copy your Thread dataset: **Settings > Devices & services > Thread >
   Configure**, the **i** next to your network, **Active dataset TLVs**.
2. In the ESPHome add-on, open **Secrets** and add `thread_tlv: <that hex string>`.
3. Edit the box's config in the add-on:
   - change the package URL from `cr-box.yaml` to `cr-box-thread.yaml`;
   - add `thread_tlv: !secret thread_tlv` under `substitutions:`;
   - delete the `wifi:` block (and any `captive_portal:`/`improv_*` lines). Thread
     and Wi-Fi can't be in one config, and the build fails if `wifi:` is left in.
4. Click **Install**, wireless. This last upload goes over Wi-Fi; after it, the box
   joins Thread, and HA and the add-on reach it through your Thread border router.

To go back to Wi-Fi, undo step 3 and install over USB (the box is no longer on
Wi-Fi), or flash the factory image from the installer and set up Wi-Fi again with
Improv.

All networking lives in `packages/network-wifi.yaml` and
`packages/network-thread.yaml`; each image includes one. Nothing else depends on
the network: the status LED uses `network::is_connected()`.
