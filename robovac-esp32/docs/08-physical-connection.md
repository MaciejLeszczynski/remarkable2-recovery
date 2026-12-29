# 08 — How to physically connect the ESP32

The instinct is to solder ~30 wires onto the mainboard. Don't. **Almost
everything you need already passes through a connector**, and intercepting
there is faster, fully reversible, and survives a machine that rattles around
and falls off ledges.

---

## 1. The shape of it: intercept at the connectors

The board has ~15 JST-style connectors. The motors, the sensors, the button and
the dock contacts all reach the MCU *through* them. So:

```
   ┌──────────── mainboard (stays in place) ────────────┐
   │  battery management, charging, 3V3/5V rails,       │
   │  STM32F091 held in reset via NRST                  │
   └───┬──────────────────────┬─────────────────────────┘
       │ 3 or 4 soldered      │ every motor/sensor connector
       │ wires, total         │ UNPLUGGED from here
       ▼                      ▼
   NRST, 5V, GND,     ┌──────────────────────────┐
   charge detect      │ ESP32 carrier board      │
                      │ ESP32 + TB6612 + 3 FETs  │──▶ motors
                      │ + sensor bias resistors  │◀── sensors
                      └──────────────────────────┘
```

**What this buys you**

* **Three or four solder joints to the mainboard instead of thirty.**
* The mainboard keeps doing what it's good at — battery management, charge
  termination, dock contacts, the regulated rails. You do *not* want to
  reimplement Li-ion charging.
* Fully reversible: unplug your harness, plug the originals back in, release
  NRST, and the robot is stock.
* Every wire is identifiable at the *device* end. You can buzz the left drive
  motor's wires by turning the wheel, with no PCB tracing at all. This alone
  removes most of phase 1.

**The trade-off:** you supply the motor drivers and the sensor bias, because
you're no longer using the board's. That's one TB6612 and a handful of
resistors — see §4. It's less work than tracing 30 nets.

### When you still need the board's own signals

Three things don't appear on a connector in a useful form:

| Signal | Why | How |
|---|---|---|
| `NRST` | MCU pin | solder to pin 14 or a test point on that net |
| Power | you need 5 V or the battery | solder at the regulator output or battery pads |
| Charge detect | on the dock-contact net | solder, or opto across the contacts (`docs/04` §4) |

That's it. Everything else is a plug.

---

## 2. Identify the connectors

Measure the **pin pitch** with calipers — that's what names the family:

| Pitch | Family | Typical use here |
|---|---|---|
| 2.50 mm | JST XH | battery, motors |
| 2.00 mm | JST PH | motors, dock contacts |
| 1.50 mm | JST ZH | sensors |
| 1.25 mm | JST GH / Molex PicoBlade | sensors, button panel |
| 1.00 mm | JST SH | fine sensor harnesses |

Buy a mixed kit of housings + crimp contacts and a ratcheting crimper
(IWISS SN-01BM or SN-2549 — about €20). Pre-made pigtails are cheaper still if
the pitch and pin count match.

**Build pass-through pigtails, not splices.** Each one: a male plug into your
carrier board, a female socket that accepts the robot's original harness. You
can then take any device back to stock by moving one plug.

Label both ends with heatshrink and a marker as you make them. You will not
remember which 4-pin ZH was the front-left cliff sensor.

---

## 3. Soldering the few wires that do need it

In order of preference:

1. **Test points.** This board has TP1–TP83. They're bare tinned pads, large,
   and designed to be probed. Tin the pad, tin the wire, touch them together.
2. **Component pads.** The exposed end of a resistor or capacitor on the net.
3. **Connector pads**, board side.
4. **MCU pins.** 0.5 mm pitch on an LQFP100. Last resort.

Practical bits:

* **30 AWG Kynar wire-wrap wire** (0.25 mm) for signals. Solid core, thin
  insulation that resists the iron, holds its shape.
* **Liquid no-clean flux is not optional.** A flux pen makes the difference
  between a 3-second joint and a lifted pad.
* 0.4 mm chisel tip, ~330 °C, lead-free. Get in and out.
* **Strain-relieve every single joint** with a dab of hot glue or UV resin,
  about 5 mm along from the pad. This is a machine that vibrates and crashes
  into furniture; an unsupported 30 AWG wire on a test point will fatigue and
  rip the pad off. Do this at the time, not later.
