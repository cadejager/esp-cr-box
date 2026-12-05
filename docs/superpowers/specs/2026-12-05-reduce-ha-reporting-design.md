# Reduce reporting to Home Assistant — design

Date: 2026-12-05. Status: approved.

## Intent

Cut the traffic the CR-box sends to Home Assistant, ahead of a future move to a
Thread network. The main **Fan RPM** entity stays the one everyday speed
sensor; per-fan detail becomes diagnostic and is only reported on demand.

## Goals

- **Fan 1–4 RPM** move to the Diagnostic category.
- **Fan 1–4 RPM** and **Fan 1–4 PWM** are reported to HA only while a new
  diagnostic switch, **Fan Diagnostics**, is on.
- **Fan RPM** (fastest fan) publishes only on a change of 10 RPM or more, plus a
  heartbeat every 15 minutes.

## Non-goals

- No change to fan control: the supervisor must keep reading every tach at full
  rate whatever the switch says.
- **Fan 1–4 Rank** and **Fans Detected** are unchanged (they only change on
  recalibration).
- **Uptime** stays at ESPHome's default 60 s update interval.

## Anti-goals

- Anything that makes gap control depend on the switch or on HA connectivity.

## Decisions

- **Switch "Fan Diagnostics"**: template switch, `entity_category: diagnostic`,
  optimistic, `restore_mode: RESTORE_DEFAULT_OFF` (off on a fresh install,
  remembered across reboots).
- **Switch off = stop reporting.** Entities keep their last value in HA; nothing
  is published to mark them unknown. When switched on, values resume on their
  next update (about 1 s for RPM; PWM on its next change).
- **Entity names unchanged** (Fan N RPM, Fan N PWM, Fan RPM) so HA history
  carries over.
- **Fan RPM threshold**: bring-up measured the leader steady within about
  ±2 RPM, so a 10 RPM delta ignores noise and glitches while real changes show
  within about a second. The 15 min heartbeat keeps HA history from going flat
  and distinguishes a quiet sensor from a dead one.
- **README**: the "Before final release" plan to set `disabled_by_default` on
  the per-fan entities is replaced by this switch.

## Approaches considered

1. **YAML only (chosen).** The four `pulse_meter` tach sensors become
   `internal: true` (the supervisor keeps reading them). Each fan gets an
   HA-facing `copy` sensor named "Fan N RPM" (diagnostic) with a filter lambda
   that returns `{}` while the switch is off. The same lambda filter goes on the
   existing `cr_fans` `duty:` sensors. **Fan RPM** gets `delta` + `heartbeat`
   filters combined with `or`. No C++ change, no new host tests.
2. **Gate in the C++ component.** A flag on `CrFans` set from the switch,
   checked before each publish. More code and tests for the same result; the
   tach copies would still be needed in YAML.

## Left to the builder

- Exact filter syntax (verify `copy`, `or`, `delta`, `heartbeat` against the
  ESPHome version in use) and the switch's icon.
- Confirm by compiling; behaviour is checked on the box after a USB flash.
