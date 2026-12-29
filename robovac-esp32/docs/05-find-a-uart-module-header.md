# 05 — Look for a Wi-Fi-module header first (the jackpot)

**Still worth 30 minutes**, but with the machine now identified as an
**ILIFE V55 Pro**, expectations should be lower than when this was written.

ILIFE's published spec for the V55 Pro lists mechanical buttons and an LED
display and makes no mention of Wi-Fi or an app, and ILIFE's app-controlled
models (A7, A9s, V8s Plus) are different platforms. So a populated module
header is unlikely.

Do it anyway, because: it costs half an hour, the STM32F091VCT6 has **up to
8 USARTs** (so spare ports are plentiful), and the payoff if it hits is
everything. Just don't be disappointed — plan on `06-wired-ir-injection.md`.

## Why it was worth checking

This board is a 2019 Chinese ODM design with ~15 connectors and a
~100-pin MCU. Platforms like that are usually built once and sold in both a
"dumb" and a "smart" SKU. The smart SKU gets a **Tuya Wi-Fi module**
(TYWE1S / WBR3 / similar) on a small header; the dumb SKU ships the identical
board with that header unpopulated. The MCU firmware is often the *same binary*
in both cases — it will happily talk to a module that shows up.

If that's what you have, an ESP32 running ESPHome's `tuya` component **is** that
module. ESPHome implements the module side of the protocol natively and
auto-discovers the datapoints. People have already done this on Tuya-based
vacuums (Eufy RoboVac 30C, Tzumi Ionvac).

## What to look for

A **4-pin** (sometimes 5- or 6-pin) connector or unpopulated footprint carrying
roughly: `3V3` (or 5V), `GND`, `TX`, `RX`. Clues:

* It's unpopulated, or has a connector with nothing plugged in.
* It sits near the board edge or near the 3.3 V regulator, not near the motors.
* Silkscreen names like `WIFI`, `WF`, `MOD`, `J?`, `UART`, `CN?`.
* The two signal pins route back to the MCU. On the STM32F091V (LQFP100) the
  likely landing spots are **USART1 (PA9 = pin 68, PA10 = pin 69)**,
  USART2 (PA2 = 25, PA3 = 26) or USART3 (PB10 = 47, PB11 = 48). The F091 has
  up to 8 USARTs, though, so don't treat that list as exhaustive — buzz the
  pins rather than assume. See the provenance note in `01-identify-j10.md`
  before trusting the numbers.

Candidates on your board include J10 itself, and any of the small unused JSTs.
Check *every* 3–6 pin connector that isn't obviously a motor or sensor.

## Step 1 — identify power and ground on the candidate

Meter it with the robot powered: one pin at 3.3 V (or 5 V), one at 0 Ω to
ground, and two pins sitting near 3.3 V (an idle UART TX idles high; RX floats
or is weakly pulled).

## Step 2 — listen

3.3 V USB-TTL adapter. `GND↔GND`, adapter **RX only** to the suspected MCU TX.
Leave the adapter's VCC and TX disconnected for now — listen-only, you cannot
break anything.

```bash
python3 -I tools/serial_probe.py --port /dev/ttyUSB0 --listen
```

That sweeps 9600 / 115200 / 57600 / 38400 / 19200 / 9600 and dumps whatever it
sees as hex + ASCII. Power-cycle the robot while it runs.

## Step 3 — poke it (this is the decisive test)

A Tuya MCU usually stays quiet until a module says hello, so listening alone can
produce nothing on a perfectly good port. So pretend to be the module:

```bash
python3 -I tools/serial_probe.py --port /dev/ttyUSB0 --tuya
```

This now also connects the adapter's **TX** to the MCU's RX, and sends the
module-side heartbeat:

```
55 AA 00 00 00 00 FF      header, ver 0x00, cmd 0x00 (heartbeat), len 0, checksum
```

Checksum is simply the sum of every preceding byte, mod 256.

A Tuya MCU answers with a version-0x03 frame — the documented reply after a
restart is:

```
55 AA 03 00 00 01 00 03
```

**If you get any `55 AA …` frame back, you have won.** The script then
automatically sends:

* `55 AA 00 01 00 00 00` — product info query. Returns an ASCII string with the
  Tuya product key and firmware version, which tells you exactly what the device
  is.
* `55 AA 00 08 00 00 07` — query all datapoints.

## Step 4 — if it answers, go to ESPHome

Flash `esphome/tuya-bridge.yaml`. On first boot the `tuya` component logs every
datapoint it discovers, like:

```
[tuya:037]: Datapoint 3: enum (value: 0)
[tuya:032]: Datapoint 6: int value (value: 87)
```

Map them by experiment: press the vacuum's buttons and watch which datapoint
changes. Battery is usually an int 0–100 (datapoint 6 or 104 on the vacuums
people have already documented). Then expose each one as a `switch` / `select` /
`sensor` in the YAML and wrap it in the HA template vacuum.

Wire the ESP32 to the header: `GND↔GND`, ESP32 `RX ← MCU TX`, ESP32 `TX → MCU RX`.
Power the ESP32 from the header's 3V3 **only if** it can supply ~300 mA peaks —
a header meant for a TYWE1S can, since that's an ESP8266; a 5 V pin feeding the
ESP32's VIN is safer still.

> If the header is 5 V logic (rare for these modules, but check), put a divider
> or level shifter on the MCU→ESP32 line. The ESP32 is not 5 V tolerant.

## If there is no such header

Fall back, in this order:

1. `06-wired-ir-injection.md` — solder onto the IR receiver's signal line.
   Wired, reliable, uses the vendor's own protocol. Needs the remote's codes.
2. `03-keypad-injection.md` — emulate button presses. No remote needed, but no
   telemetry at all.