* Pull the battery before soldering.

For NRST specifically: run that wire first and confirm it works before you wire
anything else. If the ESP32 and the STM32 ever drive the same pin at once,
something gets damaged.

---

## 4. What the carrier board carries

The V55 Pro's motors are small. Nothing here is exotic.

| Load | Direction | Part | Notes |
|---|---|---|---|
| 2× drive motors | bidirectional | **TB6612FNG** (dual, 1.2 A cont / 3.2 A peak) | one chip does both wheels |
| Fan | one way | logic-level N-FET (IRLZ44N, IRLB8721) + **SS34 flyback diode** | ~1–1.5 A |
| Main brush | one way* | same | *use a spare H-bridge channel if you want reverse-to-unjam |
| Side brush | one way | same, or a DRV8833 channel | ~0.2 A |

**Measure the stall current of each motor before you choose parts.** Clamp
meter, or a 1 Ω shunt and a scope. Stall is what blows drivers, not running
current.

### Sensor bias you now have to provide

The mainboard was conditioning these; your board must.

**Cliff sensors and optical encoders** (IR LED + phototransistor):

```
  3V3 ──[150 Ω]──▶|── GND            emitter LED
                 IR

  3V3 ──── collector
            [phototransistor]
           emitter ──┬── ADC pin
                     └──[22 kΩ]── GND
```

Drive the **emitter LED from a GPIO rather than straight to 3V3**. Then you can
read the ADC with the LED off, read it again with the LED on, and subtract.
That cancels ambient light — which matters, because direct sunlight across a
floor will otherwise blind a naive cliff sensor at exactly the moment you'd
least like it to.

**Switches** (bumper, wheel drop, dustbin): straight to a GPIO with
`INPUT_PULLUP`. No parts.

**Dock IR receivers**: 3-pin modules already — VCC/GND/OUT straight to a GPIO.

**Hall encoders** (if yours are hall rather than optical): 3-wire, direct to an
interrupt-capable GPIO.

---

## 5. Powering the ESP32

Tap the mainboard's **5 V rail** if it can spare ~300 mA peaks, and feed the
ESP32's `VIN`/`5V` pin. Otherwise take the battery through a buck
(`docs/04` §2) — the pack is 13.2–16.8 V, comfortable for an MP1584.

Do **not** run the ESP32 from the board's 3.3 V LDO. Wi-Fi TX bursts will brown
out whatever else is on it.

**One ground, star-connected.** Run a single decent ground wire (26 AWG or
better) from the mainboard's ground to your carrier board's ground pour, and
hang everything off that. Motor return currents through a thin shared signal
ground will inject noise into your ADC readings and make cliff sensors twitchy.

Put **470 µF electrolytic + 100 nF ceramic** right at the carrier board's
supply pins.

---

## 6. Mechanical

* Build the carrier on **protoboard with the ESP32 on female headers**, so you
  can swap the module without desoldering. You will kill at least one.
* Mount it in the dustbin-side void or above the battery bay. Standoffs and a
  screw if there's a boss; otherwise hot glue on all four corners.
* Keep the ESP32's antenna end away from the chassis metal and the motors.
* **Do not hard-wire across the top shell.** Put a connector in the harness so
  the shell can come off without desoldering — you'll be opening this thing
  dozens of times.
* Route signal wires away from motor wires. Where they must cross, cross at 90°.

---

## 7. Bring-up order

Do these in order. Each one is cheap and tells you whether the next is worth it.

1. **NRST only.** Nothing else connected. Hold it low, press CLEAN, confirm the
   3.3 V rail stays up (`docs/07` §1 — the power-latch check).
2. **Power + ground.** ESP32 boots and stays on the network while the robot sits
   there in reset.
3. **One drive motor.** Wheels off the ground, on a box. Forward, reverse, stop.
4. **One cliff sensor.** Log the ADC over your lightest floor and your darkest
   rug. Set the threshold with real margin.
5. Everything else, one device at a time, testing after each.
6. Only then let it touch the floor — and keep it away from stairs until the
   cliff sensors have been wrong zero times in an hour.
