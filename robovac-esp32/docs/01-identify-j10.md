# 01 — Identify J10

J10 is a 4-pin, 2.54 mm, unpopulated header on the **bottom** side of the board.
Pin 1 is the **square pad** (the other three are oval). All four pins are routed.

Solder a 4-pin male header into it, or just hold pogo pins / sharpened probes.

## Step A — find GND and VCC with a multimeter (board unpowered, then powered)

1. **Unpowered**, meter in continuity/diode mode. Put the black probe on a known
   ground — the battery connector's negative pin, or any large copper pour.
   Buzz each J10 pin. The one that reads ~0 Ω is **GND**.
2. Power the board (battery connected, robot awake). Meter in DC volts, black on
   GND. Read each remaining pin:

| Reading | Meaning |
|---|---|
| Steady 3.3 V, low impedance | **VCC / 3V3** |
| ~3.3 V but through a pull-up (drops when you load it with 10 kΩ) | **SWDIO** (has a 40 kΩ internal pull-up) or **UART TX** idling |
| ~0 V, pulled down | **SWCLK** (internal pull-down) |
| Floating / ~0 V, no pull | **UART RX** |

That alone usually tells you: `GND + 3V3 + one high + one low` = **SWD**.
`GND + VCC + two highs` = **UART**.

## Step B — settle it by buzzing to the MCU pins

This is definitive. **Only valid if the MCU is an STM32F103Vx-family LQFP100**
(100 pins, 25 per side) — which is what the photos show, but confirm the part
number first (see "Reading the chip marking" below).

LQFP100 pin numbering: pin 1 is the corner with the dimple, then **counting
anti-clockwise** when viewed from the top.

| Signal | STM32F103Vx LQFP100 pin |
|---|---|
| SWDIO (PA13) | **72** |
| SWCLK (PA14) | **76** |
| NRST | **14** |
| USART1_TX (PA9) | **68** |
| USART1_RX (PA10) | **69** |
| BOOT0 | **94** |

Buzz each J10 pin against 72 and 76, then against 68 and 69. Use a fine needle
probe and verify you're on the right pin by counting from the dimple twice.

* Hits on 72/76 → **SWD**.
* Hits on 68/69 → **UART**, and go to Step D.

## Step C — if SWD: probe it (and try a dump, carefully)

Wire an ST-Link V2 clone: `SWDIO`, `SWCLK`, `GND`, and `3V3` to the ST-Link's
**3.3 V reference pin** (that pin is a sense input on genuine ST-Links; on clones
it is often a supply — if in doubt, leave it off and let the robot power itself).

```bash
# does it answer at all?
st-info --probe

# or with OpenOCD
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg
```

If it enumerates and reports a core and flash size, J10 is SWD and the port is
alive. Now try, exactly once:

```bash
# in the OpenOCD telnet console (port 4444)
> halt
> flash info 0
> dump_image /tmp/vacuum-fw.bin 0x08000000 0x20000
```

Three outcomes:

* **You get a real binary** → jackpot. Keep two copies. Now you can disassemble it
  (Ghidra, `arm-none-eabi-objdump`) and find the IR decode table, which gives you
  the exact command set without owning the remote.
* **Read fails / all `0x00` / "device locked"** → **RDP level 1**. Stop. This is
  the normal case. Do not try to clear it.
* **Won't halt / connect fails** → try `reset_config srst_only` and connect under
  reset (`-c "reset_config srst_only srst_nogate"`), the firmware may be
  reconfiguring PA13/PA14 as GPIO at boot.

> ### ⚠️ The one thing that will brick your vacuum
> Clearing RDP (`stm32f1x unlock 0`, `mass_erase`, ST-Link Utility's "Disable
> read-out protection") performs a **full chip erase**. The vacuum's firmware is
> not available anywhere. There is no recovery. Never do this.

Even in the best case, SWD gives you **firmware knowledge**, not a control
channel. The IR path in `02-capture-ir.md` is still how you actually drive it.

## Step D — if UART: listen

Wire a 3.3 V USB-TTL adapter: `GND↔GND`, adapter `RX ← ` board `TX`. **Do not
connect the adapter's VCC.** Leave the board's TX→adapter RX only at first
(listen-only) so you cannot inject anything.

```bash
# try the usual suspects
for b in 115200 57600 38400 19200 9600; do
  echo "--- $b ---"; timeout 5 picocom -b $b -q /dev/ttyUSB0
done
```

Power-cycle the robot while listening. You're looking for a boot banner or
periodic status frames.

* **Readable ASCII** → you have a debug log. Parse it in the ESP32 for telemetry
  (`esphome/robovac.yaml` has a commented-out UART block for this). Whether you
  can also *send* commands is a separate experiment — many are log-only.
* **Binary frames at a steady rate** → note the frame length and any constant
  header byte, then capture with a logic analyser while pressing buttons and
  diff the frames.
* **Nothing at any baud** → it's probably SWD after all, or the UART is only
  enabled in a factory build.

## Reading the chip marking

The photo's markings are destroyed by flash glare. To read them:

1. Wipe the package with isopropyl alcohol and a lint-free cloth.
2. Kill the flash. Use a **single light source at a very shallow angle** (a phone
   torch almost parallel to the package) so the laser etching casts shadows.
3. Shoot from directly above, macro, and rotate the board through four
   orientations — one of them will catch the etch.

You're looking for a line like `STM32F103VET6` plus a date/lot code. If it turns
out to be a **GD32F103Vx**, everything above still applies — GD32 is pin- and
register-compatible, and OpenOCD handles it with the same `stm32f1x` target.
