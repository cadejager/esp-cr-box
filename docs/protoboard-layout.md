# Protoboard layout: CR-box fan controller

Hand-soldered layout for the Apollo DEV-2 (ESP32-C6), four 4-pin PWM fan headers,
a 12 V barrel jack, and an R-78E5.0 regulator with a Schottky diode. Two fans are
fitted now; the layout has room for four.

## 1. Assumptions and measurements to verify before soldering

**Board:** 14 columns (1–14) × 20 rows (A–T) at 2.54 mm pitch. Each hole has its own
isolated pad. You make every connection with a component leg, a solder bridge
between neighbouring pads, or a wire. The extra pads without holes along the two short
edges are not used. All coordinates are **top (component) side, row A at the top**.

**Verify these before soldering.** None could be checked against a datasheet while
this was written.

| # | Item | Value assumed here | If it differs |
|---|------|--------------------|---------------|
| V1 | **DEV-2 header row spacing.** Measure centre to centre. | **8 pitches (0.8"): left row in col 1, right row in col 9.** Best estimate from Apollo's pinout image, **not verified. Measure before soldering.** | 0.7": move the left row to col 2 and the left-side landing pads (J2, L2, Q2) to col 3. 0.9": the layout does not fit; stop and re-plan. |
| V2 | DEV-2 pin order (Apollo pinout image, component side up, USB-C at the bottom) | Left row from top: 3V3, GND, 2, 4, 5, 0, 1, 6, 7, 14, GND. Right row from top: 5V, GND, 16, 17, 23, 22, 21, 20, 19, 18, 15. | Read the silkscreen on your board. If the image was a bottom view, left and right swap and the layout is wrong. |
| V3 | DEV-2 outline | The PCB overhangs the bottom edge past row T, so USB-C sticks out. It does not cover row I or col 10 on the top side. | If it covers col 10, mount R1–R4 with their bodies over col 11 (already planned) and check the clearance. |
| V4 | R-78E5.0-0.5 pin order | pin 1 = +Vin, pin 2 = GND, pin 3 = +Vout (pin 1 is on the left when you look at the printed face) | Follow the datasheet. Only the holes matter: **Vin C8, GND D8, Vout E8.** |
| V5 | SparkFun PRT-10811 barrel jack legs | 3 legs in a row at 0.1": sleeve (GND), switch (unused), centre (+12 V) | With a 12 V adapter plugged in, find + and − with a meter. Put **+ in C4 and − in C2**; leave any switch leg unconnected or cut it off. |
| V6 | Molex 47053-1000 housing | About 10 mm long × 6 mm deep. Pins on 2.54 mm. With one empty row between headers, four of them fit in col 13. | Dry-fit all four headers and four fan plugs before soldering. |
| V7 | Fan header pin 1 | Pin 1 is marked on the housing or in the datasheet. | Pin 1 (GND) must sit on the **bottom** row of each header (E, J, O, T). Check with a fan plug: the black wire lands on that row. The friction ramp ends up on whichever side follows from that. |
| V8 | DEV-2 USB-to-5V path | USB VBUS connects straight to the 5V header pin (assumed, not checked). | This is why the diode and the "no USB after the regulator" rule exist. |

**Extra parts to buy:**

| Part | Qty | Why |
|------|-----|-----|
| 10 kΩ ¼ W axial resistor | 1 or more | Four tach pull-ups are needed; you have 3. |
| 1N5817 Schottky diode (DO-41) or similar | 1 or more | **Required.** D1 sits between the regulator output and the DEV-2 5V pin. |
| Solid-core hook-up wire, 22–24 AWG, in red, black, white, blue and green, plus bare tinned wire | – | Rails and links. Skip if you already have it. |

No sockets are used. The DEV-2's male pins solder straight into the board.

## 2. Placement

Top view. `.` means an empty hole. Lowercase marks underside wiring: `v` is the 12 V
rail running past, `g` is the GND rail running past. Uppercase `V` and `G` are the
holes where those rails are soldered.

```
         1    2    3    4    5    6    7    8    9   10   11   12   13   14
  A      .    .    .    .    .    .    .    .    .    .    .    .    .    V
  B      .    .    .    .    .    .    .    .    .    .    .    .   4P    v
  C      .  JK-  JKs  JK+    .    .    .  Uin    .    .    .    .   4T    v
  D      .    .    .    .    .    .    .  Ugd    .    .    .    G   4V    V
  E      .    .    .    .    .    .    . Uout    .    .    .    G   4G    v
  F      .    .    .    .    .    .    .    .    .    .    .    G    .    v
  G      .    .    .    .    .    .    .  D1a  D1k    .    .    g   3P    v
  H      .    .    .    .    .    .    .    .    .    .    .    g   3T    v
  I      .    .    .    .    .    .    .    .   5v    .    .    g   3V    V
  J    3V3   3v    .    .    .    .    .    .   5V    .    .    G   3G    v
  K    GND    .    .    .    .    .    .    .  GND  gnd    .    G    .    v
  L    IO2   p4    .    .    .    .    .    . IO16    .    .    g   2P    v
  M    IO4    .    .    .    .    .    .    . IO17    .    .    g   2T    v
  N    IO5    .    .    .    .    .    .    . IO23   R4   R4    g   2V    V
  O    IO0    .    .    .    .    .    .    . IO22   R3   R3    G   2G    v
  P    IO1    .    .    .    .    .    .    . IO21   p2    3    g    .    v
  Q    IO6   p3    .    .    .    .    .    . IO20   R2   R2    g   1P    v
  R    IO7    .    .    .    .    .    .    . IO19   p1    3    g   1T    v
  S   IO14    .    .    .    .    .    .    . IO18   R1   R1    g   1V    V
  T    GND    .    .    .    .    .    .    . IO15    .    .    G   1G    .
```

Key to the column 13 labels: `4P` = fan 4 pin 4 (PWM), `4T` = pin 3 (tach),
`4V` = pin 2 (+12 V), `4G` = pin 1 (GND). The other fans follow the same pattern.
Landing pads (each gets a short bridge to the DEV-2 pin next to it): `3v` (3V3),
`gnd`, `5v`, and `p1`–`p4` (PWM). Column 11 between N and S is the 3V3 rail (`3`).

**Column plan, left to right:**

| Columns | Use |
|---------|-----|
| 1, 9 | DEV-2 headers |
| 2–8 | Under the DEV-2 (rows J–T). Underside wires only. |
| 10 | Landing pads for tach and PWM |
| 11 | Pull-up bodies and the 3V3 rail (rows N–S) |
| 12 | GND rail. It also acts as a guard between the signals and 12 V. |
| 13 | Fan headers |
| 14 | 12 V rail, at the board edge, as far from the ESP as the board allows |

**GPIO mapping (update the firmware to match):**

| Fan | Header holes (pin 4 → pin 1) | PWM | Tach (10 kΩ pull-up to 3V3) |
|-----|------------------------------|-----|-----------------------------|
| 1 | Q13 R13 S13 T13 | **GPIO19** | **GPIO18** (R1) |
| 2 | L13 M13 N13 O13 | **GPIO21** | **GPIO20** (R2) |
| 3 | G13 H13 I13 J13 | **GPIO6** | **GPIO22** (R3) |
| 4 | B13 C13 D13 E13 | **GPIO2** | **GPIO23** (R4) |

No strapping pins (4, 5, 15) are used, and GPIO 0, 1, 16 and 17 stay free. Fans 1–2
sit nearest the DEV-2 and have the shortest wires.

**Parts placement:**

| Ref | Part | Holes | Notes |
|-----|------|-------|-------|
| U2 | Apollo DEV-2 | Left row J1–T1, right row J9–T9 | Component side up. 3V3 and 5V pins at row J. USB-C overhangs the bottom edge. Solder it directly. |
| JK | SparkFun PRT-10811 barrel jack | C2 (−), C3 (switch, unused), C4 (+) | The body lies over A1–C5 with the plug opening at the top edge (V5). |
| FAN1–4 | Molex 47053-1000 | Column 13, see the GPIO table | **Pin 4 at the top, pin 1 (GND) at the bottom** of each header. One empty row (F, K, P) between headers. Plug cables exit upward. |
| R1 | 10 kΩ, upright | S10–S11 | Fan 1 tach pull-up. **Body over col 11**, bent lead into col 10. |
| R2 | 10 kΩ, upright | Q10–Q11 | Fan 2 |
| R3 | 10 kΩ, upright | O10–O11 | Fan 3 (fit later) |
| R4 | 10 kΩ, upright | N10–N11 | Fan 4 (fit later; resistor still to buy) |
| U1 | R-78E5.0-0.5 | C8 Vin, D8 GND, E8 Vout | Fitted **last**. The printed face points toward column 1, and the body sits around cols 7–9. |
| D1 | 1N5817 Schottky, upright | G8 anode, G9 cathode | **Required.** Fitted **last**. The **band (cathode) goes to G9**. Body over G8, cathode lead bent down into G9. |

## 3. Connections, net by net

All wiring is on the **underside**, except component bodies. Wires are insulated
unless the table says bare.

- A **bridge** is a solder blob between two adjacent pads.
- A **rail** is a wire laid along a column and soldered only at the holes listed.
- A **link** is a short bare wire or a cut resistor lead.

Insulated wires may cross each other and may cross the bare GND or 3V3 rails.
**Nothing may cross or run along column 14 except the 12 V rail itself.**

### +12 V (red)

The jack and the 12 V rail stay in row A and column 14. Signals never cross them.

| From | To | Type |
|------|----|------|
| C4 (JK +) | Up to A4, then along row A to A14 | Red wire |
| A14 | Down column 14 to S14 | Red **insulated** wire as the rail. Strip short windows and solder only at A14, D14, I14, N14 and S14. |
| D14, I14, N14, S14 | D13, I13, N13, S13 (pin 2 of fans 4, 3, 2, 1) | Bridges |
| C4 | C8 (U1 Vin) | Red wire along row C. **Stage 5 only.** |

### GND (black or bare)

| From | To | Type |
|------|----|------|
| D12 | Down column 12 to T12 | **Bare** tinned wire as the rail. Solder it at D, E, F, J, K, O and T. |
| E12, J12, O12, T12 | E13, J13, O13, T13 (pin 1 of fans 4, 3, 2, 1) | Bridges |
| C2 (JK −) | Down to D2, then along row D to D12 | Black wire. Do **not** solder it at D8. |
| K12 | K10 | Black wire |
| K10 | K9 (DEV-2 GND) | Bridge, made after the DEV-2 is soldered (stage 2) |
| D8 (U1 GND) | F12 | Black wire. **Stage 5 only.** |

### 5 V (stage 5 only)

| From | To | Type |
|------|----|------|
| E8 (U1 Vout) | F8, then G8 (D1 anode) | Bridges E8–F8 and F8–G8. F8 is under the U1 body, but the underside pad is still free. |
| G8 | G9 | **D1**, with the band at G9 |
| G9 | H9, then I9 | Bare link along column 9 |
| I9 | J9 (DEV-2 5V) | Bridge. Make it **last**, after measuring (see stage 5). |

### 3V3 (white)

| From | To | Type |
|------|----|------|
| J1 (DEV-2 3V3) | J2 | Bridge |
| J2 | N11 | White wire, diagonally under the DEV-2. Cross the right header row between L9 and M9 (unused GPIO16 and GPIO17). |
| N11 | Down column 11 to S11 | Bare rail. Solder it only at N11, O11, Q11 and S11, which are the R4, R3, R2 and R1 legs. Leave P11 and R11 unsoldered. |

### Fan signals (PWM blue, tach green)

Each wire runs from the header pin pad to a landing pad. A bridge then joins the
landing pad to the DEV-2 pin.

| Net | Wire | Route | Bridge to DEV-2 |
|-----|------|-------|-----------------|
| Fan 1 PWM, GPIO19 | Q13 → R10 | Short diagonal | R10–R9 |
| Fan 1 tach, GPIO18 | R13 → S10 (R1 lead) | Short diagonal. Keep it off S13, which carries 12 V. | S10–S9 |
| Fan 2 PWM, GPIO21 | L13 → P10 | Down beside column 12 to row P, then left | P10–P9 |
| Fan 2 tach, GPIO20 | M13 → Q10 (R2 lead) | Down beside column 12 to row Q, then left | Q10–Q9 |
| Fan 3 tach, GPIO22 | H13 → O10 (R3 lead) | Left to the col 10–11 corridor, then down | O10–O9 |
| Fan 4 tach, GPIO23 | C13 → N10 (R4 lead) | Left to the corridor, then down | N10–N9 |
| Fan 3 PWM, GPIO6 | G13 → Q2 | Corridor down to row K/L, then under the DEV-2 between K9 and L9, down column 3, and left to Q2 | Q2–Q1 |
| Fan 4 PWM, GPIO2 | B13 → L2 | Corridor down to row K/L, then under the DEV-2 to L2 | L2–L1 |

Unused DEV-2 pins (L9, M9, T9, K1, M1–P1, R1, S1, T1) are soldered for strength only.

## 4. Build and test order

Unplug **everything** before each soldering session. Before applying power at each
stage, use the meter's continuity mode to confirm:

- The 12 V rail (A14) is **open** to GND (D12).
- The 12 V rail is **open** to every signal pad in column 13: B, C, G, H, L, M, Q and R.

### Stage 1: 12 V input, rails, and all four fan headers (no DEV-2)

1. Fit the jack.
2. Fit the red wire C4 → A4 → A14 and the 12 V rail with its four pin-2 bridges.
3. Fit the GND rail, the jack GND wire, and the K12–K10 wire.
4. Fit FAN1–FAN4 with their pin-1 bridges.
5. Keep the DEV-2 holes clean: no solder in J1–T1 or J9–T9 yet.
6. Plug in the 12 V adapter and check:
   - 12 V between D14 and D12 (and at I14, N14, S14).
   - **0 V on all 22 DEV-2 holes**, on every landing pad (J2, L2, Q2, I9, K10, N10–S10), and on every column 13 signal pad.

### Stage 2: DEV-2 and the fan 1 channel, powered from USB

1. Flash the firmware with the new GPIO mapping over USB before soldering the DEV-2 in. You can also flash it on the board, as long as U1 and D1 are not fitted.
2. Solder the DEV-2.
3. Make these bridges: K10–K9 (common GND) and J1–J2. Fit the 3V3 wire and the 3V3 rail.
4. Fit R1 and make the bridges S10–S9 and R10–R9.
5. Fit the wires Q13 → R10 and R13 → S10.
6. With the board unpowered, use the meter's resistance mode to confirm:
   - About 10 kΩ from S9 to J1.
   - Open from R9 and S9 to A14.
7. Power on in this order: USB-C from the computer to the DEV-2 first, then 12 V on the jack, then plug fan 1 into FAN1.
   - The computer ground and the adapter ground are now joined through the board. That is normal with an isolated wall adapter.
8. Test that fan 1 changes speed and reports RPM.

### Stage 3: fan 2 channel

1. Fit R2 and make the bridges Q10–Q9 and P10–P9.
2. Fit the wires L13 → P10 and M13 → Q10.
3. Repeat the stage 2 resistance checks for Q9 and P9.
4. Power on as in stage 2 and test fan 2.

### Stage 4: fans 3 and 4 (later)

1. Fit R3 and R4. Make the bridges O10–O9, N10–N9, Q2–Q1 and L2–L1.
2. Fit the four wires from the fan 3 and fan 4 rows of the signal table.
3. Repeat the checks and test.

### Stage 5: regulator and diode (last)

1. **Unplug USB from now on.** Fit U1 and D1. Make the bridges E8–F8–G8, fit the link G9–H9–I9, fit the red wire C4–C8 and fit the black wire D8–F12. Do **not** make the I9–J9 bridge yet.
2. Apply 12 V only and measure:
   - About 5.0 V at E8.
   - 4.7–5.0 V at I9.
   - Nothing yet at J9, because the DEV-2 is unpowered.
3. Unplug the 12 V. Bridge I9–J9.
4. Apply 12 V and measure:
   - 4.6–4.9 V at J9, under the DEV-2's load.
   - 3.3 V at J1.
5. Confirm all fans run on 12 V alone.

> **Warning: once U1 is fitted, never connect USB-C to the DEV-2.** D1 stops USB from
> back-feeding the regulator, but treat "no USB" as the rule anyway. Do all firmware
> updates over Wi-Fi (OTA).

## 5. Common mistakes

- **Regulator reversed or shifted.** The order must be Vin C8, GND D8, Vout E8. A reversed R-78E puts 12 V on the 5 V net.
- **D1 backwards.** The band goes to G9, on the DEV-2 side. If D1 is reversed, the DEV-2 gets no power from 12 V.
- **Fan header upside down.** Pin 1 (GND) must be on the bottom row of each header (E, J, O, T). If it is reversed, 12 V lands on the fan's tach output. Dry-fit a fan plug and check that the black wire meets the GND row.
- **USB and 12 V both connected after stage 5.** Back-feed risk. USB is only for stages 2–4.
- **12 V onto a GPIO.** The most likely cause is a solder blob between column 13 and column 14 on a signal row (B, C, G, H, L, M, Q, R), or bare 12 V wire. The 12 V rail must be insulated with windows only at A, D, I, N and S. Run the continuity checks before every power-up.
- **Upright resistor leads.** Their bent leads can touch the neighbouring DEV-2 pin or the column 12 GND rail. Bend them tight and check.
- **Solder in DEV-2 holes before stage 2.** If a hole fills, clear it with solder wick before fitting the board.
