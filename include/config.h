// config.h — compile-time defaults and safety limits for OpenEmber.
//
// Runtime-tunable values (Wi-Fi credentials, PID gains, temperature offsets)
// live in /config.json on LittleFS and override these defaults at boot. The
// hard safety limits below are deliberately NOT runtime-overridable.
#pragma once

#ifndef OPENEMBER_VERSION
#define OPENEMBER_VERSION "0.0.0-dev"
#endif

// ---------------------------------------------------------------------------
// Temperature units: OpenEmber works internally in Fahrenheit (like the stock
// controller). The UI can present Celsius; conversion happens at the edges.
// ---------------------------------------------------------------------------
static constexpr float KEEP_WARM_F = 165.0f;   // matches "Keep Warm" behaviour
static constexpr float TEMP_MIN_F  = 150.0f;   // lowest selectable setpoint
static constexpr float TEMP_MAX_F  = 500.0f;   // highest selectable setpoint

// ---------------------------------------------------------------------------
// HARD SAFETY LIMITS — these trip the controller into a locked-out ERROR state
// and cannot be raised from config.json. Treat them as the last line of defence,
// not as normal operating parameters.
// ---------------------------------------------------------------------------
namespace safety {
    static constexpr float GRILL_OVERTEMP_F   = 550.0f;  // firepot runaway cutoff
    static constexpr float PROBE_MAX_VALID_F  = 600.0f;  // above this = sensor fault
    static constexpr float PROBE_MIN_VALID_F  = -40.0f;  // below this = open/fault
    static constexpr uint32_t IGNITE_TIMEOUT_S     = 600;   // must reach ignition rise in 10 min
    static constexpr uint32_t FLAMEOUT_TIMEOUT_S   = 300;   // sustained low-temp while running = flameout
    static constexpr float    IGNITE_RISE_F        = 115.0f; // temp that confirms a lit fire
    static constexpr float    FLAMEOUT_FLOOR_F     = 125.0f; // below this while running -> flameout watch (cf. Traeger LEr)
    static constexpr uint32_t SENSOR_STALE_MS      = 15000;  // no fresh grill temp = fault
}

// ---------------------------------------------------------------------------
// Control loop timing.
// ---------------------------------------------------------------------------
namespace control {
    static constexpr uint32_t TICK_MS         = 1000;  // controller update cadence
    static constexpr uint32_t AUGER_WINDOW_MS = 60000; // one auger duty window (matches ~P2 timing)
    static constexpr uint32_t AUGER_MIN_ON_MS = 3000;  // shortest meaningful auger pulse
    static constexpr uint32_t PRIME_MS        = 20000; // initial pellet prime at startup
    static constexpr uint32_t IGNITER_MAX_MS  = 300000;// igniter never energised longer than this
    static constexpr uint32_t SHUTDOWN_FAN_MS = 600000;// fan runs to burn out & cool (10 min)
    static constexpr float    SHUTDOWN_COOL_F = 150.0f;// consider cool once grill drops below this
}

// ---------------------------------------------------------------------------
// Default PID gains (auger duty per °F of error). Retunable via config.json.
// ---------------------------------------------------------------------------
namespace pid_defaults {
    static constexpr float KP = 0.020f;
    static constexpr float KI = 0.0009f;
    static constexpr float KD = 0.030f;
    // Super Smoke: bias toward a lower, cyclic burn (160–225°F band) that
    // smoulders pellets for more smoke. Caps auger duty and drops fan speed.
    static constexpr float SUPERSMOKE_MAX_DUTY = 0.35f;
    static constexpr float SUPERSMOKE_FAN_DUTY = 0.55f;
    static constexpr float SUPERSMOKE_MAX_F    = 225.0f; // super smoke is disabled above this setpoint
}

// ---------------------------------------------------------------------------
// Networking / identity.
// ---------------------------------------------------------------------------
namespace net_defaults {
    static constexpr char   HOSTNAME[]   = "openember";
    static constexpr char   AP_SSID[]    = "OpenEmber-Setup";
    static constexpr char   AP_PASS[]    = "grillon123";   // change me — WPA2 min 8 chars
    static constexpr uint16_t HTTP_PORT  = 80;
    static constexpr uint16_t MQTT_PORT  = 1883;
}
