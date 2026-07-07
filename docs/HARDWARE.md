# Hardware — Traeger Pro 575 teardown & OpenEmber reference build

This is a reference teardown of the **Traeger Pro 575** (model `TFB57GLE`, 2019),
which uses the first-generation **"Pro D2" WiFIRE controller** (service part
`KIT0402`), plus the wiring you need to drop in an ESP32 running OpenEmber.

Every claim is tagged: **[CONFIRMED]** (official docs / OEM part listings / FCC /
multiple corroborating reports) · **[MARKETING]** (manufacturer claim, not
independently verified) · **[COMMUNITY]** (forum/DIY, no official teardown) ·
**[UNCONFIRMED]** (could not verify). Sources are listed at the end.

> ⚠️ Read [`SAFETY.md`](SAFETY.md) first. A physical teardown + multimeter is the
> only way to close the "[UNCONFIRMED]" gaps for *your* specific unit; part
> revisions change. Verify before you cut a wire.

---

## 0. The one fact that changes everything: the Pro 575 is a DC grill

Unlike older AC Traegers (Digital Pro / Pro Series 22/34), which switch 120 V
loads on the control board with relays/triacs, the **Pro 575 D2 runs entirely on
low-voltage DC.** [CONFIRMED]

- The grill plugs into the wall, but an **external power brick** converts AC to
  **20 V DC**, and *every* load runs off that DC bus. There is **no line voltage
  inside the grill body** and **no relay/triac on the controller** — loads are
  switched by MOSFETs and motor drivers. [CONFIRMED]
- Consequence for a replacement controller: you do **not** build an SSR/relay
  power stage (that's for AC grills). You build a DC power stage — an H-bridge
  for the auger, a MOSFET for the igniter, a PWM fan driver — plus RTD front-ends.

Retail listings that say "120 V AC, 95 W" describe only the wall input; the
internal bus is 20 V DC. [CONFIRMED]

---

## 1. Controllers & service parts

| Part | OEM # | Notes |
| --- | --- | --- |
| Pro 575 D2 WiFIRE controller | **`KIT0402`** | The target board. [CONFIRMED] |
| Pro 780 controller | `KIT0410` | Different SKU; same D2 harness family, feature-tiered firmware. [CONFIRMED] |
| Controller knob | `KIT0580` | Shared across D2 WiFIRE grills. [CONFIRMED] |
| Power brick | `KIT0480` / `ELE143` / `KIT0258` | Model **`ZF120A-2004500`**, in 100–240 VAC → out **20 V DC 4.5 A (90 W)**. [CONFIRMED] |
| AC power cord | `KIT0257` | Detachable NEMA. [CONFIRMED] |

The D2 controllers share a common connector/harness architecture across the
line; a Pro 575 board can be swapped for a higher-tier D2 board (e.g. one with
Super Smoke). [COMMUNITY]

**Board architecture:** external AC/DC brick (a *separate* part) → a **single
control PCB** behind the faceplate, fed 20 V DC. The heavy supply is not on the
logic board. [CONFIRMED that it's brick-fed; single-PCB is well-supported, not
proven by a die-level teardown]

---

## 2. Main ICs (what's on the stock board)

Traeger publishes nothing at chip level and no public teardown documents the
KIT0402 silicon, so this section is deliberately cautious.

| Function | Stock part | Confidence |
| --- | --- | --- |
| MCU + Wi-Fi | **ESP32-WROOM-32** family (Espressif) | [COMMUNITY-CONFIRMED] via network-scan OUI "ESPRESSIF" and the whole reverse-engineering community; exact module variant undocumented. FCC grantee for Traeger is `2AZAM`, but the controller filings' internals are sealed. |
| Grill RTD front-end | RTD-to-digital path (divider+ADC or a conditioner) | [UNCONFIRMED] exact IC. A **MAX31865** is what the DIY community uses and is the clean path for a rebuild. |
| Auger driver | 3-phase BLDC driver / H-bridge | [UNCONFIRMED] exact IC (variable speed + reverse confirmed; driver part not documented). |
| Fan driver | 4-wire PWM fan control | [UNCONFIRMED] exact IC. |
| Igniter switch | Low-side MOSFET | [COMMUNITY/inferred] (DC resistive load, no relay). |
| Buck to 5 V / 3.3 V | SMPS from the 20 V bus | [UNCONFIRMED] exact IC. |

Bottom line: the **ESP32** identification is solid; the analog front-ends and
power-stage part numbers are **not publicly known** and would need a physical
teardown to confirm.

---

## 3. Temperature sensing

### Grill / firepot sensor — **2-wire PT1000 RTD** [CONFIRMED]
- Platinum RTD, **1000 Ω @ 0 °C**, ~3.85 Ω/°C. Traeger sells it as the "RTD
  Temperature Sensor." **Not** PT100, **not** a thermocouple. (One generic
  Traeger doc loosely lists "thermocouple" for D2 — treat as a doc error; the
  part itself and every sensor-specific source say PT1000 RTD.) [CONFIRMED]
