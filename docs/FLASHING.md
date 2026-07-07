# Flashing & first light

End-to-end: build the firmware, flash the ESP32, upload the web UI, wire it to
the grill, and do a safe first ignition. **Read [`SAFETY.md`](SAFETY.md) first.**

The golden rule: **prove the firmware and state machine with the mains loads
disconnected before you ever let it light a fire.**

---

## 0. Prerequisites

- An ESP32 dev board (ESP32-WROOM-32) and a USB cable.
- [PlatformIO](https://platformio.org/) (`pip install platformio`) or the VS Code
  extension. PlatformIO pulls the toolchain and libraries automatically.
- The reference controller board from [`HARDWARE.md`](HARDWARE.md) §7
  (MAX31865, motor driver, MOSFET, bucks) — **not needed for the dry-run in §3.**

```bash
git clone https://github.com/superbeetle1973/openember.git && cd openember
```

Check the settings in `include/pins.h` and `include/config.h`:
- `DRIVE_DC_PWM` — `1` for a Traeger D2 (Pro 575) DC drive, `0` for a legacy AC
  grill with relays/SSRs.
- `RELAY_ACTIVE_LOW` — match your relay board (AC builds only).
- Pin numbers — match your wiring.
- `safety::*` hard limits — leave them alone.

---

## 1. Build & flash the firmware

```bash
pio run                 # compile
pio run -t upload       # flash over USB (auto-detects the port)
pio device monitor      # 115200 baud — watch it boot
```

You should see:

```
OpenEmber x.y.z booting
Wi-Fi AP  http://192.168.4.1/
```

## 2. Upload the web UI

The UI in `data/www/` lives on the device's LittleFS, flashed separately:

```bash
pio run -t uploadfs     # uploads data/ to the littlefs partition
```

(The bundled recipes in `recipes/` are **not** auto-installed — upload them from
the web UI's Recipe editor, or `POST /api/recipes`, once you're online.)

## 3. First boot & network setup (no grill attached yet)

1. On its first boot with no saved Wi-Fi, OpenEmber starts a SoftAP
   **`OpenEmber-Setup`** (password in `config.h` → `net_defaults::AP_PASS`,
   default `grillon123` — change it).
2. Join that network, open **http://192.168.4.1/**.
3. Open the config (or `POST /api/config`) and set your 2.4 GHz Wi-Fi SSID +
   password, hostname, and — recommended — your MQTT broker for Home Assistant.
4. Reboot. It now joins your Wi-Fi; find it at `http://<hostname>.local/` (mDNS)
   or the IP shown on the serial monitor. The `netbadge` in the UI turns green.

## 4. Bench dry-run (loads still disconnected)

With the ESP32 powered but **auger / igniter / fan not connected**, drive the
state machine from the UI or curl and confirm the logic on the serial monitor
and the indicator dots:

```bash
curl -XPOST http://<ip>/api/grill/start        # → IGNITING (igniter+fan indicators on)
curl http://<ip>/api/status                     # watch state, augerDuty, fanOn
curl -XPOST http://<ip>/api/grill/shutdown      # → SHUTDOWN then OFF
```

Verify:
- `IGNITING` energises igniter + fan; the DC auger does a brief **reverse un-jam
  kick** then primes. Without a real RTD it will hit `ERROR: ignition failed`
  after the timeout — that is correct behaviour (no temperature rise).
- Attach the **RTD** and confirm `grill.tempF` reads a sane room temperature. If
  it reads `null`, check the MAX31865 wiring / `MAX31865_3WIRE` vs `_2WIRE`.
- Plug in a **meat probe** and confirm `probes[0].tempF` tracks (adjust
  `ProbeConfig` / `grillOffsetF` if it's off; see below).
- Unplug the RTD mid-run → the controller must trip to `ERROR: grill temp sensor
  lost`. This is your most important safety check — **do not skip it.**

## 5. Connect the loads & first light

Only after §4 passes:

1. Power off. Wire the auger, igniter, and fan through the DC power stage
   (H-bridge / MOSFET / fan driver) per [`HARDWARE.md`](HARDWARE.md) §7. Confirm
   **loads are de-energised when the ESP32 is in reset** (fail-safe).
2. With the hopper loaded and the grill lid **open**, start a cook at ~225 °F and
   **watch the whole ignition**: reverse kick → prime → fire catches → igniter
   cuts out → temperature climbs → PID settles. Keep an extinguisher nearby and
   never walk away.
3. Run a full `shutdown` and confirm the fan keeps running to burn out pellets
   and cool the firepot before it stops.

## 6. PID tuning

Defaults (`pid_defaults` in `config.h`) are a sane starting point. If the grill
overshoots or oscillates, tune live via `POST /api/config` (gains apply
immediately, no reflash):

- **Overshoot on the way up** → lower `kp`, raise `kd`.
- **Slow steady-state offset** → raise `ki` slightly.
- **Hunting / oscillation** → lower `ki` and `kp`.

Watch `augerDuty` and `grill.tempF` in `/api/status` while tuning. On DC drive
the auger runs at a *continuous variable speed* proportional to duty (that's what
holds temperature tight); on relay builds it pulses over a window.

Set a `grillOffsetF` if your RTD reads consistently high/low against a reference
thermometer, and a per-probe `offsetF` for the (often low-reading) meat probe.

## 7. Home Assistant

If you set an MQTT broker with `haDiscovery: true`, the grill auto-registers in
Home Assistant: grill temperature, grill state, each meat probe, the setpoint
(as a `number`) and Super Smoke (as a `switch`). From there you get dashboards,
push notifications (e.g. "probe hit 203 °F"), and Alexa/Google — no phone app
build required. See [`API.md`](API.md) for the topics.

## 8. OTA updates (optional)

The partition table reserves two OTA app slots. Once you've flashed once over
USB you can add an ArduinoOTA or the async web-update handler and push future
builds over Wi-Fi — handy when the controller is bolted to the grill.

---

## Troubleshooting

| Symptom | Likely cause / fix |
| --- | --- |
| `grill.tempF` is `null` | MAX31865 wiring or wrong wire count (`MAX31865_3WIRE`/`_2WIRE`); check the 4300 Ω ref for PT1000. |
| Boots to AP every time | Wi-Fi didn't save or 5 GHz SSID — the ESP32 is **2.4 GHz only**. |
| `ERROR: ignition failed` on the bench | Expected with no real RTD/fire. On the grill: pellets/igniter/auger jam. |
| Auger runs backwards | Swap `PIN_AUGER_DIR` sense or the H-bridge motor leads. |
| Web UI 404 | You flashed firmware but not the filesystem — run `pio run -t uploadfs`. |
| `mklittlefs: Bad CPU type in executable` on Apple Silicon | PlatformIO installed an x86_64 filesystem tool; install Rosetta (`softwareupdate --install-rosetta`) or build/upload from Linux. |
| MQTT not connecting | Broker host/port/creds; the state topic is `<hostname>/state`. |
