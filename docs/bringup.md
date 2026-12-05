# Hardware bring-up checklist

Run this on the 2-fan box (Noctua NF-A14x25 G2). Fill in the blanks as you go.
Adjust tuning defaults only if a check fails. If the fans stop at an awkward
duty, raise it before adding any minimum-duty floor.

Board / date / firmware: ____________________________

## 1. Flash

- [ ] Regulator and diode not fitted yet; DEV-2 powered from USB-C, 12 V on the jack for the fans only.
- [ ] `_venv/bin/esphome run cr-box.yaml` flashes successfully.
- [ ] Flash size in the boot log matches `flash_size: 8MB` (older units shipped with 4 MB; fix the config if not).
  - Reported flash size: ________
- [ ] After testing: fit regulator + diode, unplug USB for good, run on 12 V alone.

## 2. Checks

Record pass/fail and notes in the table.

| # | Check | Pass / Fail | Notes |
|---|-------|-------------|-------|
| 1 | Both fans (and "Fans Detected" = 2) appear in HA | | |
| 2 | Fan 2 RPM is as steady as fan 1: smoothed values within +/-20 RPM at a fixed duty | | |
| 3 | Calibration ranks the faster fan first (Fan N Rank sensors) | | |
| 4 | At 40 % the follower settles 75 +/- 15 RPM below the leader within 60 s, with no audible hunting | | |
| 5 | Setting Gap = 150 makes the follower retarget to about 150 RPM below the leader | | |
| 6 | A reboot does not run calibration (LED does not pulse blue; ranks unchanged) | | |
| 7 | A 5 s long press on BT runs calibration | | |
| 8 | LED is off when normal | | |
| 9 | LED is amber when Wi-Fi is down | | |

## 3. RPM versus duty

Set the Air Purifier speed in HA, wait for the readings to settle, and record
the smoothed RPM. Also note whether each fan stops at 0 %.

| Speed | Fan 1 RPM | Fan 2 RPM |
|-------|-----------|-----------|
| 0 %   |           |           |
| 1 %   |           |           |
| 5 %   |           |           |
| 10 %  |           |           |
| 20 %  |           |           |
| 50 %  |           |           |
| 100 % |           |           |

Stops at 0 %?  Fan 1: ______  Fan 2: ______

Lowest duty at which each fan still spins: Fan 1 ______  Fan 2 ______

## 4. Notes / follow-ups

____________________________________________________________
