# CR-Box fan controller

ESPHome firmware for an Apollo DEV-2 (ESP32-C6) that drives 1-4 Noctua 4-pin PWM
fans in a Corsi-Rosenthal air purifier box. Home Assistant (HA) sets one speed
percentage for the whole box. The device keeps each fan at a deliberately
different RPM so identical fans don't produce an audible beat ("wub-wub"):

- On first boot it calibrates (all fans at 100 %) and ranks the fans by top speed.
  The ranking is saved, so ordinary reboots do not recalibrate.
- The fastest fan leads at the HA percentage. Each other fan chases the measured
  RPM of the fan ranked above it, minus a fixed gap (default 75 RPM, growing by
  25 RPM per rank).
- With 0-4 fans connected it runs without errors. 0 % from HA means 0 % duty.
- All "when to run" logic stays in HA automations.

Design: `docs/superpowers/specs/2026-12-04-esphome-fan-controller-design.md`.
Hardware bring-up checklist: `docs/bringup.md`.

## Wiring

| Fan | PWM GPIO | Tach GPIO |
|-----|-----------------------|-----------|
| 1   | GPIO23   | GPIO22    |
| 2   | GPIO21   | GPIO20    |
| 3   | GPIO2    | GPIO19    |
| 4   | GPIO6    | GPIO18    |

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
- `number` **Gap** (RPM, 50-300, default 75) and **Gap increase** (RPM, 0-100,
  default 25): tunable live from HA, no reflash. They are restored after reboot.
- `button` **Recalibrate**. A 5 s press of the BT button does the same.
- `switch` **Status LED**: turns the status LED on or off. It is a config entity,
  so it is under the device's configuration section in HA.
- Sensors: **Fan 1-4 RPM**, **Fan 1-4 Rank**, **Fans Detected**, plus diagnostics
  (WiFi Signal, Uptime, ESPHome Version).

The status LED is off in normal operation. It shows a boot sequence (red, green,
blue), pulses blue while calibrating, is amber when Wi-Fi or the HA API is down,
and is red when no fans are detected.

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
