// ======================================================================
//  PIN MAP — every value here is a GUESS until you fill it in from
//  hardware/signal-map.md. Nothing will work until you do.
//
//  These are ESP32 pins. Avoid GPIO 6-11 (flash), and remember GPIO
//  34-39 are input-only with no pull-ups — fine for ADC, useless for
//  outputs. GPIO 0, 2, 12, 15 affect boot; don't hang pulled-up sensors
//  off them.
// ======================================================================
#pragma once

// ---- the escape hatch -------------------------------------------------
// Drive LOW to hold the STM32 in reset and take the board. Drive HIGH
// (or leave as input) to hand control back. See docs/07 section 1.
#define PIN_STM32_NRST      25
// If the board has a soft power latch, the ESP32 must hold it. -1 if not.
#define PIN_PWR_LATCH       -1

// ---- drive motors (H-bridge inputs on the mainboard) ------------------
#define PIN_DRIVE_L_PWM     32
#define PIN_DRIVE_L_DIR     33
#define PIN_DRIVE_R_PWM     26
#define PIN_DRIVE_R_DIR     27

// ---- cleaning motors --------------------------------------------------
#define PIN_FAN_PWM         14
#define PIN_MAIN_BRUSH_PWM  13
#define PIN_SIDE_BRUSH_PWM  23

// ---- encoders (interrupt-capable) -------------------------------------
#define PIN_ENC_L           18
#define PIN_ENC_R           19

// ---- digital sensors (active LOW, internal pull-up) -------------------
#define PIN_BUMP_L           4
#define PIN_BUMP_R           5
#define PIN_DROP_L          16
#define PIN_DROP_R          17
#define PIN_DUSTBIN         21

// ---- analogue sensors (input-only pins are fine here) -----------------
#define PIN_CLIFF_0         36
#define PIN_CLIFF_1         39
#define PIN_CLIFF_2         34
#define PIN_CLIFF_3         35
#define PIN_BATTERY_ADC     -1   // -1 = use the ADS1115 instead

// Cliff sensors are reflective: lots of reflection means floor, little
// means a drop. Calibrate over your actual flooring, including the
// darkest rug you own, and leave margin — a black mat reads like a void.
#define CLIFF_THRESHOLD   1200   // raw ADC counts; below this = no floor

// ---- dock beacons (demodulated IR receiver outputs, active LOW) -------
#define PIN_DOCK_L          -1
#define PIN_DOCK_R          -1
#define PIN_DOCK_C          -1

// ---- battery ----------------------------------------------------------
#define BATTERY_DIVIDER     6.0f   // 100k/20k
#define BATTERY_FULL_V     16.8f   // 4S Li-ion
#define BATTERY_EMPTY_V    13.2f

// ---- control loop -----------------------------------------------------
#define CONTROL_HZ         100
#define WATCHDOG_MS       1000     // motors cut if the loop stalls this long

// ---- MQTT -------------------------------------------------------------
#define MQTT_HOST       "192.168.1.10"
#define MQTT_PORT       1883
#define MQTT_USER       "robovac"
#define MQTT_PASS       "changeme"
#define DEVICE_ID       "robovac"
#define DEVICE_NAME     "Robot Vacuum"
