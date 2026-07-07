# Feature parity with the Traeger Pro 575

How OpenEmber maps to the stock Pro 575 (D2 WiFIRE) feature set from Traeger's
marketing and app. ✅ = implemented · 🟡 = partial / different path · ⭐ = OpenEmber
does more than stock.

| Stock feature | OpenEmber | Notes |
| --- | --- | --- |
| **Temperature range 165–500 °F, 5 °F steps** | ✅ | `TEMP_MIN_F`/`TEMP_MAX_F`; UI slider steps 5 °F. (Stock reportedly ships capped at 450 °F and unlocks 500 °F via an app update — OpenEmber has no such cap.) |
| **PID hold with variable-speed auger + fan** | ✅ | The D2 uses PID + continuously variable DC drive (no P-setting). OpenEmber does the same: continuous auger/fan speed proportional to PID demand on DC builds. |
| **TurboTemp** (fast heat-up & lid-open recovery) | ✅ | Aggressive full-speed prime/ramp during ignition; PID's derivative term drives fast recovery after a temp drop. |
| **Automatic ignition & controlled shutdown** | ✅ | `IGNITING` (reverse un-jam → prime → confirm lit → cut igniter) and `SHUTDOWN` (burn-out + fan cool). |
| **Keep Warm (165 °F)** | ✅ | `KEEP_WARM_F`; auto-engaged at the end of a recipe, or set manually. |
| **Meat probe with target-temp alarm** | ✅ | Probe temps in status; a recipe `probe` step advances at target. HA fires the notification (see below). |
| **Make Now — guided multi-step recipes** | ⭐ | The `RecipeEngine`: multi-step recipes with time/probe/grill/manual advance, progress dots, Keep Warm finish, and **stop/resume** — but recipes live **on your device**, and you author your own (no vendor cloud). |
| **WiFIRE app: monitor & control over Wi-Fi** | 🟡 | Self-hosted **web UI + REST**, and **MQTT → Home Assistant** for phone dashboards, push notifications, and remote control. No Traeger cloud, no iOS/Android build needed. |
| **Alexa / Google voice control** | ✅ | Via Home Assistant's native Alexa/Google integrations once the grill is discovered over MQTT. |
| **1,600+ recipes in-app** | 🟡 | You bring your own recipes (simple JSON). Seeds included; share via files/PRs. Quantity is a content library, not firmware. |
| **Super Smoke** (Ironwood/Timberline; **not** on stock 575) | ⭐ | OpenEmber **adds** it to the 575: capped auger duty + reduced fan for a smoulder, active ≤ 225 °F. |
| **6-in-1 versatility** (grill/smoke/bake/roast/braise/BBQ) | ✅ | All just setpoint ranges — no special modes needed. |
| **Safety auto-shutdown + error codes (LEr/HEr/Er1/Er2)** | ✅ | `ERROR` state with reasons: over-temp (≈ HEr 550 °F), flameout/low-temp (≈ LEr <125 °F), sensor loss (≈ Er1/Er2), ignition failure. Fan cools on fault. |
| **Pellet-level sensor / low-pellet alert** | 🟡 | Not native to the stock 575 either (accessory `BAC523`, app-only). OpenEmber infers fuel-out indirectly via flameout detection; a hopper sensor could publish to a probe/HA input as a future add. |
| **Physical LCD + rotary-dial UI** | 🟡 | Replaced by the web UI + HA. A local rotary-encoder + display is a clean future addition — the UI is just another consumer of `GrillController`. |
| **Over-the-air firmware updates** | ✅ | Dual OTA app partitions reserved; add ArduinoOTA / web-update to push builds over Wi-Fi. |

## Where OpenEmber intentionally differs

- **No cloud.** Stock WiFIRE runs through Traeger's AWS IoT + Cognito cloud and
  the Traeger app. OpenEmber keeps everything local: your recipes, your control,
  your data. Home Assistant supplies the "app" so there's nothing proprietary in
  the loop and no phone app to maintain.
- **Programmable, not curated.** Make Now runs Traeger's recipes; OpenEmber runs
  *yours* — any multi-step temperature/probe/timer program you can express in a
  small JSON file, versioned and shareable.
- **Right to repair.** It runs on a controller you built and can inspect, on a
  grill whose excellent hardware outlives any given cloud API.

## Honest gaps

- No reproduction of Traeger's recipe **content library** — that's user-supplied.
- No native **pellet-level** hardware (neither has the stock 575).
- The stock **cloud/app account** features (social, cook history sync) are out of
  scope by design; Home Assistant covers logging/history/automation locally.
