# Protoboard layout: CR-box fan controller

This documents the user's own dry-fitted layout. It covers the Apollo DEV-2
(ESP32-C6), four 4-pin PWM fan headers, a 12 V barrel jack, and an R-78E5.0
regulator with a 1N5817 diode. Two fans are fitted now; the layout has room for four.

**GPIO mapping (the firmware must match):**

| Fan | Header holes (pin 4 → pin 1) | PWM | Tach (10 kΩ pull-up to 3V3) |
|-----|------------------------------|-----|-----------------------------|
| 1 | S11–S14 | **GPIO18** | **GPIO14** (R1) |
| 2 | P11–P14 | **GPIO21** | **GPIO7** (R2) |
| 3 | M11–M14 | **GPIO22** | **GPIO6** (R3) |
| 4 | J11–J14 | **GPIO23** | **GPIO2** (R4) |

## 1. Assumptions and measurements to verify before soldering

**Board:** 14 columns (1–14) × 20 rows (A–T) at 2.54 mm pitch. Each hole has its own
isolated pad. All coordinates are **top (component) side, row A at the top**. All
joints, rails and jumpers are on the **underside** unless the text says otherwise.
**Rows A–C stay completely empty, so you can cut them off later.**

| # | Item | Value assumed here | If it differs |
|---|------|--------------------|---------------|
| V1 | **DEV-2 header row spacing.** Measure centre to centre. | **8 pitches (0.8"): left row in col 1, right row in col 9, rows J–T.** Best estimate from Apollo's pinout image, **not verified. Measure before soldering.** | Anything other than 0.8" means the layout must be re-planned. |
| V2 | DEV-2 pin order (component side up, USB-C at the bottom edge) | Left row from top: 3V3, GND, 2, 4, 5, 0, 1, 6, 7, 14, GND. Right row from top: 5V, GND, 16, 17, 23, 22, 21, 20, 19, 18, 15. | Check against the silkscreen on your board. |
| V3 | Clearance under the DEV-2 | R1–R4 lie flat between cols 2 and 6 under the module. You have confirmed this fits. | – |
| V4 | Barrel jack | 3 pins in a **triangle**, somewhere in the reserved area F12–H14. The plug points off the right edge. | **Exact holes are to be decided by you after fitting.** + feeds the top of the col 13 rail, and − feeds the top of the col 14 rail. |
| V5 | R-78E5.0-0.5 pin order | pin 1 = +Vin, pin 2 = GND, pin 3 = +Vout | Follow the datasheet. Only the holes matter: **Vin G10, GND G9, Vout G8.** The printed face points toward the top edge. |
| V6 | Molex 47053-1000 | Pin 1 (GND) in col 14 and pin 4 (PWM) in col 11. Headers sit on 3-row centres. | Confirm with a fan plug that the black wire lands in col 14. |
| V7 | DEV-2 USB-to-5V path | USB VBUS connects straight to the 5V pin (assumed). | This is why D1 is fitted and USB is banned once the regulator is in. |

**Extra parts to buy:**

- 1 or more 10 kΩ ¼ W resistors. You need four and have three.
- 1 or more 1N5817 Schottky diodes. **Required.**

## 2. Placement

Top view. `.` means an empty hole.

| Symbol | Meaning |
|--------|---------|
| `jk?` | Reserved area for the barrel jack. Exact holes are to be decided by you. |
| `=` | A resistor or diode body lying flat over that hole |
| `-` and `\|` | The bare 3V3 run |
| `b` | A PWM solder-bridge pad |
| `v` and `g` | The bare 12 V and GND rails passing over that hole |

```
         1    2    3    4    5    6    7    8    9   10   11   12   13   14
  A      .    .    .    .    .    .    .    .    .    .    .    .    .    .   <- rows A-C empty:
  B      .    .    .    .    .    .    .    .    .    .    .    .    .    .      can be cut off
  C      .    .    .    .    .    .    .    .    .    .    .    .    .    .
  D      .    .    .    .    .    .    .    .    .    .    .    .    .    .
  E      .    .    .    .    .    .    .    .   gj    .    .    .    .    .
  F      .    .    .    .    .    .    .    .    .    .    .  jk?  jk?  jk?
  G      .    .  D1k    =    =    =  D1a Uout Ugnd  Uin    .  jk?  jk?  jk?
  H      .    .    .    .    .    .    .    .    .    .    .  jk?  jk?  jk?
  I      .    .    .    .    .    .    .    .    .    .    .    .    .    .
  J    3V3   3v    -    -    -   3v    .    .   5V    .   4P   4T   4V   4G
  K    GND    .    .    .    .    |    .    .  GND    .    .    .    v    g
  L    IO2  R4g    =    =    =  R4+    .    . IO16    .    .    .    v    g
  M    IO4    .    .    .    .    |    .    . IO17    .   3P   3T   3V   3G
  N    IO5    .    .    .    .    |    .    . IO23    .    .    .    v    g
  O    IO0    .    .    .    .    |    .    . IO22    .    .    .    v    g
  P    IO1    .    .    .    .    |    .    . IO21    b   2P   2T   2V   2G
  Q    IO6  R3g    =    =    =  R3+    .    . IO20    .    .    .    v    g
  R    IO7  R2g    =    =    =  R2+    .    . IO19    .    .    .    v    g
  S   IO14  R1g    =    =    =  R1+    .    . IO18    b   1P   1T   1V   1G
  T    GND    .    .    .    .    .    .    . IO15    .    .    .    .    .
```

Fan header labels: `nP` = PWM (pin 4), `nT` = tach (pin 3), `nV` = +12 V (pin 2),
`nG` = GND (pin 1). Resistor labels: `Rng` is the GPIO end and `Rn+` is the 3V3 end.
`gj` is the GND junction pad.

**Parts placement:**

| Ref | Part | Holes | Notes |
|-----|------|-------|-------|
| U2 | Apollo DEV-2 | J1–T1, J9–T9 | Soldered directly. USB-C at the bottom edge. |
| R1 | 10 kΩ, flat under the DEV-2 | S2 (GPIO end) – S6 (3V3 end) | Fan 1 tach pull-up |
| R2 | 10 kΩ, flat under the DEV-2 | R2 – R6 | Fan 2 |
| R3 | 10 kΩ, flat under the DEV-2 | Q2 – Q6 | Fan 3 (fit now or later) |
| R4 | 10 kΩ, flat under the DEV-2 | L2 – L6 | Fan 4 (resistor still to buy) |
| FAN1 | Molex 47053-1000 | S11–S14 | Pin 1 (GND) in col 14 |
| FAN2 | Molex 47053-1000 | P11–P14 | Pin 1 in col 14 |
| FAN3 | Molex 47053-1000 | M11–M14 | Pin 1 in col 14 |
| FAN4 | Molex 47053-1000 | J11–J14 | Pin 1 in col 14 |
| JK | Barrel jack, 3 pins in a triangle | **Decided by you, within F12–H14** | Plug points off the right edge |
| U1 | R-78E5.0-0.5 | G8 Vout, G9 GND, G10 Vin | Fitted last (stage 6) |
| D1 | 1N5817, flat | G7 anode, G3 cathode (band) | **Required.** Fitted last (stage 6). |

## 3. Connections, net by net

A **bridge** is a solder blob between adjacent pads. A **jumper** is an insulated wire.
A **run** or **rail** is a bare wire. Everything here is on the underside.

**The rule:** nothing other than the 12 V rail itself, and the jack's + connection to
its top, may touch column 13. Insulated signal jumpers may cross each other.

### +12 V (red)

| From | To | Type |
|------|----|------|
| Jack + (to be decided) | Top of the col 13 rail | Red jumper, or the rail extended up to the jack's + pin |
| J13 | Down to S13 | **Bare rail**, soldered at J13, M13, P13 and S13 (pin 2 of every header) |
| Jack + | G10 (U1 Vin) | Red jumper. **Stage 6 only.** |

### GND (black)

| From | To | Type |
|------|----|------|
| Jack − (to be decided) | Top of the col 14 rail | Black jumper, or the rail extended up to the jack's − pin |
| J14 | Down to S14 | **Bare rail**, soldered at J14, M14, P14 and S14 (pin 1 of every header) |
| Jack − | E9 (`gj`) | Black jumper. Take it **up and around above the top of the 12 V rail** (row D or E), never across column 13 below the rail top. |
| E9 | K9 (DEV-2 GND) | Black jumper down between cols 9 and 10. Keep K13, and every col 13 pad below the rail top, free of ground. |
| G9 (U1 GND) | E9, through F9 | Bridges G9–F9 and F9–E9. **Stage 6 only.** |

### 5 V (orange, stage 6 only)

| From | To | Type |
|------|----|------|
| G8 (U1 Vout) | G7 (D1 anode) | Bridge |
| G7 | G3 | **D1**, with the band at G3 |
| G3 | J9 (DEV-2 5V) | Orange jumper. Connect it last, after measuring. |

### 3V3 (bare run)

| From | To | Type |
|------|----|------|
| J1 (DEV-2 3V3) | J2 | Bridge (stage 3, after the DEV-2 is soldered) |
| J2 | Along row J to J6, then down col 6 to S6 | **Bare run**, soldered at J2, J6, L6, Q6, R6 and S6. The run is the 3V3 end of every resistor. |

### Tach (green)

| Fan | GPIO pin | Bridge to resistor | Jumper from resistor's GPIO end to tach pin |
|-----|----------|--------------------|---------------------------------------------|
| 1 | S1, GPIO14 | S1–S2 | S2 → **S12**. It crosses col 9 between R9 and S9, then reaches S12 from above, clear of the S9–S11 bridge. |
| 2 | R1, GPIO7 | R1–R2 | R2 → **P12**. It crosses col 9 between P9 and Q9, then reaches P12 from below, clear of the P9–P11 bridge. |
| 3 | Q1, GPIO6 | Q1–Q2 | Q2 → **M12**. It crosses col 9 between O9 and P9. |
| 4 | L1, GPIO2 | L1–L2 | L2 → **J12**. It crosses col 9 between J9 and K9. |

The jumpers pass over the 3V3 run (col 6) under the DEV-2. They are insulated, so that
is fine. In this order the four tach jumpers don't cross each other.

### PWM (blue)

| Fan | Connection |
|-----|------------|
| 1, GPIO18 | Bridge S9–S10–S11 |
| 2, GPIO21 | Bridge P9–P10–P11 |
| 3, GPIO22 | Jumper O9 → M11 |
| 4, GPIO23 | Jumper N9 → J11. (As built: fan 3 and 4 PWM swapped from the first draft.) |

## 4. Build and test order

During testing the DEV-2 runs on **USB-C from a computer**, and the 12 V jack powers only
the fans. Unplug everything before each soldering session.

### Stage 1: pull-ups under the DEV-2 area (no DEV-2 yet)

1. Fit R1–R3, and R4 when you have it.
2. Fit the 3V3 run J2–J6–S6.
3. Solder each tach jumper's first end to its resistor's GPIO end (S2, R2, Q2, L2). Leave the other ends loose.
4. Meter-check:
   - About 10 kΩ from J2 to each of S2, R2, Q2 and L2.
   - No short between any of them.
5. Optionally, cover the resistors with Kapton tape.

### Stage 2: rails, fan headers and jack

1. Fit FAN1–FAN4, the col 13 and col 14 rails, and the jack once you know its holes.
2. Fit the jack + and − connections to the rail tops, and the jack − → E9 black jumper.
3. Solder the loose tach jumper ends to S12, P12, M12 and J12.
4. With the meter on continuity, confirm the 12 V rail is open to the GND rail, to every col 11 and col 12 pad, and to J2, L2, Q2, R2 and S2.
5. Apply 12 V and confirm:
   - 12 V between col 13 and col 14 at every header.
   - **0 V on every DEV-2 hole**, on E9, and on J2, L2, Q2, R2 and S2.

### Stage 3: DEV-2 and fan 1

1. Flash the firmware with the new mapping over USB.
2. Solder the DEV-2.
3. Make the bridges J1–J2, S1–S2, R1–R2, Q1–Q2 and L1–L2. Fit the black jumper E9 → K9.
4. Make the fan 1 PWM bridge S9–S10–S11.
5. Confirm with the meter: S9 and S1 are open to the 12 V rail, and S1 reads about 10 kΩ to J1.
6. Power on: USB-C from the computer first, then 12 V on the jack, then plug in fan 1.
7. Test that fan 1 changes speed and reports RPM.

### Stage 4: fan 2

1. Make the bridge P9–P10–P11.
2. Check that P9 and R1 are open to 12 V.
3. Power on as in stage 3 and test fan 2.

### Stage 5: fans 3 and 4 (later)

1. Fit the jumpers N9 → M11 and O9 → J11.
2. Check them against 12 V as before.
3. Power on and test both fans.

### Stage 6: regulator and diode (last)

1. **Unplug USB-C and leave it unplugged from now on.**
2. Fit U1 and D1. Make the bridges G8–G7 and G9–F9–E9, and fit the red jumper from jack + to G10.
3. Leave the G3 → J9 jumper off for now.
4. Apply 12 V and measure:
   - About 5.0 V at G8.
   - 4.7–5.0 V at G3.
5. Unplug the 12 V. Fit the G3 → J9 jumper.
6. Apply 12 V and measure:
   - 4.6–4.9 V at J9.
   - 3.3 V at J1.
7. Confirm all fans run on 12 V alone.

> **Warning: once U1 is fitted, only connect USB-C with the 12 V supply disconnected.**
> D1 stops USB from back-feeding the regulator, but never have both connected. Once the
> box is adopted, normal updates come over Wi-Fi from the ESPHome add-on.

## 5. Common mistakes

- **Regulator reversed.** The order must be Vin G10, GND G9, Vout G8. A reversed R-78E puts 12 V on the 5 V net.
- **D1 backwards.** The band goes to G3, the end wired to J9.
- **Fan header turned round.** Pin 1 (GND) must be in col 14. If a header is reversed, 12 V lands on the fan's tach output.
- **USB and 12 V both connected after stage 6.**
- **12 V onto a GPIO.** The col 13 rail is bare and sits 2.54 mm from every tach pad in col 12. The GND jumper must go around the top of the rail. Run the continuity checks before every power-up.
- **Mistakes under the DEV-2 are buried once it is soldered.** Finish the stage 1 checks before stage 3.
