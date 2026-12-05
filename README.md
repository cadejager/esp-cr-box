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

> **Warning: once the regulator is fitted, never plug in USB-C.** The regulator
> and diode go in last, after testing (the DEV-2 runs from USB during testing,
> with 12 V on the jack for the fans only). After that, update over Wi-Fi (OTA).

## Setup

```sh
uv venv _venv && uv pip install --python _venv esphome
cp secrets.yaml.example secrets.yaml   # then edit every value; secrets.yaml is gitignored
_venv/bin/esphome run cr-box.yaml
```

`secrets.yaml` needs `wifi_ssid`, `wifi_password`, `fallback_password`, `api_key`
and `ota_password`. The `api_key` in the example is a placeholder: generate your
own 32-byte base64 key and paste it in.

```sh
openssl rand -base64 32
```

(ESPHome's API encryption docs describe the same format.) Add the device to HA
with that key. The first flash is over USB; later `esphome run` uses OTA.

## Home Assistant entities

- `fan` **Air Purifier**: the single speed control (0-100 %), restored after reboot.
- `sensor` **Fan RPM**: the fastest fan's RPM. Reported on a change of 10 RPM or
  more, plus a 15 min heartbeat.
- `switch` **Fan Diagnostics** (diagnostic, off by default, remembered across
  reboots): gates **Fan 1-4 RPM** (each fan's tach reading) and **Fan 1-4 PWM**.
  While it is off those values simply stop updating.
- Configuration: **Gap** (RPM, 50-300, default 75), **Gap increase** (RPM, 0-100,
  default 25), **Recalibrate** (a 5 s press of the BT button does the same), and
  **Status LED** (default off). Gaps are tunable live and restored after reboot.
- Diagnostic: **Fan 1-4 Rank**, **Fans Detected**, WiFi Signal, Uptime and
  ESPHome Version. (**Fan 1-4 PWM**, the duty actually sent, is gated by Fan
  Diagnostics as above; use it to spot oscillation.)

Status LED: problems always show, whatever the switch says: pulsing blue while
calibrating, amber when Wi-Fi or the HA API is down, red when no fans are found.
With nothing wrong it is solid green if the **Status LED** switch is on, off if
it is off. With the switch on it also shows a red-green-blue check at boot.

### Before final release

Consider dropping the 5 s DEBUG duty/RPM log line in `cr_fans.cpp` (or setting
`logger: level: INFO`).

## Host tests

The control logic is plain C++ and tests run on your computer:

```sh
cmake -S tests -B build/tests
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

## Switching to Thread later

All Wi-Fi specifics live in `packages/network-wifi.yaml` (the `wifi:` config, captive
portal and the WiFi Signal sensor), included from `cr-box.yaml` as `packages: network:`.
To move to Thread, write a package with an `openthread:` config, point that `!include`
at it, and drop the Wi-Fi secrets you no longer use. Nothing else needs to change; the
status LED uses the network-agnostic `network::is_connected()`. The C6 has one 2.4 GHz
radio, so don't configure Wi-Fi and Thread together.
