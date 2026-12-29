#include "behaviour.h"

const char* state_name(State s) {
  switch (s) {
    case State::Boot:     return "boot";
    case State::Idle:     return "idle";
    case State::Cleaning: return "cleaning";
    case State::BackUp:   return "backup";
    case State::Turn:     return "turn";
    case State::Docking:  return "returning";
    case State::Charging: return "docked";
    case State::Stuck:    return "error";
    case State::Sleep:    return "idle";
  }
  return "unknown";
}

void Behaviour::command(Command c) { pending_ = c; }

void Behaviour::enter(State s, uint32_t now) {
  state_ = s;
  entered_ms_ = now;
}

bool Behaviour::cliff_any(const Sensors& s) const {
  for (int i = 0; i < CLIFF_COUNT; ++i)
    if (s.cliff[i]) return true;
  return false;
}

uint32_t Behaviour::rand_turn() {
  rng_ = rng_ * 1664525u + 1013904223u;            // deterministic LCG
  uint32_t span = t_.turn_max_ms - t_.turn_min_ms;
  return t_.turn_min_ms + (rng_ >> 16) % (span ? span : 1);
}

Actuators Behaviour::step(const Sensors& s) {
  Actuators a;

  // ---- 1. commands ---------------------------------------------------
  switch (pending_) {
    case Command::Start:
    case Command::Spot:   if (!s.charging) enter(State::Cleaning, s.now_ms); break;
    case Command::Stop:
    case Command::Pause:  enter(State::Idle, s.now_ms); break;
    case Command::Dock:   enter(State::Docking, s.now_ms); break;
    case Command::FanLow:  fan_high_ = false; break;
    case Command::FanHigh: fan_high_ = true;  break;
    case Command::None: break;
  }
  pending_ = Command::None;

  // ---- 2. safety, evaluated before any state logic --------------------
  // These must be able to stop the robot from anywhere, every single loop.
  if (s.drop_left || s.drop_right) {
    enter(State::Idle, s.now_ms);
    return a;                                    // everything off
  }

  if (s.charging) {
    if (state_ != State::Charging) enter(State::Charging, s.now_ms);
    return a;
  }

  const bool driving_fwd =
      (state_ == State::Cleaning || state_ == State::Docking);

  if (driving_fwd && cliff_any(s)) {
    resume_ = state_;
    turn_dir_ = s.cliff[0] ? 1 : -1;             // back away from the edge
    turn_len_ = rand_turn();
    enter(State::BackUp, s.now_ms);
  } else if (driving_fwd && (s.bump_left || s.bump_right)) {
    resume_ = state_;
    turn_dir_ = s.bump_left ? 1 : -1;            // hit on the left, turn right
    turn_len_ = rand_turn();
    enter(State::BackUp, s.now_ms);
  }

  // ---- 3. low battery -------------------------------------------------
  if (state_ == State::Cleaning && s.battery_pct <= t_.dock_at_pct)
    enter(State::Docking, s.now_ms);

  // ---- 4. stuck detection --------------------------------------------
  const bool commanded_to_move =
      (state_ == State::Cleaning || state_ == State::Docking ||
       state_ == State::Turn     || state_ == State::BackUp);
  if (commanded_to_move) {
    if (!was_moving_) {              // rising edge: start the clock here,
      moved_ms_ = s.now_ms;          // otherwise it can never expire
      last_enc_l_ = s.enc_left;
      last_enc_r_ = s.enc_right;
    }
    const int32_t dl = s.enc_left  - last_enc_l_;
    const int32_t dr = s.enc_right - last_enc_r_;
    if (dl > t_.stuck_counts || dr > t_.stuck_counts ||
        dl < -t_.stuck_counts || dr < -t_.stuck_counts) {
      moved_ms_ = s.now_ms;
      last_enc_l_ = s.enc_left;
      last_enc_r_ = s.enc_right;
    } else if (s.now_ms - moved_ms_ > t_.stuck_ms) {
      enter(State::Stuck, s.now_ms);
    }
  } else {
    moved_ms_ = s.now_ms;
    last_enc_l_ = s.enc_left;
    last_enc_r_ = s.enc_right;
  }
  was_moving_ = commanded_to_move;

  // ---- 5. per-state outputs -------------------------------------------
  const uint32_t in_state = s.now_ms - entered_ms_;

  switch (state_) {
    case State::Boot:
      enter(State::Idle, s.now_ms);
      break;

    case State::Idle:
    case State::Sleep:
      break;                                     // all outputs stay zero

    case State::Stuck:
      a.beep = (in_state / 500) % 2 == 0;        // chirp until rescued
      break;

    case State::Charging:
      break;

    case State::Cleaning:
      a.drive_left  = t_.drive_speed;
      a.drive_right = t_.drive_speed;
      a.fan         = fan_high_ ? t_.fan_high : t_.fan_low;
      a.main_brush  = 255;
      a.side_brush  = 200;
      break;

    case State::BackUp:
      a.drive_left  = -t_.backup_speed;
      a.drive_right = -t_.backup_speed;
      a.main_brush  = 255;
      a.side_brush  = 200;
      a.fan         = fan_high_ ? t_.fan_high : t_.fan_low;
      if (in_state >= t_.backup_ms) enter(State::Turn, s.now_ms);
      break;

    case State::Turn:
      a.drive_left  = static_cast<int16_t>( turn_dir_ * t_.turn_speed);
      a.drive_right = static_cast<int16_t>(-turn_dir_ * t_.turn_speed);
      a.main_brush  = 255;
      a.side_brush  = 200;
      a.fan         = fan_high_ ? t_.fan_high : t_.fan_low;
      if (in_state >= turn_len_) enter(resume_, s.now_ms);
      break;

    case State::Docking:
      // Brushes and fan off on the way home: saves charge and stops the
      // robot redistributing dust it is about to park on.
      //
      // PLACEHOLDER HOMING. The real geometry depends on where the dock's
      // beams fall and where the receivers sit -- map the field first
      // (docs/07 section 4) and rewrite this.
      if (s.dock_centre) {
        a.drive_left  = t_.drive_speed / 2;
        a.drive_right = t_.drive_speed / 2;
      } else if (s.dock_left) {
        a.drive_left  = t_.turn_speed / 3;
        a.drive_right = t_.turn_speed;
      } else if (s.dock_right) {
        a.drive_left  = t_.turn_speed;
        a.drive_right = t_.turn_speed / 3;
      } else {
        a.drive_left  =  t_.turn_speed;          // sweep for a beacon
        a.drive_right = -t_.turn_speed;
      }
      break;
  }

  return a;
}