- **Non-polarized**, two white wires landing on a **2-position green screw
  terminal** on the controller. [CONFIRMED]
- **OpenEmber:** read with a **MAX31865 configured for PT1000 (ref resistor
  4300 Ω)**. This is exactly `TempSensor(1000.0, 4300.0)` — the default in
  `main.cpp`.

### Meat probe — 3.5 mm mono jack; sensor element is contested
- Connector: **3.5 mm (1/8") mono/TRS plug**, 2-conductor (tip + sleeve),
  cross-compatible with Pit Boss / GMG / Louisiana probes. One jack on the Pro
  575 ("1 included, capacity to add another"). [CONFIRMED]
- **Element type is a genuine community disagreement:**
  - **NTC thermistor (likely ~100 kΩ @ 25 °C, β≈3950):** the whole cross-compatible
    pellet-probe industry uses NTCs; a 2-conductor plug fits. [COMMUNITY / strongest inference]
  - **PT1000 RTD:** some Traeger forum posts + aftermarket listings call the meat
    probe a PT1000 (chosen for >266 °F survivability). [COMMUNITY / conflicting]
- **How to settle it for your unit:** measure the probe at room temp and in
  boiling water. **~100 kΩ falling with heat → NTC 100k/β3950**; **~1080 Ω rising
  with heat → PT1000.**
- **OpenEmber default:** NTC thermistor front-end (voltage divider into the ADC,
  β-model in `TempSensor`), which matches the ubiquitous 3.5 mm aftermarket
  probes. Tune `ProbeConfig` (seriesResistor / nominalR / betaCoeff / offsetF)
  to your probe, or, if yours is a PT1000, read it with a second MAX31865
  instead. The stock probe is known to read low, so a per-probe `offsetF` is
  provided. [COMMUNITY caution]

---

## 4. Loads / actuators

| Load | OEM # | Electrical | Connector | Switched by |
| --- | --- | --- | --- | --- |
| **Auger motor** | `KIT0577` (harness `ELE161`) | **DC, ~20–24 V**, variable-speed, **reversible** (jam clearing) | **5-pin Molex** | H-bridge / commutation + PWM + direction. [CONFIRMED DC/variable/reverse; "brushless" is [MARKETING]; 5 pins imply hall/encoder feedback — [SPECULATION]] |
| **Hot-rod igniter** | `KIT0255` (`ELE145`) | **20 V DC, 55 W** (~2.75 A — the largest single load) | **2-pin Molex, clasp** (purple lead) | Low-side MOSFET, on/off. [CONFIRMED 20 V/55 W DC] |
| **Induction fan** | `KIT0411` (`ELE173`) | **12 V DC, 0.86 A (~10 W), ~3500 RPM**, 4-wire PWM (Sunon 11925SA-12R-class) | **4-pin Molex** (black/red/white/tan) | PWM speed control. One fan does both combustion + convection. [CONFIRMED 12 V variable] |

Notes:
- The "20-volt / brushless / industry-first" language is Traeger marketing; the
  **confirmable** facts are *DC + variable-speed + reversible auger + independent
  variable-speed 12 V fan + 20 V 55 W DC igniter*. [MARKETING vs CONFIRMED]
- The fan runs on a **12 V rail**, not the 20 V bus — your build needs a 12 V
  buck for it (or a 12 V fan driver). [CONFIRMED]

---

## 5. Connectors / harness (control board ↔ grill)

Traeger's official "D2 WiFIRE Grill Wiring" doc confirms **each connector is
uniquely keyed** (mates one way only); hot-rod and power use a pinch clasp.
**Per-pin pinouts are not published** and no teardown documents them pin-by-pin,
so this is connector type + wire color (confirmed) with pin function noted as
speculation. [CONFIRMED types/colors; [SPECULATION] pin assignment]

| Load | Connector | Wire colors | Function notes |
| --- | --- | --- | --- |
| Auger | 5-pin Molex (`ELE161`) | red at ctrl | 2 motor leads + likely 3 feedback/dir |
| Fan | 4-pin Molex | black/red/white/tan | GND / +12 V / tach / PWM (standard 4-wire) |
| Igniter | 2-pin Molex, clasp | purple | 20 V DC, 55 W |
| Grill RTD | 2-wire → **green screw terminal** | white / white | non-polarized PT1000 |
| Power in | clasp/barrel | — | 20 V DC from brick |
| Ground | green / green-yellow | — | bonded to auger bushing / chassis |
| Meat probe | 3.5 mm TRS jack on faceplate | — | tip + sleeve = sense element |

There is **no user-serviceable fuse** on the D2 — protection is electronic in the
power brick (OCP/OVP/short). A dead 575 is almost always a failed brick. [CONFIRMED]

---

## 6. User interface (stock)

- **Display:** monochrome **LCD**, non-touch, dot-matrix-style (renders menu text,
  temps, and error strings like `LEr`/`HEr`). Not OLED, not color. Exact backlight
  colour and pixel resolution are **[UNCONFIRMED]** (no citable source; the
  owner's manual is the place to confirm). [CONFIRMED monochrome LCD]
- **Controls:** a **single rotary dial** — rotate to change temperature in **5 °F**
  increments and to navigate menus, **press** to select (`KIT0580`) — plus a
  dedicated **IGNITE** button and a **power switch**. Keep Warm, Timer, and the
  probe alarm are **menu items reached with the dial**, not face buttons.
  [CONFIRMED] (Web descriptions of "arrow buttons" or "side buttons for Menu /
  Timer / Keep Warm / Super Smoke" are *other* Traeger controllers — do not apply
  them to the Pro 575.)

OpenEmber replaces this UI with a phone/desktop **web UI** and Home Assistant; an
optional local rotary-encoder + display is a natural future addition (the code is
structured so a UI is just another consumer of `GrillController`).

---

## 7. OpenEmber reference build (drop-in replacement controller)

Reuse the grill's existing sensors and actuators via their connectors; replace
only the brains.

| Grill side | Connect to | Board part |
| --- | --- | --- |
| 20 V DC brick | board V_in; buck to 12 V (fan), 5 V, 3.3 V (ESP32) | DC-DC bucks |
| PT1000 grill RTD (green terminal) | MAX31865 (PT1000, 4300 Ω ref) on VSPI | `PIN_RTD_CS/SCK/MISO/MOSI` |
| Meat probe (3.5 mm) | NTC divider → ADC1 (or 2nd MAX31865 if PT1000) | `PIN_PROBE_1/2` |
| Auger (5-pin, 20–24 V, reversible) | H-bridge (BTS7960 / DRV8871): PWM + DIR | `PIN_AUGER` (PWM), `PIN_AUGER_DIR` |
| Igniter (2-pin, 20 V 55 W) | logic-level MOSFET (≥5 A, heatsinked) | `PIN_IGNITER` |
| Fan (4-pin, 12 V PWM) | MOSFET / fan driver on 12 V rail | `PIN_FAN` (PWM) |

Set `DRIVE_DC_PWM 1` in `pins.h` (the default) for this build. For a **legacy AC
Traeger** instead, set `DRIVE_DC_PWM 0` and switch the AC auger/igniter/fan
through opto-isolated SSRs — the control logic is identical.

### Reference open-source projects worth reading
- **[jazzmonger/Traeger-PID-Controller](https://github.com/jazzmonger/Traeger-PID-Controller)** —
  ESP32 replacement controller with KiCad board files + BOM (targets AC grills
  with SSRs, so reuse the *logic*, not the power stage, for a DC 575).
- **[nebhead/PiFire](https://github.com/nebhead/PiFire)** — Pi-based controller;
  excellent reference for MAX31865 (RTD) + ADC probe front-ends and probe tuning.
- **[ESPHome MAX31865](https://esphome.io/components/sensor/max31865/)** — confirms
  PT1000 → 4300 Ω reference resistor.
- **pytraeger / go-traeger** — reverse-engineered *cloud* API (AWS IoT + MQTT/
  Cognito); no hardware content, but useful if you want to talk to stock grills.

---

## 8. Biggest unknowns (need a physical teardown to close)
1. Exact **primary MCU** part and **ESP32 module variant** on KIT0402.
2. Exact **pin-by-pin** assignment inside each Molex (only type + colour public).
3. Whether the auger is truly **brushless BLDC** vs brushed-with-encoder.
4. The stock **temperature-amplifier**, **BLDC driver**, and **buck** IC parts.
5. The official **RTD calibration curve** the stock controller expects.
6. The **meat-probe element** (NTC vs PT1000) — verify by measurement.

## Sources
- Traeger — D2 WiFIRE grill wiring: https://support.traeger.com/hc/en-us/articles/4407213082907-D2-WiFIRE-Grill-Wiring
- Traeger — power bricks for D2: https://support.traeger.com/hc/en-us/articles/37324012853659-Power-Bricks-for-D2-WiFIRE-Grills
- Traeger — RTD replacement: https://support.traeger.com/hc/en-us/articles/4417251505051-RTD-Replacement-Instructions
- Traeger — D2 Direct Drive: https://www.traeger.com/learn/d2-direct-drive
- Traeger — wired meat probes: https://support.traeger.com/hc/en-us/articles/4477084589595-Wired-Meat-Probes
- Traeger — diagnosing D2 induction fan: https://support.traeger.com/hc/en-us/articles/19565879234715-Diagnosing-Induction-Fan-Issues-on-a-D2-WiFIRE-Grill
- Controller KIT0402: https://pellet-stove-parts-4less.com/products/traeger-pro-575-d2-wifire-controller-kit-kit0402
- Auger `KIT0577`/`ELE144`: https://pellet-stove-parts-4less.com/products/traeger-auger-motor-for-pro-575-780-kit0577 · https://pellet-stove-parts-4less.com/products/traeger-dc-auger-motor-kit0271-ele144
- Igniter `KIT0255` (20 V/55 W): https://pellet-stove-parts-4less.com/products/ignitor-for-all-dc-motor-traeger-pellet-stoves-kit0255
- Fan `KIT0411` (12 V): https://pellet-stove-parts-4less.com/products/traeger-dc-fan-motor-kit0411
- Power brick `ZF120A-2004500`: https://www.amazon.com/dp/B0B5L2ZXBD
- ESP32 in WiFIRE (community): https://www.traegerforum.com/threads/eero-dual-band-mesh-router-and-wifire.871/
- Meat probe type debate: https://www.traegerforum.com/threads/what-type-of-temperature-probe-are-the-traeger-meat-probes.4931/
- Error codes LEr/HEr: https://support.traeger.com/hc/en-us/articles/4407219738139-LEr-Error-Code · https://support.traeger.com/hc/en-us/articles/4407219741211-HEr-Error-Code
