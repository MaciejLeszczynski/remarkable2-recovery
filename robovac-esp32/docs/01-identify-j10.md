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

This is definitive. The part is an **STM32F091VCT6** — LQFP100, Cortex-**M0**,
256 KB flash, 32 KB SRAM, no USB, up to 8 USARTs.

LQFP100 pin numbering: pin 1 is the corner with the dimple, then **counting
anti-clockwise** when viewed from the top.

| Signal | STM32F091V LQFP100 pin |
|---|---|
| SWDIO (PA13) | **72** |
| SWCLK (PA14) | **76** |
| PA15 | **77** |
| NRST | **14** |
| USART1_TX (PA9) | **68** |
| USART1_RX (PA10) | **69** |
| USART2_TX (PA2) | **25** |
| USART2_RX (PA3) | **26** |
| BOOT0 (PF11) | **94** *(see caveat)* |

> **Provenance.** These numbers were read out of the KiCad 7 symbol library's
> `STM32F091V_B-C_Tx` (LQFP100) definition — `apt-get download kicad-symbols`,
> then parse `MCU_ST_STM32F0.kicad_sym`. ST's own datasheet (DS10188) is on
> `st.com`, which this session's network policy blocks, so they are **not**
> datasheet-verified. They are consistent and almost certainly right, but buzz
> twice before you trust them.
>
> **BOOT0 caveat:** the KiCad symbol names pin 94 only `PF11`. ST community
> posts say BOOT0 is PF11 on the F091. Treat pin 94 as *probably* BOOT0 and
> check the datasheet before relying on it. Note also that on STM32F0 the
> `BOOT_SEL` option bit can make the chip ignore the BOOT0 **pin** entirely and
> use the `nBOOT0` option bit instead.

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

# or with OpenOCD -- note stm32f0x, NOT stm32f1x: this is a Cortex-M0 part
openocd -f interface/stlink.cfg -f target/stm32f0x.cfg
```

If it enumerates and reports a core and flash size, J10 is SWD and the port is
alive. Now try, exactly once:

```bash
# in the OpenOCD telnet console (port 4444)
> halt
> flash info 0
> dump_image /tmp/vacuum-fw.bin 0x08000000 0x40000
```

(`0x40000` = 256 KB, the STM32F091**VC**'s full flash.)

Three outcomes:

* **You get a real binary** → jackpot. Keep two copies. Now you can disassemble it
  (Ghidra, `arm-none-eabi-objdump`) and find the IR decode table, which gives you
  the exact command set without owning the remote.
* **Read fails / all `0x00` / "device locked"** → **RDP level 1**. Stop. This is
  the normal case. Do not try to clear it.
* **Won't halt / connect fails** → try `reset_config srst_only` and connect under
  reset (`-c "reset_config srst_only srst_nogate"`), the firmware may be
  reconfiguring PA13/PA14 as GPIO at boot.

### The other way in: the UART system bootloader

The F091 has an on-chip bootloader in system memory, reachable over **USART1
(PA9/PA10)** or **USART2 (PA2/PA3)**, selected by BOOT0 at reset. If you can get
BOOT0 high (pin 94, or a test point / pull-up resistor on that net):

```bash
stm32flash -b 57600 /dev/ttyUSB0                      # identify
stm32flash -b 57600 -r fw.bin -S 0x08000000:0x40000 /dev/ttyUSB0   # read out
```

Same RDP rule applies — a protected chip refuses the read, and "unprotecting" it
erases it. Exact bootloader pin options per part live in ST's AN2606, which I
could not reach from this session, so confirm USART2's alternate pins there if
USART1 doesn't answer.

> ### ⚠️ The one thing that will brick your vacuum
> Clearing RDP (`stm32f0x unlock 0`, `mass_erase`, ST-Link Utility's "Disable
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

## The chip

Confirmed: **STM32F091VCT6**.
