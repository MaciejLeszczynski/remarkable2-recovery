# Robot vacuum → ESP32 → Home Assistant

Reverse-engineering notes and firmware for putting an ESP32 inside a robot vacuum
whose mainboard has no radio, only an IR receiver.

## 1. What the photos tell us about the board

| Item | Observation |
|---|---|
| Board ID (bottom silkscreen) | `101-0020-1011  REV.01-01` |
| Second number | `802-1101-9050` |
| Serial / date code | `H190831115339`, week code `193` → built **2019-08-31** |
| Main MCU | ~100-pin LQFP, **25 pins per side** → LQFP100, 14×14 mm. Laser mark washed out by flash glare. Consistent with **STM32F103Vx / GD32F103Vx** class. |
| Clock | Small SMD crystal labelled **X1** directly above the MCU → HSE, almost certainly 8 MHz |
| Debug header | **J10**, bottom side, 4 pins, 2.54 mm, **unpopulated**, **square pad = pin 1**, all four pins routed |
| Test points | TP1…TP83 ringing the whole board — factory ICT fixture; very useful for probing |
| Other | Buzzer, 3 buck converters, ~15 JST connectors (motors, brushes, bumper, cliff sensors, battery, dock contacts, keypad), one 7-way harness fitted |

### What J10 almost certainly is

A 4-pin header next to an ST MCU is one of exactly two things:

* **SWD** — `3V3 / SWDIO / SWCLK / GND` (most likely)
* **UART** — `VCC / TX / RX / GND`

A factory UART-bootloader header would normally need 5 pins (it also has to carry
BOOT0), which makes **SWD the stronger bet**. `docs/01-identify-j10.md` has a
15-minute procedure that settles it with nothing but a multimeter.

**This matters less than you'd think** — see the next section.

## 2. The strategy decision (read this before you solder anything)

The instinct is "it's an STM32, J10 is serial, I'll talk its protocol." That path
is a trap for this class of board:

* If J10 is **SWD**, it is a debug port, not a control port. You cannot send it
  commands. You could try to dump the firmware and reverse it — but these boards
  almost always ship with **RDP level 1** set, which makes flash unreadable, and
  the only way to clear RDP is a **mass erase that destroys the firmware you have
  no copy of**. That bricks the vacuum permanently. (Try the dump, by all means.
  Just never, ever write to the option bytes.)
* If J10 **is** a UART, it is probably a one-way debug log, not a command channel.
  Even if it is bidirectional, you'd be reverse-engineering an undocumented binary
  protocol with no ground truth.

Meanwhile the robot already has a **fully documented, fully functional remote
control interface that the manufacturer built and tested: its IR receiver.**
Every command the user can issue — start, stop, dock, spot, direction, mode,
schedule — is already reachable through it.

So the architecture here is:

```
          ┌──────────────── inside the robot ───────────────┐
          │                                                 │
 HA ⇄ WiFi ⇄ ESP32 ──IR LED (3 mm away)──▶ robot's IR receiver   ← commands
          │      ├── ADC + divider ──────── battery pack +       ← battery %
          │      ├── opto/divider ───────── dock charge contacts ← docked/charging
          │      ├── opto ───────────────── fan or brush motor   ← actually cleaning?
          │      └── (optional) UART RX ─── J10, if it's serial  ← bonus telemetry
          └─────────────────────────────────────────────────┘
```

**Commands go over IR** (zero risk, non-destructive, uses the vendor's own
protocol). **State comes from physical measurement** (battery voltage, charge
current, motor activity) rather than from a protocol you'd have to reverse.
Together that is a complete, genuinely useful HA vacuum entity, and nothing in it
depends on cracking the firmware.

The ESP32 goes **inside** the robot, not next to the dock, so it works wherever
the robot is — a dock-side IR blaster can only talk to it when it's already home.

### If you do not have the original IR remote

Then IR transmit has nothing to replay and you fall back to **keypad injection**:
emulate the physical button presses with a MOSFET or optocoupler per button.
`docs/03-keypad-injection.md` covers it, including the trap where the buttons are
an **ADC resistor ladder on a single MCU pin** rather than discrete GPIOs — very
common on cheap boards, and it changes the circuit completely.

## 3. Build order

| Step | Doc | Outcome |
|---|---|---|
| 1 | `docs/01-identify-j10.md` | Know what J10 is. Optionally dump firmware. |
| 2 | `docs/02-capture-ir.md` + `esphome/ir-sniffer.yaml` | Every remote button's IR code, on your bench |
| 3 | `docs/04-power-and-wiring.md` | Where to tap power, battery sense, dock sense |
| 4 | `esphome/robovac.yaml` | Flash the ESP32, entities appear in HA |
| 5 | `homeassistant/template-vacuum.yaml` | One proper `vacuum.*` entity with start/stop/dock/battery |

## 4. Bill of materials

| Part | Notes |
|---|---|
| ESP32 dev board (ESP32-WROOM-32 / -C3 / -S3) | Any; C3 mini is small enough to hide easily |
| 940 nm IR LED | 3 mm or 5 mm. **940 nm**, not 850 nm |
| 220 Ω resistor | Series with the IR LED — see note in `04-power-and-wiring.md` |
| TSOP38238 (or TSOP4838) | 38 kHz IR receiver, **bench only**, for capturing the remote |
| 100 kΩ + 20 kΩ 1% resistors | Battery voltage divider |
| ADS1115 breakout *(recommended)* | The ESP32's own ADC is noisy and non-linear |
| PC817 optocoupler ×1–2 | Dock-charging and motor-running detection |
| MP1584 / LM2596 buck *(only if tapping the raw pack)* | 14.4 V → 5 V |
| 470 µF + 100 nF | Decoupling at the ESP32, next to the motors |
| ST-Link V2 clone | ~€3, for step 1 |
| Logic analyser (8-ch clone) | ~€8, optional but makes step 1 trivial |

## 5. Hard rules

* **Never** write to the STM32 option bytes, never `mass_erase`, never "unlock"
  RDP. You have no firmware backup and no way to get one.
* Pull the battery before soldering to the board.
* Do not power the ESP32 from the MCU's own 3.3 V regulator — Wi-Fi TX draws
  ~300 mA in bursts and will brown out the vacuum's MCU mid-clean.
* Do not hang a permanently-on ESP32 off the raw pack without a low-voltage
  cutoff; see `docs/04-power-and-wiring.md` §3. Over-discharging the Li-ion pack
  kills it, and that's a more expensive mistake than the ESP32.
