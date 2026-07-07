# Recipe format (programmable "Make Now")

A recipe is a small JSON document describing an ordered list of cook steps. It is
the OpenEmber analogue of Traeger's **Make Now**: load a recipe, tap **Begin
Cook**, and the grill drives itself through each step, advancing automatically
when the step's condition is met, and finishing in **Keep Warm** (165 °F) — or
shutting down.

Validate any recipe with `python3 tools/validate_recipe.py your_recipe.json`.
The machine-readable schema is [`recipes/schema.json`](../recipes/schema.json).

## Top-level fields

| Field | Type | Default | Notes |
| --- | --- | --- | --- |
| `id` | string | — (required) | Filename-safe unique id (`[a-z0-9_-]`, ≤ 39 chars). |
| `name` | string | = `id` | Human name shown in the UI. |
| `author` | string | `""` | Optional. |
| `keepWarm` | bool | `true` | When the last step finishes: `true` → hold 165 °F; `false` → controlled shutdown. |
| `steps` | array | — (required) | 1–16 steps, run in order. |

## Step fields

| Field | Type | Default | Notes |
| --- | --- | --- | --- |
| `name` | string | `"Step"` | Shown in the UI. |
| `setpointF` | number | `180` | Grill target for this step, 150–500 °F. |
| `superSmoke` | bool | `false` | Enable Super Smoke. Only effective at `setpointF ≤ 225 °F`. |
| `advance` | object | — (required) | How the step ends. |

### Advance conditions

| `type` | Extra fields | Advances when… |
| --- | --- | --- |
| `time` | `seconds` (int) | that many seconds have elapsed in the step |
| `probe` | `probe` (0/1), `targetF` | meat probe `probe` reaches `targetF` |
| `grill` | `targetF` | grill temperature reaches `targetF` (e.g. preheat before a sear) |
| `manual` | — | the user taps **Next Step** (or `POST /api/cook/next`) |

While a cook is `RUNNING`, manual setpoint / Super Smoke changes are rejected —
the recipe owns the grill (mirroring the stock app locking the controls).

## Example — reverse-seared ribeye

```json
{
  "id": "reverse_sear_steak",
  "name": "Reverse-Sear Ribeye",
  "keepWarm": false,
  "steps": [
    { "name": "Low smoke to temp", "setpointF": 225, "superSmoke": true,
      "advance": { "type": "probe", "probe": 0, "targetF": 118 } },
    { "name": "Preheat for sear", "setpointF": 500,
      "advance": { "type": "grill", "targetF": 480 } },
    { "name": "Sear — flip at the beep", "setpointF": 500,
      "advance": { "type": "manual" } },
    { "name": "Sear side two", "setpointF": 500,
      "advance": { "type": "probe", "probe": 0, "targetF": 130 } }
  ]
}
```

## Uploading recipes

- **Web UI:** open the *Recipe editor*, paste JSON, **Save**.
- **REST:** `POST /api/recipes` with the JSON body.
- **Bundled seeds:** the files in [`recipes/`](../recipes/) can be uploaded as-is.
- Recipes are stored one file per id at `/recipes/<id>.json` on the device's
  LittleFS and survive reboots. An in-progress cook is also persisted, so a
  power blip returns the grill to a **paused** cook you can resume.
