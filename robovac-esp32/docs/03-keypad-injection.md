# 03 — Keypad injection (fallback when there's no remote)

Instead of IR, electrically emulate the physical button presses on the robot's
top panel.

## First: work out which kind of keypad it is

Unplug the keypad's FFC/JST from the mainboard and count the wires, then meter
the keypad itself with the board unpowered:

### Type A — discrete buttons to ground
Each button shorts its own signal line to GND. Meter reads open → ~0 Ω per
button on its own pin. Wire count ≈ buttons + 1.

**Circuit, one per button:**

```
  mainboard button pin ────┬──── (original button, leave it connected)
                           │
                         D │
   ESP32 GPIO ──1 kΩ──G─[ BSS138 / 2N7002 ]
                         S │
                           └──── GND  (shared with mainboard GND)
```

Drive the GPIO high for ~150 ms to "press". A logic-level N-channel MOSFET is
fine; an optocoupler (PC817, 1 kΩ on the LED side) is better if you want
galvanic isolation and don't want to share grounds.

### Type B — ADC resistor ladder (very common, check for this!)
**One** signal wire plus GND and VCC, and the buttons give different voltages on
that single pin. Meter each button: you'll see distinct resistances
(e.g. 0 Ω, 1 k, 2.2 k, 4.7 k, 10 k).

A simple FET-to-ground will register as "the first button" for every key. You
need to reproduce each voltage:

```
  signal pin ──┬── R_button1 ──[FET1]── GND
               ├── R_button2 ──[FET2]── GND
               └── R_button3 ──[FET3]── GND
```

Measure the real resistance of each original button path and copy it (1 % parts).
Or use an MCP4131 digital pot between the signal pin and GND — one SPI device
covers every button, which is neater if there are more than three.

### Type C — matrix
Row/column scanning. Rare on a 3-button vacuum panel, common on anything with
6+. You must sense the scan and drive the column in the right window — this is
genuinely hard with an ESP32 and is the one case where it's worth reconsidering
the "buy a remote" option.

## Where to tap

Tap on the **mainboard side** of the keypad connector, not inside the panel:
the connector pads and nearby test points are much easier to solder to and you
don't have to route wires through the hinge.

## What you lose

Keypad injection gives you commands only — no feedback at all. Pair it with the
physical-sensing telemetry in `04-power-and-wiring.md`, otherwise HA has no idea
whether the robot is cleaning, stuck, or flat.
