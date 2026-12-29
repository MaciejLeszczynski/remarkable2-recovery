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

1. **Buy one.** Replacement IR remotes for the ILIFE/ZACO V5S / V5s Pro / V5x
   family are sold on Amazon and eBay for roughly €10. The V5-series remotes
   are widely cross-listed, but **confirm V55 Pro compatibility with the seller
   before buying** — ILIFE's model naming is a swamp and I could not verify the
   codeset is shared. This is by far the cheapest route back to IR control.
2. **Pull the codes out of the firmware** — only possible if the SWD dump in
   `01-identify-j10.md` actually worked. Look for a table of 16/32-bit constants
   compared against a decoded value inside the EXTI/timer-capture ISR.
3. **Give up on IR and do keypad injection instead** — see
   `03-keypad-injection.md`. This is the realistic fallback.

Before any of that, check `05-find-a-uart-module-header.md` — if the board has
a Tuya/Wi-Fi module header you don't need IR or the remote at all.

Do **not** try to brute-force the code space. Even restricted to NEC that's 2^32
frames; you'd be transmitting for years.

## Keep the raw timings

For **wired injection** (`06-wired-ir-injection.md`) you need the raw arrays,
not the decoded protocol: the wire carries the demodulated envelope, which is
exactly what a raw capture is. Record the decoded NEC/RC5 values too — they're
good documentation and they let you fall back to an optical LED later.

## Verify before you install anything

Bench-test the full chain — ESP32, FET, a spare IR receiver standing in for the
robot's — and confirm the envelope you inject matches the envelope you captured.
Every command must work **before** the ESP32 goes inside the shell.
