# 07 — Full firmware replacement

Take the robot over completely: the ESP32 becomes the brain, HA gets a real
`vacuum` entity with no IR and no button faking.

You're right that a V55 Pro is simple. It has no lidar, no SLAM, no gyro — it
bounces randomly, follows walls, and homes on an IR beacon. The *algorithm* is a
weekend. **The work is the hardware interface and the docking.**

---

## 1. The trick that makes this safe: hold NRST low

You do **not** have to desolder the STM32, and you do **not** have to erase it.

Pull **NRST (pin 14)** low and the STM32 stays in reset, where every GPIO reverts
to input-floating — high impedance. Its motor-driver outputs stop driving, its
sensor inputs stop loading. The ESP32 can then drive the board's existing
H-bridges and read its existing sensor conditioning, **with the stock firmware
untouched**.

Release NRST and the vacuum is exactly as it was.

That turns an irreversible project into a reversible one. It also means you
should **not** attempt an RDP-clearing flash erase — you gain nothing from it and
you lose your fallback forever.

> ### Check this before anything else: the power latch
> Many battery robots use a soft power latch — the MCU asserts a `PWR_EN` /
> `PWR_HOLD` line that keeps the regulators alive after the button press. On
> such a board, holding NRST low turns everything off.
>
> **Test:** hold NRST low, press CLEAN, and see whether the 3.3 V rail stays up.
> If it collapses, find the latch line (it'll be an MCU pin driving a P-FET or
> the enable pin of a buck converter) and have the ESP32 hold it high. Do this
> first, because if the rails won't stay up without the STM32, the whole
> approach needs rethinking.

---

## 2. What you actually have to map

Everything is already on the board with its drivers and conditioning. You are
not designing analogue electronics; you are finding which MCU pin goes where.
Fill in `hardware/signal-map.md` as you go.

| Group | Signals | How to find it |
|---|---|---|
| Drive motors | 2× (PWM + DIR, or 2× PWM per side) | Buzz from the motor connector to the H-bridge, then to the MCU |
| Wheel encoders | 2× (often 2 channels each) | Spin the wheel by hand, scope the line |
| Brushes + fan | 3× PWM or on/off | Same as drive motors |
| Cliff sensors | 3–4× IR emitter + phototransistor, analogue | Wave a hand under the sensor, watch the ADC pin |
| Bumper | 2× switches | Continuity while pressing the bumper |
| Wall / edge sensor | 1× IR, analogue | Side-facing; present a wall |
| Dock IR receivers | 2–3× demodulated outputs | §4 |
| Wheel-drop | 2× switches | Lift the robot |
| Dustbin present | 1× switch | Remove the bin |
| Battery / charge | Divider + current sense | Already documented in `docs/04` |
| UI | CLEAN button, LEDs/display, buzzer | Low priority, do last |

That's roughly **30 nets**. The 83 test points are there to help you; buzz from
each connector pin to the nearest TPs first, and only go to MCU pins when you
must. Photograph the board at high resolution and annotate as you go — you will
not remember which TP was which in a week.

With NRST held low you can also work the other way: drive a candidate MCU pin
from the ESP32 and see what moves. **Current-limit everything** (1 kΩ in series)
while you're guessing.

---

## 3. Architecture

**Not ESPHome.** ESPHome is declarative and its loop is not built for a hard
real-time control loop — you need a bumper to stop the wheels in milliseconds
whether or not Wi-Fi is sulking. Use PlatformIO + Arduino-ESP32 (or ESP-IDF) and
talk to HA over **MQTT**, which has a native `vacuum` platform supporting
start / stop / pause / return-to-base / fan speed / battery / state.

```
 core 1 ── control loop @100 Hz ── sensors -> FSM -> motors   (never blocks)
 core 0 ── Wi-Fi + MQTT + OTA                                 (may block)
           ^ commands land in a queue; the FSM reads it when it's ready
```

**Safety rules that are not negotiable:**

* Cliff and wheel-drop are evaluated every loop, before anything else, and can
  stop the motors from any state.
