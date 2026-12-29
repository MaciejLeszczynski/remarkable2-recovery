# Robot vacuum → ESP32 → Home Assistant

Reverse-engineering notes and firmware for putting an ESP32 inside a robot
vacuum whose mainboard has no radio, only an IR receiver.

**Approach: wired taps onto the mainboard.** No optical IR blaster.

## 1. What the photos tell us about the board

| Item | Observation |
|---|---|
| Board ID (bottom silkscreen) | `101-0020-1011  REV.01-01` |
| Second number | `802-1101-9050` |
| Serial / date code | `H190831115339`, week code `193` → built **2019-08-31** |
| Main MCU | ~100-pin LQFP, **25 pins per side** → LQFP100, 14×14 mm. Laser mark washed out by flash glare. Consistent with **STM32F103Vx / GD32F103Vx** class. |
| Clock | SMD crystal **X1** directly above the MCU → HSE, almost certainly 8 MHz |
| Debug header | **J10**, bottom side, 4 pins, 2.54 mm, **unpopulated**, **square pad = pin 1**, all four pins routed |
| Test points | TP1…TP83 ringing the whole board — factory ICT fixture, and your friend: solder to these, not to 0.5 mm MCU pins |
| Other | Buzzer, 3 buck converters, ~15 JST connectors, one 7-way harness fitted |

## 2. The thing to understand before picking where to solder

Soldering to the MCU does not, by itself, create a control channel. **The
firmware only listens where it was programmed to listen.** You cannot add an
interface to a chip you can't reflash. What soldering buys you is reaching the
interfaces that already exist *electrically* rather than optically — which is
strictly better, but it's still those interfaces.

So the question isn't "where do I solder", it's "which existing interface do I
hijack". There are four, in descending order of payoff:

| # | Interface | Gives you | Cost |
|---|---|---|---|
| **A** | **Wi-Fi-module header** (Tuya or similar UART) | **Full two-way control + all telemetry** | 3 wires, zero reversing — *if it exists* |
| **B** | IR receiver's output line | Every remote command, wired | Needs the remote's codes; one-way |
| **C** | Keypad lines | Start/stop/dock | No remote needed; no telemetry at all |
| **D** | J10 (SWD) | Firmware knowledge, maybe | Not a control channel. See below. |

### Why J10 is almost certainly not the answer

Four pins beside an ST part is either `3V3/SWDIO/SWCLK/GND` or `VCC/TX/RX/GND`.
A factory UART-bootloader header needs five pins (it also carries BOOT0), so
**SWD is the stronger bet** — and SWD is a *debug* port. You can't send it
commands. You could dump the firmware and reverse it, except these boards almost
always ship with **RDP level 1**, which makes flash unreadable, and the only way
to clear RDP is a mass erase that destroys the firmware you have no copy of.

Still spend 15 minutes on it (`docs/01`) — if it turns out to be a *UART*, it
might be interface A in disguise, and that's worth knowing.

### Start with A. Seriously.

This is a 2019 Chinese ODM board with ~15 connectors. Platforms like that are
built once and sold as both a "dumb" and a "smart" SKU, where the smart one gets
a Tuya Wi-Fi module on a 4-pin header and the dumb one ships the identical board
with that header unpopulated — often running the same firmware binary, which
will happily talk to a module that appears.

If that's your board, ESPHome's `tuya` component **is** that module. It speaks
the protocol natively and auto-discovers the datapoints. Three wires, full
control, full telemetry, nothing reversed. People have already done this on
Tuya-based vacuums (Eufy RoboVac 30C, Tzumi Ionvac).

`tools/serial_probe.py --tuya` settles it in 30 minutes. The probe frames are
verified against the documented protocol:

```
send  55 AA 00 00 00 00 FF     module heartbeat
reply 55 AA 03 00 00 01 00 03  MCU heartbeat response  ->  you've won
```

## 3. Build order

| Step | Doc | Outcome |
|---|---|---|
| 1 | `docs/05-find-a-uart-module-header.md` + `tools/serial_probe.py` | **Is there a Tuya/UART module header?** |
| 1a | *if yes* → `esphome/tuya-bridge.yaml` | Done. Full control + telemetry. Stop here. |
| 2 | `docs/01-identify-j10.md` | What J10 is; optional firmware dump |
| 3 | `docs/02-capture-ir.md` + `esphome/ir-sniffer.yaml` | Every remote button's code |
| 4 | `docs/06-wired-ir-injection.md` | Solder onto the IR receiver's output line |
| 5 | `docs/04-power-and-wiring.md` | Power tap, battery sense, dock sense |
| 6 | `esphome/robovac.yaml` | Flash; entities appear in HA |
| 7 | `homeassistant/template-vacuum.yaml` | One proper `vacuum.*` entity |

`docs/03-keypad-injection.md` is the fallback for step 3 if you don't have the
remote.

## 4. Bill of materials

| Part | For | Notes |
|---|---|---|
| ESP32 dev board | all paths | C3 mini is small enough to hide easily |
| 3.3 V USB-TTL adapter | A, D | For probing. **Don't connect its VCC.** |
| BSS138 / 2N7002 N-FET | B | Pulls the IR line low; never drives it high |
| 100 Ω + 100 kΩ | B | Gate series + gate-source hold-off |
| 330 Ω | B | Only if the IR receiver turns out to be push-pull |
| TSOP38238 | B | Bench only, to capture the remote |
| 100 kΩ + 20 kΩ 1% | telemetry | Battery divider |
| ADS1115 breakout | telemetry | The ESP32's own ADC is noisy and non-linear |
| PC817 ×2 | telemetry | Dock-charging and motor-running detection |
| 470 µF + 100 nF | all | Decoupling at the ESP32, next to brushed motors |
| ST-Link V2 clone | D | ~€3 |
| 8-ch logic analyser | A, B, D | ~€8, makes all of this far quicker |

## 5. Hard rules

* **Never** write the STM32 option bytes, never `mass_erase`, never "unlock"
  RDP. You have no firmware backup and no way to get one.
* Pull the battery before soldering.
* Don't power the ESP32 from the MCU's own 3.3 V LDO — Wi-Fi TX draws ~300 mA
  in bursts and will brown out the vacuum mid-clean.
* The ESP32 is **not 5 V tolerant**. Check every line's logic level before you
  connect it.
* Don't hang a permanently-on ESP32 off the raw pack without a low-voltage
  cutoff (`docs/04` §3). Over-discharging the pack is a more expensive mistake
  than killing the ESP32.
* On the IR line, only ever pull **down** (open-drain / N-FET). Two push-pull
  drivers on one net will cook one of them.

## 6. Sources

* [ESPHome `tuya` component](https://esphome.io/components/tuya.html) — the
  module-side implementation and datapoint discovery
* [Generic Tuya smart vacuum ESPHome configs (Eufy, Ionvac)](https://community.home-assistant.io/t/generic-tuya-smart-vacuum-eufy-ionvac-esphome-config/1010602)
  — community datapoint maps; unverified, check against your own device
* [Tuya MCU standard serial protocol](https://support.tuya.com/en/help/_detail/K9hrvpvxmxhek)
  — frame format and the documented heartbeat exchange
* [Tasmota TuyaMCU notes](https://tasmota.github.io/docs/TuyaMCU) — independent
  write-up of the same protocol
* [TuyaMCU serial sniffer gist](https://gist.github.com/enkiusz/2359d46a6c54e05118d05ff67cff5ccf)
  — frame parsing reference
* [HA Template Vacuum](https://www.home-assistant.io/integrations/vacuum.template/)
