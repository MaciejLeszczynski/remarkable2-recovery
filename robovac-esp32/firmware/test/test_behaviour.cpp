// Host-side tests for the decision logic. No Arduino, no hardware.
//   make -C firmware test
#include "../src/behaviour.h"
#include <cstdio>
#include <cstring>

static int failures = 0;
#define CHECK(cond, msg)                                                   \
  do {                                                                     \
    if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++failures; }         \
    else         { std::printf("  ok  : %s\n", msg); }                     \
  } while (0)

// Run the behaviour forward in 10 ms ticks, letting the caller mutate the
// sensor snapshot each tick.
template <typename F>
static Actuators run(Behaviour& b, Sensors& s, uint32_t ms, F each) {
  Actuators a;
  for (uint32_t i = 0; i < ms; i += 10) {
    s.now_ms += 10;
    each(s, i);
    a = b.step(s);
  }
  return a;
}
static void nop(Sensors&, uint32_t) {}

int main() {
  std::printf("start/stop\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start);
    Actuators a = b.step(s);
    CHECK(b.state() == State::Cleaning, "Start enters Cleaning");
    CHECK(a.drive_left > 0 && a.drive_right > 0, "drives forward");
    CHECK(a.fan > 0 && a.main_brush > 0, "fan and brush run");

    b.command(Command::Stop);
    a = b.step(s);
    CHECK(b.state() == State::Idle, "Stop enters Idle");
    CHECK(a.drive_left == 0 && a.drive_right == 0 && a.fan == 0,
          "all actuators off when idle");
  }

  std::printf("bump -> backup -> turn -> resume\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);

    s.bump_left = true;
    Actuators a = b.step(s);
    s.bump_left = false;
    CHECK(b.state() == State::BackUp, "bump enters BackUp");
    CHECK(a.drive_left < 0 && a.drive_right < 0, "reverses");

    a = run(b, s, 800, nop);
    CHECK(b.state() == State::Turn, "BackUp times out into Turn");
    CHECK(a.drive_left > 0 && a.drive_right < 0,
          "left bump turns right (wheels counter-rotate)");

    run(b, s, 1600, nop);
    CHECK(b.state() == State::Cleaning, "returns to Cleaning after Turn");
  }

  std::printf("cliff\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);
    s.cliff[1] = true;
    Actuators a = b.step(s);
    CHECK(b.state() == State::BackUp, "cliff enters BackUp");
    CHECK(a.drive_left < 0, "backs away from the drop");
  }

  std::printf("wheel drop is an immediate full stop\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);
    s.drop_left = true;
    Actuators a = b.step(s);
    CHECK(a.drive_left == 0 && a.drive_right == 0, "wheels stop");
    CHECK(a.fan == 0 && a.main_brush == 0 && a.side_brush == 0,
          "fan and brushes stop too");
    CHECK(b.state() == State::Idle, "state is Idle");
  }

  std::printf("charging wins over everything\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);
    s.charging = true;
    Actuators a = b.step(s);
    CHECK(b.state() == State::Charging, "charging detected");
    CHECK(a.drive_left == 0 && a.fan == 0, "outputs off while charging");
    CHECK(std::strcmp(state_name(b.state()), "docked") == 0,
          "reports 'docked' to HA");
  }

  std::printf("low battery sends it home\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);
    s.battery_pct = 15;
    b.step(s);
    CHECK(b.state() == State::Docking, "docks below threshold");
    CHECK(std::strcmp(state_name(b.state()), "returning") == 0,
          "reports 'returning' to HA");
    Actuators a = b.step(s);
    CHECK(a.fan == 0 && a.main_brush == 0,
          "fan and brushes off on the way home");
  }

  std::printf("stuck detection\n");
  {
    Behaviour b; Sensors s;
    b.command(Command::Start); b.step(s);
    // encoders never move while we are commanded to drive
    run(b, s, 4000, nop);
    CHECK(b.state() == State::Stuck, "no encoder movement -> Stuck");
    CHECK(std::strcmp(state_name(b.state()), "error") == 0,
          "reports 'error' to HA");

    Behaviour b2; Sensors s2;
    b2.command(Command::Start); b2.step(s2);
    run(b2, s2, 4000, [](Sensors& x, uint32_t) { x.enc_left += 5; x.enc_right += 5; });
    CHECK(b2.state() == State::Cleaning, "moving encoders -> not stuck");
  }

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "PASSED",
              failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
