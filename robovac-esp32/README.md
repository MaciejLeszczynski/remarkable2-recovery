# ILIFE V55 Pro → ESP32 → Home Assistant

Reverse-engineering notes and firmware for putting an ESP32 inside an
**ILIFE V55 Pro** robot vacuum, which has no radio — only an IR receiver.

**Approach: wired taps onto the mainboard.** No optical IR blaster.

| Machine | ILIFE V55 Pro |
|---|---|
| Battery | 14.4–14.8 V Li-ion, 2600 mAh → **4S** (16.8 V full, ~13.2 V empty) |
| Controls | Mechanical buttons + LED display, IR remote. **No Wi-Fi, no app.** |
| Runtime | ~120 min, 4–5 h recharge |

## 1. What the photos tell us about the board

| Item | Observation |
|---|---|
| Board ID (bottom silkscreen) | `101-0020-1011  REV.01-01` |
| Second number | `802-1101-9050` |
| Serial / date code | `H190831115339`, week code `193` → built **2019-08-31** |
| Main MCU | **STM32F091VCT6** — LQFP100, Cortex-**M0** @48 MHz, 256 KB flash, 32 KB SRAM, no USB, up to **8 USARTs** |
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
| **B** | **IR receiver's output line** | **Every remote command, wired** | Needs the remote's codes; one-way |
| **A** | Wi-Fi-module header (Tuya UART) | Full two-way control + all telemetry | 3 wires, zero reversing — *but probably not present, see below* |
| **C** | Keypad lines | Start/stop/dock | No remote needed; no telemetry at all |
| **D** | J10 (SWD) | Firmware knowledge, maybe | Not a control channel. See below. |
| **E** | **Replace the firmware entirely** | The whole robot, no faking anything | 40–100 h. `docs/07`. Reversible — see there. |

### Why J10 is almost certainly not the answer

Four pins beside an ST part is either `3V3/SWDIO/SWCLK/GND` or `VCC/TX/RX/GND`.
A factory UART-bootloader header needs five pins (it also carries BOOT0), so
**SWD is the stronger bet** — and SWD is a *debug* port. You can't send it
commands. You could dump the firmware and reverse it, except these boards almost
always ship with **RDP level 1**, which makes flash unreadable, and the only way
to clear RDP is a mass erase that destroys the firmware you have no copy of.

Still spend 15 minutes on it (`docs/01`) — if it turns out to be a *UART*, it
might be interface A in disguise, and that's worth knowing. The F091 also has an
on-chip **UART bootloader** reachable via BOOT0, which is a second route to a
firmware dump if SWD is awkward. Same RDP rule applies.

### A is a cheap lottery ticket, not the plan

ILIFE's own spec for the V55 Pro lists mechanical buttons and an LED display and
says nothing about Wi-Fi or an app; ILIFE's app-controlled models (A7, A9s,
V8s Plus) are different platforms. So a Tuya/Wi-Fi module header is **unlikely**
to be on this board.

Spend the 30 minutes anyway — the F091 has up to 8 USARTs so spare ports are
plentiful, the probe is non-destructive, and the payoff if it hits is
everything. `tools/serial_probe.py --tuya`; the frames are verified against the
documented protocol:

```
send  55 AA 00 00 00 00 FF     module heartbeat
reply 55 AA 03 00 00 01 00 03  MCU heartbeat response  ->  you've won
```

Then plan on B regardless.

## 3. Build order

| Step | Doc | Outcome |
|---|---|---|
| 0 | **Find the IR remote.** If it's lost, order a V5-series replacement now | Everything downstream needs its codes |
| 1 | `docs/05-find-a-uart-module-header.md` + `tools/serial_probe.py` | 30-min lottery ticket: is there a Tuya/UART header? |
| 1a | *if yes* → `esphome/tuya-bridge.yaml` | Done. Full control + telemetry. Stop here. |
| 2 | `docs/01-identify-j10.md` | What J10 is; optional firmware dump |
| 3 | `docs/02-capture-ir.md` + `esphome/ir-sniffer.yaml` | Every remote button's code |
| 4 | `docs/06-wired-ir-injection.md` | Solder onto the IR receiver's output line |
| 5 | `docs/04-power-and-wiring.md` | Power tap, battery sense, dock sense |
| 6 | `esphome/robovac.yaml` | Flash; entities appear in HA |
| 7 | `homeassistant/template-vacuum.yaml` | One proper `vacuum.*` entity |

**Wiring technique for any of these: `docs/08-physical-connection.md`.**

`docs/03-keypad-injection.md` needs no remote at all, and is what
`esphome/robovac.yaml` currently implements.

### Or skip all of that: `docs/07-firmware-replacement.md`

Hold the STM32 in reset and let an ESP32 run the robot outright. Bigger job
(40–100 h, mostly tracing nets and reverse-engineering the dock beacon) but it
ends with a real `vacuum` entity and no command channel to fake. Crucially it's
**reversible at every stage** — release NRST and the stock firmware is back,
untouched. Skeleton firmware with tested decision logic is in `firmware/`.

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
  RDP. You have no firmware backup and no way to get one — and ILIFE will not
  sell you one.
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
* [ILIFE V55 Pro official spec](https://iliferobot.com/products/V55Pro) — 14.4–14.8 V
  Li-ion, 2600 mAh, mechanical buttons + LED display
* [ILIFE/ZACO V5S / V5s Pro / V5x replacement IR remote](https://www.amazon.de/Fernbedienung-f%C3%BCr-ILIFE-ZACO-V5S/dp/B08KW7RL7S)
* STM32F091V LQFP100 pin numbers: KiCad 7 `MCU_ST_STM32F0.kicad_sym`
  (`apt-get download kicad-symbols`). ST's DS10188 is on `st.com`, which this
  session's network policy blocks — see the caveat in `docs/01`.
