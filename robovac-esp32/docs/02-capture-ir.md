# 02 — Capture the IR command set

Goal: a table of raw IR codes, one per remote button, that the ESP32 can replay.

## If you have the original remote

1. Breadboard an ESP32 with a **TSOP38238** (or TSOP4838) IR receiver:
   `VS→3V3`, `GND→GND`, `OUT→GPIO5`. Add 100 nF across VS/GND and a 100 Ω in
   series with VS if the supply is noisy.
2. Flash `esphome/ir-sniffer.yaml`.
3. Open the ESPHome log stream:
   ```bash
   esphome logs esphome/ir-sniffer.yaml
   ```
4. Press each remote button **one at a time**, holding the remote ~20 cm from
   the receiver. For each press ESPHome prints every protocol it managed to
   decode, e.g.:
   ```
   [remote.nec:070]: Received NEC: address=0x00FF, command=0x8877
   [remote.raw:041]: Received Raw: 9000, -4500, 560, -560, ...
   ```
5. Record them in `hardware/ir-codes.md` (template provided).

**Prefer a decoded protocol over raw** if one appears (NEC, NECx, Samsung, RC5,
JVC, Pioneer…). Decoded codes are shorter, retransmit more reliably, and survive
small timing differences. Fall back to `raw` only if nothing decodes.

Notes:

* Many remotes send a **repeat frame** when held. Capture a short tap, not a hold.
* Some vacuum remotes use a **non-38 kHz carrier** (36 or 40 kHz). If the TSOP38238
  sees nothing at all but the remote's LED does flash (check with a phone camera —
  most phone sensors see IR), try a TSOP4836 / TSOP4840.
* Direction buttons usually auto-repeat. For HA you mostly want
  `clean / stop / dock / spot / max / schedule`, not the joystick.

## If you do **not** have the remote

Three options, best first:

1. **Buy one.** Search the model number on the vacuum's underside plus
   "remote"/"fernbedienung". Universal robot-vacuum remotes for the common
   ODM platforms are €5–10. This is by far the cheapest route back to IR control.
2. **Pull the codes out of the firmware** — only possible if the SWD dump in
   `01-identify-j10.md` actually worked. Look for a table of 16/32-bit constants
   compared against a decoded value inside the EXTI/timer-capture ISR.
3. **Give up on IR and do keypad injection instead** — see
   `03-keypad-injection.md`. This is the realistic fallback.

Do **not** try to brute-force the code space. Even restricted to NEC that's 2^32
frames; you'd be transmitting for years.

## Verify before you install anything

Put the ESP32 on the bench with just an IR LED (220 Ω from a GPIO, cathode to
GND — at point-blank range a driver transistor is unnecessary), flash
`esphome/robovac.yaml`, aim the LED at the robot from ~10 cm, and press the HA
buttons. Every command must work **before** the ESP32 goes inside the shell.
