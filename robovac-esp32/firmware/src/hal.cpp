#include <Arduino.h>
#include "hal.h"
#include "config.h"

namespace {

volatile int32_t enc_l = 0, enc_r = 0;
void IRAM_ATTR isr_enc_l() { ++enc_l; }
void IRAM_ATTR isr_enc_r() { ++enc_r; }

// Arduino-ESP32 changed the LEDC API in 3.0. Support both.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void pwm_attach(int pin, int /*ch*/) { ledcAttach(pin, 20000, 8); }
void pwm_write(int pin, int /*ch*/, uint8_t duty) { ledcWrite(pin, duty); }
#else
void pwm_attach(int pin, int ch) { ledcSetup(ch, 20000, 8); ledcAttachPin(pin, ch); }
void pwm_write(int /*pin*/, int ch, uint8_t duty) { ledcWrite(ch, duty); }
#endif

void motor(int pin_pwm, int pin_dir, int ch, int16_t v) {
  if (v >= 0) { digitalWrite(pin_dir, LOW);  pwm_write(pin_pwm, ch, v  > 255 ?  255 : v); }
  else        { digitalWrite(pin_dir, HIGH); pwm_write(pin_pwm, ch, -v > 255 ?  255 : -v); }
}

inline bool active_low(int pin) { return pin >= 0 && digitalRead(pin) == LOW; }

}  // namespace

namespace hal {

void take_board() {
  pinMode(PIN_STM32_NRST, OUTPUT);
  digitalWrite(PIN_STM32_NRST, LOW);          // hold the STM32 in reset
#if PIN_PWR_LATCH >= 0
  pinMode(PIN_PWR_LATCH, OUTPUT);
  digitalWrite(PIN_PWR_LATCH, HIGH);          // keep the rails alive
#endif
}

void release_board() {
  all_stop();
  pinMode(PIN_STM32_NRST, INPUT);             // let the board's pull-up win
}

void setup() {
  // Reset first, outputs second: never fight the STM32 for a pin.
  take_board();
  delay(10);

  const int outs[] = {PIN_DRIVE_L_DIR, PIN_DRIVE_R_DIR};
  for (int p : outs) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }

  pwm_attach(PIN_DRIVE_L_PWM, 0);
  pwm_attach(PIN_DRIVE_R_PWM, 1);
  pwm_attach(PIN_FAN_PWM, 2);
  pwm_attach(PIN_MAIN_BRUSH_PWM, 3);
  pwm_attach(PIN_SIDE_BRUSH_PWM, 4);
  all_stop();

  const int ins[] = {PIN_BUMP_L, PIN_BUMP_R, PIN_DROP_L, PIN_DROP_R,
                     PIN_DUSTBIN, PIN_DOCK_L, PIN_DOCK_R, PIN_DOCK_C};
  for (int p : ins) if (p >= 0) pinMode(p, INPUT_PULLUP);

  pinMode(PIN_ENC_L, INPUT_PULLUP);
  pinMode(PIN_ENC_R, INPUT_PULLUP);
  attachInterrupt(PIN_ENC_L, isr_enc_l, CHANGE);
  attachInterrupt(PIN_ENC_R, isr_enc_r, CHANGE);

  analogReadResolution(12);
}

void all_stop() {
  pwm_write(PIN_DRIVE_L_PWM, 0, 0);
  pwm_write(PIN_DRIVE_R_PWM, 1, 0);
  pwm_write(PIN_FAN_PWM, 2, 0);
  pwm_write(PIN_MAIN_BRUSH_PWM, 3, 0);
  pwm_write(PIN_SIDE_BRUSH_PWM, 4, 0);
}

uint8_t battery_percent(float v) {
  float pct = (v - BATTERY_EMPTY_V) / (BATTERY_FULL_V - BATTERY_EMPTY_V) * 100.0f;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return static_cast<uint8_t>(pct);
}

void read(Sensors& s) {
  s.now_ms = millis();

  s.bump_left  = active_low(PIN_BUMP_L);
  s.bump_right = active_low(PIN_BUMP_R);
  s.drop_left  = active_low(PIN_DROP_L);
  s.drop_right = active_low(PIN_DROP_R);
  s.dustbin_present = !active_low(PIN_DUSTBIN);

  const int cliff_pins[CLIFF_COUNT] = {PIN_CLIFF_0, PIN_CLIFF_1,
                                       PIN_CLIFF_2, PIN_CLIFF_3};
  for (int i = 0; i < CLIFF_COUNT; ++i)
    s.cliff[i] = cliff_pins[i] >= 0 &&
                 analogRead(cliff_pins[i]) < CLIFF_THRESHOLD;

  s.dock_left   = active_low(PIN_DOCK_L);
  s.dock_right  = active_low(PIN_DOCK_R);
  s.dock_centre = active_low(PIN_DOCK_C);

  s.enc_left  = enc_l;
  s.enc_right = enc_r;

#if PIN_BATTERY_ADC >= 0
  s.battery_v = analogReadMilliVolts(PIN_BATTERY_ADC) / 1000.0f * BATTERY_DIVIDER;
#endif
  // TODO: charge detection — opto across the dock contacts, see docs/04 §4.
  s.battery_pct = battery_percent(s.battery_v);
}

void apply(const Actuators& a) {
  motor(PIN_DRIVE_L_PWM, PIN_DRIVE_L_DIR, 0, a.drive_left);
  motor(PIN_DRIVE_R_PWM, PIN_DRIVE_R_DIR, 1, a.drive_right);
  pwm_write(PIN_FAN_PWM, 2, a.fan);
  pwm_write(PIN_MAIN_BRUSH_PWM, 3, a.main_brush);
  pwm_write(PIN_SIDE_BRUSH_PWM, 4, a.side_brush);
}

}  // namespace hal
