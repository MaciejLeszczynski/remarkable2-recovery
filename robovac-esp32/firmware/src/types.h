// Plain data shared between the hardware layer and the decision logic.
// Deliberately free of Arduino headers so behaviour.cpp can be built and
// tested on a PC.
#pragma once
#include <cstdint>

constexpr int CLIFF_COUNT = 4;

enum class State : uint8_t {
  Boot, Idle, Cleaning, BackUp, Turn, Docking, Charging, Stuck, Sleep
};

enum class Command : uint8_t {
  None, Start, Stop, Pause, Dock, Spot, FanLow, FanHigh
};

struct Sensors {
  uint32_t now_ms      = 0;

  bool bump_left       = false;
  bool bump_right      = false;
  bool cliff[CLIFF_COUNT] = {false, false, false, false};
  bool drop_left       = false;   // wheel lifted off the floor
  bool drop_right      = false;
  bool dustbin_present = true;

  bool charging        = false;   // voltage on the dock contacts
  float battery_v      = 16.0f;
  uint8_t battery_pct  = 100;

  bool dock_left       = false;   // demodulated dock beacons
  bool dock_right      = false;
  bool dock_centre     = false;

  int32_t enc_left     = 0;       // cumulative counts
  int32_t enc_right    = 0;
};

struct Actuators {
  int16_t drive_left  = 0;        // -255..255, positive = forward
  int16_t drive_right = 0;
  uint8_t fan         = 0;        // 0..255
  uint8_t main_brush  = 0;
  uint8_t side_brush  = 0;
  bool    beep        = false;
};

const char* state_name(State s);
