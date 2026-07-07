// pins.h — GPIO assignments for the OpenEmber controller board.
//
// These defaults target a plain ESP32 dev board wired to a small relay/SSR
// board that switches the mains-voltage loads (auger, igniter, fan). Adjust to
// match your own carrier board. See docs/HARDWARE.md for the reference wiring.
//
// SAFETY: the auger, igniter, and fan run on mains voltage. They MUST be
// switched through appropriately rated relays or solid-state relays with proper
// isolation and fusing. Never wire mains directly to a GPIO. See docs/SAFETY.md.
#pragma once

// --- Drive mode -------------------------------------------------------------
// The Traeger D2 line (Pro 575/780, Ironwood, Timberline) runs LOW-VOLTAGE DC
// loads: a ~20-24V variable-speed, reversible DC auger (ELE144/KIT0577) and an
// independent variable-speed DC fan, fed by an external DC power brick
// (KIT0480 / ZF120A-2004500). For those grills use DRIVE_DC_PWM: the auger and
// fan are speed-controlled with PWM through a motor driver (e.g. a BTS7960 /
// DRV8871 H-bridge for the reversible auger, a logic-level MOSFET for the fan).
//
// Older AC-induction Traegers (non-WiFi Digital Pro, etc.) switch mains loads
// on/off through relays/SSRs — use DRIVE_RELAY for those.
#define DRIVE_DC_PWM   1   // 1 = variable-speed DC (D2); 0 = on/off relays (AC)

// --- Load outputs -----------------------------------------------------------
// In DRIVE_DC_PWM mode PIN_AUGER and PIN_FAN are PWM speed signals into a motor
// driver; PIN_AUGER_DIR selects auger direction (LOW = feed, HIGH = reverse to
// clear a jam). In DRIVE_RELAY mode PIN_AUGER/PIN_FAN drive relays on/off and
// PIN_AUGER_DIR is unused.
#define PIN_AUGER      25  // auger: PWM speed (DC) or relay (AC)
#define PIN_AUGER_DIR  33  // auger direction (DC drive only)
#define PIN_IGNITER    26  // hot-rod igniter (switched on/off via MOSFET/SSR)
#define PIN_FAN        27  // fan: PWM speed (DC) or relay (AC)
#define PIN_AUX        14  // spare output (e.g. grill light)

// Set to 1 if your relay board is active-LOW (most cheap opto relay boards are).
// Applies only to on/off outputs (igniter, aux, and loads in DRIVE_RELAY mode).
#define RELAY_ACTIVE_LOW 0

// PWM (LEDC) configuration for DC drive. 20 kHz keeps the motors out of the
// audible range; 10-bit gives 0..1023 duty steps.
#define PWM_FREQ_HZ    20000
#define PWM_RES_BITS   10
#define PWM_CH_AUGER   0
#define PWM_CH_FAN     1

// --- Grill temperature: MAX31865 RTD amplifier on the VSPI bus (PT1000) ---
#define PIN_RTD_CS     5   // MAX31865 chip-select
#define PIN_SPI_SCK    18
#define PIN_SPI_MISO   19
#define PIN_SPI_MOSI   23

// --- Meat probes: NTC thermistors on a divider into the ADC ---
// Up to two probes by default. ADC1 channels are used so Wi-Fi stays usable.
#define PIN_PROBE_1    34  // ADC1_CH6, input-only pin
#define PIN_PROBE_2    35  // ADC1_CH7, input-only pin
#define PROBE_COUNT    2

// --- User interface ---
#define PIN_BUZZER     32  // active buzzer for alarms
#define PIN_STATUS_LED 2   // onboard LED (heartbeat / fault indicator)