* A hardware watchdog kills the motors if the control loop stalls.
* Loss of Wi-Fi must never stop the robot from reacting to a cliff, and must
  never leave motors latched on.
* Stall detection on the brushes/fan (current or encoder) — a jammed brush motor
  will cook itself happily.

The skeleton in `firmware/` is laid out so the decision logic (`behaviour.cpp`)
has **no Arduino dependencies at all** — it is pure C++ that takes a `Sensors`
struct and returns an `Actuators` struct. That means you can compile and test it
on your laptop, which is where you want to be when you're debugging "why did it
drive off the step". `firmware/test/` does exactly that.

---

## 4. Docking — be realistic, this is the hard part

Everything else is tractable. Docking is where these projects stall.

The dock emits modulated IR, typically several beams: a left lobe, a right lobe,
and often a short-range centre beam plus an omnidirectional "keep away" field.
The robot's 2–3 IR receivers see different combinations depending on where it is,
and the firmware steers to balance them.

To replicate:

1. **Capture the dock's signal.** Point `esphome/ir-sniffer.yaml` at the dock
   from various angles and distances. You're looking for short repeating codes
   that *differ between the left and right halves* of the dock's field.
2. **Map the field.** Mark the floor in a grid and record which beams are visible
   where. This is tedious and it is the real work.
3. **Implement homing:** rotate until any beacon is seen → turn toward the
   stronger/centre → drive forward keeping it centred → stop when the charge
   contacts show voltage → verify current is flowing.
4. **Handle failure:** wander and retry. Budget for it taking several attempts.

**If docking defeats you**, the honest fallbacks are: dock manually, or keep the
NRST escape hatch and let the stock firmware own docking — though handing control
back mid-run is messy and I would not build on it.

Decide up front how much docking matters to you. If "it cleans on a schedule and
returns to charge by itself" is the whole point, docking *is* the project.

---

## 5. Suggested order

| Phase | Work | Reversible? |
|---|---|---|
| 0 | Confirm rails stay up with NRST held low; find the power latch if not | ✔ |
| 1 | Map all ~30 nets into `hardware/signal-map.md` | ✔ |
| 2 | ESP32 on the bench: spin one drive motor, read one cliff sensor | ✔ |
| 3 | Full HAL + FSM; robot drives, bounces, avoids cliffs. Wheels off the ground first. | ✔ |
| 4 | MQTT + HA entity; scheduling from HA | ✔ |
| 5 | Docking | ✔ |
| 6 | *Optional:* desolder the STM32 and free its pads | ✘ |

There is no reason to ever do phase 6. The STM32 held in reset costs you a few
µA and keeps your fallback alive.

---

## 6. Effort, honestly

Expect **40–100 hours**, most of it in phases 1 and 5. The algorithm is the easy
part; tracing nets and reverse-engineering the dock beacon is the slog.

The failure mode to avoid is a half-finished conversion that leaves you without a
working vacuum for a month. Phase 0–2 are cheap and tell you most of what you
need to know about whether the rest is worth it — **and because of the NRST
trick, you can stop at any phase and still have a working robot.**

---

## 7. Prior art worth reading

Nobody has published a V5-series conversion that I could find, but these are the
same problem shape:

* [LitterRobot3-ESP32](https://github.com/IanMurnane/LitterRobot3-ESP32) — full
  logic-board bypass that keeps the original motor and sensors. Closest match to
  the approach here.
* [LR2-redux](https://hackaday.io/project/206265-lr2-redux) — board replacement
  reusing the harness, DRV8871 driver, custom PCB, working.
* [esp32-vaccumrobo](https://github.com/nikhilalphonse/esp32-vaccumrobo) — ESP32
  vacuum conversion with PWM, safety loops and a TB6612.
* [OOMWOO](https://makerspet.com/blog/building-an-open-source-robot-vacuum-meet-oomwoo/)
  — open-source vacuum, ESP32 I/O board.

**[Valetudo](https://valetudo.cloud/) does not apply here.** It replaces the
cloud layer on robots that run Linux (Roborock, Dreame, some Xiaomi). The V55 Pro
has no SoC — it's an STM32 and nothing else. Don't go down that path.
