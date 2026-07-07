# Architecture

OpenEmber is layered so that **fire safety lives in one place** and everything
above it — recipes, the web UI, MQTT — can only ever ask the controller to do
things through a small, safe API.

```
                    ┌───────────────────────────────────────────┐
                    │                main loop                    │
                    │  (main.cpp: sample → control → net, 2 Hz)   │
                    └───────────────────────────────────────────┘
                                       │
        ┌──────────────┬───────────────┼───────────────┬───────────────┐
        ▼              ▼               ▼               ▼               ▼
   TempSensor     GrillController   RecipeEngine     WebUi          MqttClient
   (RTD + NTC)    (state machine,   (Make Now step   (REST + UI)    (HA discovery)
        │          PID, safety)      sequencing)         │               │
        │              │                  │              └──── StatusJson ┘
        │              ▼                  │
        │          Outputs  ◄─────────────┘ (only via setSetpoint/start/…)
        │        (auger/igniter/fan relays)
        └── Storage (LittleFS: config, recipes, resume) ──┘
```

## Layers

**Hardware (`src/hardware/`)**
- `Outputs` — dumb, safe GPIO wrapper for the relays. Knows polarity and
  `allOff()`; knows nothing about grilling.
- `TempSensor` — grill RTD via a MAX31865 (Callendar–Van Dusen), meat probes via
  NTC dividers on the ADC (beta model). Returns `NAN` for any faulted channel so
  callers can never mistake a dead sensor for a real temperature.

**Control (`src/control/`)**
- `Pid` — normalised (0..1 duty) PID with anti-windup and derivative-on-measurement.
- `GrillController` — the **only** code that energises a load. A five-state
  machine (`OFF → IGNITING → RUNNING → SHUTDOWN`, plus latched `ERROR`) that owns
  the ignition sequence, the windowed auger/fan duty cycles, Super Smoke, the
  controlled shutdown, and every safety trip. Everything else calls just
  `start() / shutdown() / setSetpoint() / setSuperSmoke()`.

**Recipe (`src/recipe/`)**
- `Recipe` — fixed-size, heap-free model of a multi-step cook, plus JSON (de)serialisation.
- `RecipeEngine` — the Make Now behaviour: drives the controller through steps,
  advances on time/probe/grill/manual conditions, re-asserts the step setpoint
  so manual changes are ignored mid-cook, ends in Keep Warm or shutdown, and
  persists progress for resume-after-reboot.

**Storage (`src/storage/`)**
- `Storage` — LittleFS-backed config, per-recipe files, and the resume record.

**Net (`src/net/`)**
- `WifiManager` — STA with SoftAP fallback for first-time setup.
- `WebUi` — async REST API + serves the SPA in `data/www`.
- `MqttClient` — optional MQTT bridge with Home Assistant auto-discovery.
- `StatusJson` — the single serializer both REST and MQTT use, so every
  transport reports identical fields.

## The control tick

`main.cpp` samples temperatures at ~2 Hz. `GrillController::update()` is
internally rate-limited to `control::TICK_MS` (1 s). On each control tick it:

1. runs global safety checks (over-temp, sensor loss) whenever a fire could burn,
2. executes the current state's behaviour,
3. recomputes the auger duty from the PID once per `AUGER_WINDOW_MS` window,
4. publishes a fresh `GrillStatus` snapshot.

Network I/O never blocks control: the web server is async and MQTT/Wi-Fi work is
non-blocking with backoff. If Wi-Fi drops, the grill keeps cooking.

## Why the layering matters

A malformed recipe, a hostile MQTT message, or a UI bug can do at most what the
public `GrillController` API allows — request a setpoint in range, start, stop.
It cannot bypass the ignition sequence, hold the igniter on, or defeat the
over-temp cutoff, because none of those are reachable from outside the
controller.
