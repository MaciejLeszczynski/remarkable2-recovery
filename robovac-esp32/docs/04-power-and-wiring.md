# 04 — Power, sensing and physical install

## 1. IR LED placement (the important bit)

The LED does **not** need to be a blaster. Mount a 940 nm LED **3–10 mm from the
robot's own IR receiver dome**, pointing at it, and run it at 10–20 mA straight
off a GPIO through a **220 Ω** resistor. No transistor, no heatsinking, no
line-of-sight problems, works regardless of where the robot is in the house.

```
 ESP32 GPIO4 ──220 Ω──▶|── GND        (anode to GPIO, cathode to GND)
                    940 nm
```

Keep the two wires short and twisted. Slip a 5 mm length of black heatshrink
over the LED as a crude light pipe so it illuminates the receiver and not the
inside of the shell — stray IR bouncing around can confuse the dock-seeking
sensors.

If your ESP32 is far from the receiver, or you want more margin, use the
transistor version: GPIO → 1 kΩ → base of a 2N3904/S8050, emitter to GND,
LED + 100 Ω from 5 V to collector.

**Sanity check with a phone camera:** most phone front cameras see 940 nm. Point
one at the LED while HA sends a command — you should see it flicker violet-white.

## 2. Tapping power — use the always-on rail, not the raw pack

The robot already has a rail that stays alive when it's "off", because the IR
receiver has to keep listening for the remote. That rail is the correct tap:
it's designed for standby, and it's already behind the pack's low-voltage
protection.

**Find it:** with the robot switched off but battery in, meter the IR receiver
module's VS pin to GND. If it reads 3.3 V (or 5 V) with the robot off, that's
your rail.

* If it's 5 V and can spare ~300 mA peak → feed the ESP32's `5V`/`VIN` pin.
* If it's 3.3 V → **do not** feed the ESP32 from it directly. The vacuum's 3.3 V
  LDO will not survive Wi-Fi TX bursts and you will brown out the MCU mid-clean.
  Go to the raw-pack option below.

Either way, put **470 µF electrolytic + 100 nF ceramic** right at the ESP32's
supply pins. There are brushed motors a few centimetres away.

### Raw-pack option (only if there's no usable standby rail)

```
 pack + ──[500 mA fuse]──[MP1584 buck, set to 5.0 V]── ESP32 VIN
 pack − ────────────────────────────────────────────── ESP32 GND
   (pack is 14.4-16.8 V on this machine — well within the MP1584's range)
```

Set the buck's output with the robot's battery disconnected and a bench supply
first — MP1584 modules ship at ~12 V and will destroy the ESP32 if you wire
them up before adjusting.

**Then add a low-voltage cutoff.** An always-on ESP32 pulls ~80 mA average; a
2600 mAh pack left off-dock will be flat in ~30 h and over-discharged (and
ruined) shortly after. Either:

* use a cheap "battery protection / low voltage disconnect" module set to 3.0 V
  per cell (12.0 V for this 4S pack), or
* have the ESP32 cut itself off: enable `deep_sleep` below a threshold voltage
  (block included in `esphome/robovac.yaml`, commented out).

## 3. Battery sensing

```
 pack + ──100 kΩ──┬──100 nF──GND
                  │
                  └── ADS1115 A0   (or ESP32 GPIO34)
 GND     ──20 kΩ──┘
```

Divider ratio 6:1 → the V55 Pro's 4S Li-ion pack at 16.8 V full presents 2.80 V.
Within range for an ADS1115 at `gain: 4.096` and for an ESP32 ADC at 12 dB
attenuation.

**Use the ADS1115 if you care about the number.** The ESP32's SAR ADC is
non-linear and drifts with the Wi-Fi radio's current draw; you will see the
"battery" wobble by several percent every time it transmits. If you insist on
the internal ADC, calibrate it with `calibrate_linear` against a real meter at
two points (full and near-empty).

Convert voltage → percentage with the `calibrate_linear` block in
`esphome/robovac.yaml`. ILIFE publishes the V55 Pro as **14.4–14.8 V Li-ion,
2600 mAh**, i.e. a 4S pack: 16.8 V full, 14.8 V nominal, ~13.2 V empty — the
curve in the YAML reflects that. It's still only a starting point: log the real
voltage across one full discharge and refit, because the robot's own cutoff is
usually well above the cell-level minimum.

## 4. Dock / charging detection

Simplest reliable method — optocoupler across the charging contacts:

```
 dock contact + ──[2.2 kΩ]──▶|── dock contact −     (PC817 LED side)
                            PC817
 PC817 collector ── ESP32 GPIO (INPUT_PULLUP)
 PC817 emitter   ── GND
```

GPIO goes **low** when charge voltage is present. Size the resistor for ~10 mA at
your dock voltage (for 19 V: 1.8 kΩ; for 24 V: 2.2 kΩ).

This gives you "docked" directly, and combined with a rising battery voltage it
gives you "charging" vs "docked, full".

## 5. "Is it actually cleaning?" detection

Same optocoupler trick across the **fan motor** or **main brush motor** supply.
When the motor is energised, the opto conducts, and you have a hard signal that
the robot is mid-clean rather than just sitting there. This is what makes the HA
vacuum entity's state honest instead of a guess based on "I sent start 30 s ago".

If the motor is PWM-driven, add a 10 µF across the opto's output to GND so the
GPIO sees a steady level rather than the PWM.

## 6. Physical install

* Find dead space — most of these shells have a gap above the dustbin rail or
  beside the battery bay. An ESP32-C3 mini is ~18×25 mm.
* Hot-glue or Kapton the board down. It's going to be shaken and dropped.
* Keep the ESP32's antenna end clear of the metal chassis and the motors. If
  Wi-Fi is weak, rotate the module or move it toward the plastic top cover.
* Route the IR LED wires away from the motor wiring.
* Leave the USB port accessible if you can, or at least bring out a 4-pin
  header (3V3/GND/TX/RX) so you can reflash without full disassembly. OTA covers
  most cases but not a bad flash.
