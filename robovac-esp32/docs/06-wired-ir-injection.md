# 06 — Wired IR injection (solder onto the IR receiver's signal line)

Rather than shining an LED at the IR receiver, drive its **output line**
electrically. Same vendor protocol, same firmware path, but no optics, no
alignment, ~0 mA idle, and the original remote keeps working.

This is the best wired option **if** no Wi-Fi-module header exists (`05`) and
**if** you have the remote's codes (`02`).

## The key insight: the line carries the demodulated envelope

The IR receiver (TSOP38238 / VS1838B / similar) does the 38 kHz demodulation
internally. Its output is just the **envelope**: idle high, low during each IR
mark. That is exactly what `ir-sniffer.yaml` records as a raw timing array —
so a raw capture replayed on the wire is a bit-for-bit reproduction of what the
MCU saw from the real remote.

**This is why wired mode must not transmit a carrier.** If you leave the 38 kHz
on, the MCU sees a burst of ~38 000 edges per second where it expected one
steady level, and the decode fails. In ESPHome that means:

* use `remote_transmitter.transmit_raw` with **`carrier_frequency: 0Hz`**
* the protocol helpers (`transmit_nec`, `transmit_samsung`, …) **cannot** be used
  here — they hard-code 38 kHz in their encoders with no YAML override

So capture raw (`dump: all` prints raw alongside any decode) and keep the raw
arrays. Record the decoded NEC values too; they're useful documentation and let
you fall back to an optical LED later.

## The circuit

The receiver's output is almost always **open-collector with a weak internal
pull-up** (~30 kΩ on a TSOP382x). Two open-drain drivers on one net is a
wired-AND: safe, no contention. So an N-FET that only ever pulls the line *down*
is all you need.

```
                      ┌─────────────── MCU IR input pin
                      │
  IR receiver OUT ────┤
    (internal 30k     │
     pull-up to VS)   ├──── drain
                      │   ┌────────┐
                      │   │ BSS138 │   gate ◄──[100 Ω]── ESP32 GPIO4
                      │   │ 2N7002 │   gate ──[100 kΩ]── GND  (hold-off)
                      │   └────────┘
                      └──── source ──── GND  (common with mainboard GND)
```

* GPIO **high** → FET on → line **low** → that is an IR "mark".
* GPIO low → FET off → line released → receiver/pull-up decides.
* Polarity: raw timings are `+mark, -space`; the FET already inverts, so the
  ESPHome pin is **not** `inverted`.

### Check the receiver isn't push-pull first

Rare, but it would fight the FET. With the robot idle, measure the line (should
be ~3.3 V), then hang a **1 kΩ to GND** on it and measure again:

| Result | Output stage | Action |
|---|---|---|
| Drops to ~0.1 V, ~0.1 mA flows | Open-collector | Wire it as above |
| Stays at 2–3 V, several mA flows | Push-pull | Add a series resistor, below |

**Push-pull fix:** cut the track between the receiver's OUT and the MCU, bridge
the cut with a **330 Ω**, and connect the FET's drain on the **MCU side** of the
resistor. The remote still works through the 330 Ω (the MCU pin is high-Z), and
when the FET pulls low it only sources ~10 mA through the receiver — harmless.

## Where to actually solder

In descending order of ease:

1. **The IR receiver's connector on the mainboard.** The receiver is usually a
   3-wire daughterboard (VS / GND / OUT). Those connector pads are large and
   easy. Buzz the three pins to work out which is OUT (the one that is neither
   3.3 V nor ground, and that twitches when you press the remote).
2. **A test point.** This board has TP1–TP83. One of them is very likely on the
   IR net — buzz from the receiver's OUT pin to the nearby test points.
3. **The MCU pin itself.** 0.5 mm pitch on an LQFP100. Doable with flux, a fine
   tip and 0.1 mm wire, but there is no reason to go here when 1 and 2 exist.

Find the MCU end by buzzing the receiver's OUT to the MCU pins; on an
STM32F103Vx it'll land on a timer-capture or EXTI-capable pin.

## Verifying before you trust it

With the robot powered and a logic analyser (or the sniffer ESP32 reading the
same net), send a command from HA and confirm:

* the envelope on the wire matches the envelope captured from the real remote
* the robot reacts
* the **physical remote still works** afterwards (proves you haven't clamped the
  line or damaged the receiver)

## What this does and doesn't give you

Commands: everything the remote can do. Telemetry: **nothing** — the IR path is
one-way by design. Pair it with the physical sensing in `04-power-and-wiring.md`
(battery divider, dock contacts, motor activity) so HA has a real state to show.
