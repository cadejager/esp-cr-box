# Protoboard layout: CR-box fan controller

Hand-soldered layout for the Apollo DEV-2 (ESP32-C6), four 4-pin PWM fan headers,
a 12 V barrel jack, and an R-78E5.0 regulator with its 1N5817 diode. Two fans are
fitted now; the layout has room for four.

## 1. Assumptions and measurements to verify before soldering

**Board:** 14 columns (1–14) × 20 rows (A–T) at 2.54 mm pitch. Each hole has its own
isolated pad. You make every connection with a component leg, a solder bridge
between neighbouring pads, or a wire. The extra pads without holes along the two short
edges are not used. All coordinates are **top (component) side, row A at the top**.
**All solder joints are on the underside.** No joint sits on the top side under a
header housing.

**Verify these before soldering.** None could be checked against a datasheet while
this was written.

| # | Item | Value assumed here | If it differs |
|---|------|--------------------|---------------|
| V1 | **DEV-2 header row spacing.** Measure centre to centre. | **8 pitches (0.8"): left row in col 1, right row in col 9.** Best estimate from Apollo's pinout image, **not verified. Measure before soldering.** | 0.7": move the left row to col 2, put the I1 landing at I2, and move the col 2 landings (K2, L2, Q2) to col 3. 0.9": the layout does not fit; stop and re-plan. |
| V2 | DEV-2 pin order (Apollo pinout image, component side up, USB-C at the bottom) | Left row from top: 3V3, GND, 2, 4, 5, 0, 1, 6, 7, 14, GND. Right row from top: 5V, GND, 16, 17, 23, 22, 21, 20, 19, 18, 15. | Read the silkscreen on your board. If the image was a bottom view, left and right swap and the layout is wrong. |
| V3 | DEV-2 outline | The PCB overhangs the bottom edge past row T, so USB-C sticks out. It does not reach col 10. | If it covers col 10, mount R1–R4 a little raised so they clear it. |
| V4 | R-78E5.0-0.5 pin order | pin 1 = +Vin, pin 2 = GND, pin 3 = +Vout | Follow the datasheet. Only the holes matter: **Vin C8, GND D8, Vout E8.** |
| V5 | SparkFun PRT-10811 barrel jack legs | 3 legs in a row at 0.1": sleeve (GND), switch (unused), centre (+12 V) | With a 12 V adapter plugged in, find + and − with a meter. Put **+ in C4 and − in C2**; leave any switch leg unconnected or cut it off. |
| V6 | Molex 47053-1000 housing | About 10 mm long × 6 mm deep. Headers lie along a row on 3-row centres (C, F, I, L). | **Dry-fit all four headers with fan plugs pushed on before soldering.** If the plugs collide, the board has no room for 4-row spacing beside the resistor block. Fit three headers now and re-plan the fourth. |
| V7 | Fan header pin 1 | Pin 1 is marked on the housing or in the datasheet. | **Pin 1 (GND) goes in col 14, at the board edge.** Pins 2, 3 and 4 follow in cols 13, 12 and 11. Check with a fan plug: the black wire lands in col 14. The friction ramp ends up on whichever long side follows from that. |
| V8 | DEV-2 USB-to-5V path | USB VBUS connects straight to the 5V header pin (assumed, not checked). | This is why D1 is fitted and why USB is banned once the regulator is in. |

**Why GND, not 12 V, is on the edge:** the header's pins run 1-2-3-4 in a line, so
pin 2 (+12 V) can never be on the end. GND (pin 1) takes the edge column (14) and
+12 V takes column 13. Tach (12) and PWM (11) face inward toward the DEV-2. No signal
wire ever crosses or runs along column 13.

**Extra parts to buy:**

| Part | Qty | Why |
|------|-----|-----|
| 10 kΩ ¼ W axial resistor | 1 or more | Four tach pull-ups are needed; you have 3. |
| 1N5817 Schottky diode (DO-41) | 1 or more | **Required.** D1 sits between the regulator output and the DEV-2 5V pin. |
| Solid-core hook-up wire, 22–24 AWG, in red, black, white, blue and green, plus bare tinned wire | – | Rails and links. Skip if you already have it. |

## 2. Placement

Top view. `.` means an empty hole.

- **Column 13 (12 V rail):** `V` marks a hole where the rail is soldered; `v` marks a hole it passes over.
- **Column 14 (GND rail, rows A–L):** `G` marks a hole where the rail is soldered; `g` marks a hole it passes over.
- **Resistors:** `=` is a resistor body lying flat over a hole.

```
         1    2    3    4    5    6    7    8    9   10   11   12   13   14
  A      .    .    .    .    .    .    .    .    .    .    .    .    .    G
  B      .    .    .    .    .    .    .    .    .    .    .    .    V    g
  C      .  JK-  JKs  JK+    .    .    .  Uin    .    .   4P   4T   4V   4G
  D      .    .    .    .    .    .    .  Ugd    .    .    .    .    v    g
  E      .    .    .    .    .    .    . Uout    .    .    .    .    v    g
  F      .    .    .    .    .    .    .    .    .    .   3P   3T   3V   3G
  G      .    .    .    .    .    .    .  D1a  D1k    .    .    .    v    g
  H      .    .    .    .    .    .    .    .    .    .    .    .    v    g
  I     3v    .    .    .    .    .    .    .   5v    .   2P   2T   2V   2G
  J    3V3    .    .    .    .    .    .    .   5V    .    .    .    v    g
  K    GND  gnd    .    .    .    .    .    .  GND    .    .    .    v    g
  L    IO2   p3    .    .    .    .    .    . IO16    .   1P   1T   1V   1G
  M    IO4    .    .    .    .    .    .    . IO17    .    .    .    .    .
  N    IO5    .    .    .    .    .    .    . IO23    .    .    .    .    .
  O    IO0    .    .    .    .    .    .    . IO22   R1    =    =    =   R1
  P    IO1    .    .    .    .    .    .    . IO21    .    .    .    .    3
  Q    IO6   p4    .    .    .    .    .    . IO20   R2    =    =    =   R2
  R    IO7    .    .    .    .    .    .    . IO19   R3    =    =    =   R3
  S   IO14    .    .    .    .    .    .    . IO18   R4    =    =    =   R4
  T    GND    .    .    .    .    .    .    . IO15    .    .    .    .    .
```

Fan headers lie along rows C (fan 4), F (fan 3), I (fan 2) and L (fan 1). In each one:

| Column | Pin | Label | Net |
|--------|-----|-------|-----|
| 11 | 4 | `P` | PWM |
| 12 | 3 | `T` | Tach |
| 13 | 2 | `V` | +12 V |
| 14 | 1 | `G` | GND |

**Rails:**

- **12 V:** one straight bare wire down column 13, rows B–L, through every header's pin 2.
- **GND:** one straight bare wire down column 14, rows A–L, through every header's pin 1.
- **3V3:** a separate bare wire in column 14, rows O–S. M14 and N14 stay empty, so it never touches the GND rail.

**Landing pads:** `3v`, `gnd`, `5v`, `p3` and `p4` are pads next to a DEV-2 pin. Each gets a short bridge to that pin.

**GPIO mapping. This changed again; update the firmware:**

| Fan | Header row | PWM | Tach (10 kΩ pull-up to 3V3) |
|-----|------------|-----|-----------------------------|
| 1 | L | **GPIO23** | **GPIO22** (R1) |
| 2 | I | **GPIO21** | **GPIO20** (R2) |
| 3 | F | **GPIO2** | **GPIO19** (R3) |
| 4 | C | **GPIO6** | **GPIO18** (R4) |

No strapping pins (4, 5, 15) are used, and GPIO 0, 1, 16 and 17 stay free. Fan 1 is the
header nearest the DEV-2's GPIO pins. Fans 3 and 4 each have one longer PWM wire that
runs under the DEV-2.

**Parts placement:**

| Ref | Part | Holes | Notes |
|-----|------|-------|-------|
| U2 | Apollo DEV-2 | Left row J1–T1, right row J9–T9 | Component side up. 3V3 and 5V pins at row J. USB-C overhangs the bottom edge. Solder it directly (male pins). |
| JK | SparkFun PRT-10811 barrel jack | C2 (−), C3 (switch, unused), C4 (+) | The body lies over A1–C5 with the plug opening at the top edge (V5). |
| FAN4 | Molex 47053-1000 | C11 (pin 4) to C14 (pin 1) | The housing covers about rows B–D of cols 11–14. Cables exit upward. |
| FAN3 | Molex 47053-1000 | F11 to F14 | Covers about rows E–G |
| FAN2 | Molex 47053-1000 | I11 to I14 | Covers about rows H–J |
| FAN1 | Molex 47053-1000 | L11 to L14 | Covers about rows K–M |
| R1 | 10 kΩ, lying flat | O10–O14 | Fan 1 tach pull-up, on a 0.4" span |
| R2 | 10 kΩ, lying flat | Q10–Q14 | Fan 2 |
| R3 | 10 kΩ, lying flat | R10–R14 | Fan 3 (fit later). Its body may touch R2's or R4's; that is harmless. |
| R4 | 10 kΩ, lying flat | S10–S14 | Fan 4 (fit later; resistor still to buy) |
| U1 | R-78E5.0-0.5 | C8 Vin, D8 GND, E8 Vout | Fitted **last** (stage 5). The body sits around cols 7–9 and clears the FAN4 and FAN3 housings. |
| D1 | 1N5817 Schottky, upright | G8 anode, G9 cathode | **Required.** Fitted **last** (stage 5). The **band (cathode) goes to G9**. |

## 3. Connections, net by net

All wiring is on the **underside**. Wires are insulated unless the table says bare.

- A **bridge** is a solder blob between two adjacent pads.
- A **rail** is a straight bare wire soldered at the holes listed.

Insulated signal wires may cross each other and may cross the GND wire or the 3V3 wire.
**No signal or 3V3 wire may cross or run along column 13.**

### +12 V (red)

| From | To | Type |
|------|----|------|
| C4 (JK +) | Up to B4, then along row B to B13 | Red wire |
| B13 | Down column 13 to L13 | **Bare rail**, soldered at B13, C13, F13, I13 and L13 (pin 2 of every header) |
| C4 | C8 (U1 Vin) | Red wire along row C. **Stage 5 only.** |

### GND (black)

| From | To | Type |
|------|----|------|
| C2 (JK −) | Up to A2, then along row A to A14 | Black wire. It passes A13, which is not on the 12 V rail. |
| A14 | Down column 14 to L14 | **Bare rail**, soldered at A14, C14, F14, I14 and L14 (pin 1 of every header). Stop it at L14. |
| C2 | Down column 2 to K2 | Black wire. This is the DEV-2 ground path, kept left of everything else. |
| K2 | K1 (DEV-2 GND) | Bridge, made in stage 2 |
| D8 (U1 GND) | D2, joining the column 2 black wire | Black wire. **Stage 5 only.** |

### 5 V (stage 5 only)

| From | To | Type |
|------|----|------|
| E8 (U1 Vout) | F8, then G8 (D1 anode) | Bridges E8–F8 and F8–G8 |
| G8 | G9 | **D1**, with the band at G9 |
| G9 | H9, then I9 | Bare link along column 9 |
| I9 | J9 (DEV-2 5V) | Bridge. Make it **last**, after measuring. |

### 3V3 (white)

| From | To | Type |
|------|----|------|
| J1 (DEV-2 3V3) | I1 | Bridge |
| I1 | O14 | White wire under the DEV-2. Cross the right header row between L9 and M9 (unused GPIO16 and GPIO17), then go to O14. |
| O14 | Down to S14 | Bare rail, soldered at O14, Q14, R14 and S14 (the 3V3 ends of R1–R4) |

### Fan signals (PWM blue, tach green)

The wires from fans 2–4 run down a shared path on the underside. They start at their
header pads and go down column 10 to row N.

- **Fan 2 PWM** then runs between columns 9 and 10 to reach P9.
- **Each tach wire** then moves right into rows N–S of columns 11–13. Those pads have no underside joints because the resistor bodies are on top. From there it turns left onto its resistor's column 10 lead.
- **Fan 3 and fan 4 PWM** leave column 10 at row K and run under the DEV-2.

| Net | Wire | Route | Bridge to DEV-2 |
|-----|------|-------|-----------------|
| Fan 1 PWM, GPIO23 | L11 → N9 | Down col 11 to row N, then left. Lands on the pin joint. | – |
| Fan 1 tach, GPIO22 | L12 → O10 (R1 lead) | Down col 12 to row O, then left | O10–O9 |
| Fan 2 PWM, GPIO21 | I11 → P9 | Shared path, then between cols 9 and 10 to P9. Lands on the pin joint. | – |
| Fan 2 tach, GPIO20 | I12 → Q10 (R2 lead) | Shared path | Q10–Q9 |
| Fan 3 tach, GPIO19 | F12 → R10 (R3 lead) | Shared path | R10–R9 |
| Fan 4 tach, GPIO18 | C12 → S10 (R4 lead) | Shared path | S10–S9 |
| Fan 3 PWM, GPIO2 | F11 → L2 | Down col 10 to row K, then under the DEV-2 between K9 and L9 to L2 | L2–L1 |
| Fan 4 PWM, GPIO6 | C11 → Q2 | Same as fan 3 PWM, then down col 3 and left to Q2 | Q2–Q1 |

The wires running down column 10 are insulated. The bare 5V link in column 9 (G–I),
added in stage 5, sits next to them, so do not strip any wire there.

Unused DEV-2 pins (K9, L9, M9, T9, M1–P1, R1, S1, T1) are soldered for strength only.

## 4. Build and test order

During testing the DEV-2 runs on **USB-C from a computer**, and the 12 V jack powers only
the fans. The jack ground, the fan grounds and the DEV-2 ground are joined by the
column 2 wire and the K2–K1 bridge. The regulator and diode go in **last**.

Unplug **everything** before each soldering session. Before applying power at each
stage, use the meter's continuity mode to confirm:

- The 12 V rail (B13) is **open** to the GND rail (A14).
- The 12 V rail is **open** to every column 11 and column 12 header pad.
- The 12 V rail is **open** to every DEV-2 pin you have wired so far.

### Stage 1: 12 V jack, 12 V and GND rails, all four fan headers (no DEV-2)

1. Fit the jack.
2. Fit the red wire C4 → B4 → B13 and the 12 V rail (col 13).
3. Fit the black wire C2 → A2 → A14, the GND rail (col 14), and the black wire C2 → K2.
4. Fit FAN1–FAN4. Their pins 1 and 2 solder straight onto the rails.
5. Keep the 22 DEV-2 holes clean.
6. Plug in the 12 V adapter and check:
   - 12 V between col 13 and col 14 at every header.
   - **0 V at every DEV-2 hole** (J1–T1, J9–T9), at I1, K2, L2, Q2, I9, and at every column 11 and column 12 header pad.

### Stage 2: DEV-2 and the fan 1 channel, powered from USB

1. Flash the firmware with the new GPIO mapping over USB before soldering the DEV-2 in. You can also flash it on the board, since U1 is not fitted yet.
2. Solder the DEV-2.
3. Make the bridges K2–K1 (common GND) and J1–I1.
4. Fit the 3V3 wire I1 → O14 and the 3V3 rail O14–S14.
5. Fit R1 and make the bridge O10–O9.
6. Fit the wires L11 → N9 and L12 → O10.
7. With the board unpowered, use the meter's resistance mode to confirm:
   - About 10 kΩ from O9 to J1.
   - Open from N9 and O9 to the 12 V rail.
8. Power on in this order: USB-C from the computer to the DEV-2 first, then 12 V on the jack, then plug fan 1 into FAN1.
   - The computer ground and the adapter ground are now joined through the board. That is normal with an isolated wall adapter.
9. Test that fan 1 changes speed and reports RPM.

### Stage 3: fan 2 channel

1. Fit R2 and make the bridge Q10–Q9.
2. Fit the wires I11 → P9 and I12 → Q10.
3. Repeat the resistance checks for P9 and Q9.
4. Power on as in stage 2 and test fan 2.

### Stage 4: fans 3 and 4 (later)

1. Fit R3 and R4. Make the bridges R10–R9, S10–S9, L2–L1 and Q2–Q1.
2. Fit the four wires from the fan 3 and fan 4 rows of the signal table.
3. Repeat the checks and test.

### Stage 5: regulator and diode (last)

1. **Unplug USB-C and leave it unplugged from now on.**
2. Fit U1 and D1. Make the bridges E8–F8–G8, fit the link G9–H9–I9, fit the red wire C4–C8 and fit the black wire D8–D2. Do **not** make the I9–J9 bridge yet.
3. Apply 12 V only and measure:
   - About 5.0 V at E8.
   - 4.7–5.0 V at I9.
   - 0 V at J9, because the DEV-2 is unpowered.
4. Unplug the 12 V. Bridge I9–J9.
5. Apply 12 V and measure:
   - 4.6–4.9 V at J9, under the DEV-2's load.
   - 3.3 V at J1.
6. Confirm all fans run on 12 V alone.

> **Warning: once U1 is fitted, never connect USB-C to the DEV-2.** D1 stops USB from
> back-feeding the regulator, but treat "no USB" as the rule anyway. Do all firmware
> updates over Wi-Fi (OTA).

## 5. Common mistakes

- **Regulator reversed or shifted.** The order must be Vin C8, GND D8, Vout E8. A reversed R-78E puts 12 V on the 5 V net.
- **D1 backwards.** The band goes to G9, on the DEV-2 side. If D1 is reversed, the DEV-2 gets no power from 12 V.
- **Fan header turned round.** Pin 1 (GND) must be in column 14, at the edge. If a header is reversed, 12 V lands on the fan's tach output and GND on its PWM input. Dry-fit a fan plug and check that the black wire meets column 14.
- **USB and 12 V both connected after stage 5.** Back-feed risk. USB is only for stages 2–4.
- **12 V onto a GPIO.** The 12 V rail in column 13 is bare and sits 2.54 mm from each header's tach pad in column 12. After soldering each header, check under a light and with the meter that C12, F12, I12 and L12 are open to column 13.
- **GND rail run past L14.** It would then meet the 3V3 rail at O14. Leave M14 and N14 empty.
- **Solder in DEV-2 holes before stage 2.** If a hole fills, clear it with solder wick before fitting the board.
