# Firmware skeleton

For the full takeover described in `../docs/07-firmware-replacement.md`.
The STM32F091 stays on the board, held in reset; this runs the robot.

```
src/types.h       plain structs shared across the layers
src/behaviour.*   the decision logic. NO Arduino dependencies.
src/config.h      pin map + tunables  <-- fill this in first
src/hal.*         Arduino/ESP32: pins, PWM, ADC, encoders
src/main.cpp      two tasks: control loop on core 1, MQTT on core 0
test/             host-side tests for behaviour.cpp
```

## Status

* `behaviour.cpp` — **written and tested.** `make test` runs 24 checks on a
  PC covering start/stop, bump recovery, cliff recovery, wheel-drop stop,
  charging, low-battery docking and stuck detection.
* `hal.cpp`, `main.cpp` — **written but never compiled or run.** There is no
  ESP32 toolchain in the environment these were written in. Expect to fix
  build errors on first `pio run`.
* `config.h` — **every pin is a placeholder.** Nothing works until you fill
  it in from `../hardware/signal-map.md`.
* Docking in `behaviour.cpp` is a deliberate stub. See `docs/07` §4.

## Build

```bash
make test          # decision logic, on your PC — do this first and often
pio run            # firmware
pio run -t upload  # first flash over USB; after that ArduinoOTA
```

## Why the logic is Arduino-free

Debugging "why did it drive off the step" by reflashing a robot is miserable.
Because `behaviour.cpp` only takes a `Sensors` struct and returns an
`Actuators` struct, you can reproduce any situation as a test case in seconds.
Add a failing test first, then fix it. Keep the hardware out of the loop.

## Safety while bringing it up

1. **Wheels off the ground.** Prop the robot on a box until the FSM is doing
   what you expect.
2. Bring up one actuator at a time. A miswired H-bridge input can shoot-through
   and destroy the driver.
3. Keep `PIN_STM32_NRST` correct from the very first flash — if the ESP32 and
   the STM32 drive the same pin at once, something gets damaged.
4. Test cliff sensors over the darkest flooring in the house before trusting
   them near a staircase. A black rug reads much like a void.
5. `hal::release_board()` is your undo: it stops the motors and lets the
   STM32 out of reset.
