#pragma once
#include "types.h"

// Tunables. Milliseconds unless stated.
struct Tuning {
  uint16_t drive_speed   = 180;   // cruise PWM
  uint16_t turn_speed    = 150;
  uint16_t backup_speed  = 140;
  uint32_t backup_ms     = 700;
  uint32_t turn_min_ms   = 450;   // randomised bounce angle
  uint32_t turn_max_ms   = 1400;
  uint32_t stuck_ms      = 3000;  // commanded to drive, encoders not moving
  int32_t  stuck_counts  = 20;    // counts that prove we actually moved
  uint8_t  dock_at_pct   = 20;    // start homing below this
  uint8_t  fan_low       = 150;
  uint8_t  fan_high      = 255;
};

class Behaviour {
 public:
  explicit Behaviour(const Tuning& t = Tuning{}) : t_(t) {}

  void command(Command c);
  Actuators step(const Sensors& s);

  State state() const { return state_; }
  bool fan_high() const { return fan_high_; }

 private:
  void enter(State s, uint32_t now);
  bool cliff_any(const Sensors& s) const;
  uint32_t rand_turn();

  Tuning   t_;
  State    state_        = State::Boot;
  State    resume_       = State::Idle;   // where to go after a bounce
  uint32_t entered_ms_   = 0;
  uint32_t turn_len_     = 0;
  int8_t   turn_dir_     = 1;             // +1 = turn right, -1 = turn left
  bool     fan_high_     = false;
  Command  pending_      = Command::None;

  // stuck detection
  bool     was_moving_   = false;
  uint32_t moved_ms_     = 0;
  int32_t  last_enc_l_   = 0;
  int32_t  last_enc_r_   = 0;

  uint32_t rng_          = 0x13572468;
};
