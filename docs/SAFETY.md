# Safety

**OpenEmber controls a mains-powered appliance that lights a fire and reaches
500 °F. Read this before you build, flash, or run it. You are responsible for
your own safety and property. There is no warranty (see LICENSE).**

## The hazards are real

A pellet grill controller switches three mains-voltage loads and manages an
open flame in a hopper full of combustible fuel. The failure modes that hurt
people are:

| Failure | Consequence | How OpenEmber guards against it |
| --- | --- | --- |
| Auger runs continuously | Firepot overfills → **flare-up / grease fire** on next ignition | Auger is only ever driven by a windowed duty cycle with a hard max-on; `allOff()` on any fault |
| Igniter stays energised | Element burns out; sustained ignition risk | `IGNITER_MAX_MS` hard cap; igniter cut the instant a fire is confirmed |
| Grill runs away hot | Fire, warping, damage | `safety::GRILL_OVERTEMP_F` (550 °F) trips a latched `ERROR` and kills auger + igniter |
| Fire goes out but auger keeps feeding | Unburned pellets pile up, then **ignite all at once** | Flameout detector: sustained low temp while calling for heat → `ERROR` |
| Temperature sensor fails/disconnects | Controller "flies blind" | Stale/NaN grill temp → `ERROR`; the control loop never trusts a missing reading |

These are defence-in-depth, **not** a substitute for supervision.

## Non-negotiable build rules

1. **Never wire mains directly to an ESP32 GPIO.** Switch the auger, igniter,
   and fan through properly rated relays or solid-state relays with opto
   isolation, on a separate board, with correct creepage/clearance.
2. **Fuse the mains input** and use a grounded metal enclosure. The igniter
   alone can draw several hundred watts.
3. **Keep low-voltage (ESP32, probes, RTD) physically and electrically
   isolated** from the mains section. Use a proper isolated SMPS for the 5 V/3.3 V
   rails — do not "borrow" neutral.
4. **The loads must fail safe.** With the ESP32 unpowered or in reset, every
   relay must be de-energised (loads OFF). Choose relay polarity accordingly and
   set `RELAY_ACTIVE_LOW` in `pins.h` to match.
5. **Add an independent hardware safety** where you can — e.g. a thermal cutoff
   (klixon) in series with the igniter, and a mechanical over-temp switch. The
   firmware is one layer, not the only layer.

## Operating rules

- **Never leave a lit grill unattended**, regardless of firmware. Keep a fire
  extinguisher rated for grease fires nearby.
- Do a **dry run with the loads disconnected** first: watch the serial log and
  the web UI confirm the state machine (ignition → run → shutdown) before you
  ever connect the auger/igniter/fan.
- After any `ERROR`, find the cause before clearing. `clearError()` deliberately
  refuses until the grill is cool and the sensor reads valid again.
- The hard limits in `config.h` under `namespace safety` are the last line of
  defence and are **not** overridable from `config.json`. Do not raise them.

## What this project is not

OpenEmber is an independent right-to-repair / hobbyist project. It is not
affiliated with, endorsed by, or supported by Traeger. Replacing your
controller may void your warranty and, depending on how you do it, your
insurance posture. Understand that before you start.
