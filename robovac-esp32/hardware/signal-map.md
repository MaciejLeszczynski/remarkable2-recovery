# Signal map — ILIFE V55 Pro mainboard `101-0020-1011`

Fill this in during phase 1 of `docs/07-firmware-replacement.md`. Every blank
here is a pin that won't work in `firmware/src/config.h`.

Method: buzz from the **connector pin** to the nearest **test point** first;
only chase MCU pins when nothing else lands. With NRST held low you can also
drive a candidate from the ESP32 (through 1 kΩ) and watch what moves.

## Connectors

| Ref | Pins | What's on it | Confirmed how |
|---|---|---|---|
| J1 | | | |
| J2 | | | |
| J3 | | | |
| J10 | 4 | SWD or UART — see `docs/01` | |

## Power

| Net | Where | Voltage | Notes |
|---|---|---|---|
| Battery + | | 13.2–16.8 V | 4S Li-ion, 2600 mAh |
| Main 5 V | | | |
| Logic 3.3 V | | | |
| **Standby rail** | | | stays up with the robot "off"? |
| **Power latch** | | | does holding NRST low kill the rails? |
| Dock contacts | | | |

## Drive

| Signal | Connector/TP | MCU pin | ESP32 pin | Notes |
|---|---|---|---|---|
| Left PWM | | | | |
| Left DIR | | | | |
| Right PWM | | | | |
| Right DIR | | | | |
| Left encoder | | | | counts per wheel revolution: |
| Right encoder | | | | |

## Cleaning

| Signal | Connector/TP | MCU pin | ESP32 pin | PWM or on/off |
|---|---|---|---|---|
| Fan | | | | |
| Main brush | | | | |
| Side brush | | | | |

## Sensors

| Signal | Connector/TP | MCU pin | ESP32 pin | Active level / ADC range |
|---|---|---|---|---|
| Bumper left | | | | |
| Bumper right | | | | |
| Cliff 0 (front L) | | | | floor: ___ void: ___ |
| Cliff 1 (front R) | | | | floor: ___ void: ___ |
| Cliff 2 | | | | floor: ___ void: ___ |
| Cliff 3 | | | | floor: ___ void: ___ |
| Wall / edge | | | | |
| Wheel drop L | | | | |
| Wheel drop R | | | | |
| Dustbin present | | | | |
| Dock IR left | | | | |
| Dock IR right | | | | |
| Dock IR centre | | | | |
| Battery sense | | | | divider ratio: |
| Charge detect | | | | |

> **Cliff calibration matters more than it looks.** Record the ADC reading over
> your lightest floor *and* your darkest rug, then set the threshold with real
> margin below the darkest. Getting this wrong means the robot either refuses
> to cross a dark mat or drives down the stairs.

## UI (do last)

| Signal | Connector/TP | MCU pin | ESP32 pin |
|---|---|---|---|
| CLEAN button | | | |
| LED / display | | | |
| Buzzer | | | |

## Dock beacon field map

Mark the floor in a grid in front of the dock and record which receivers see
which beams. See `docs/07` §4.

| Distance | Left of centre | Centre | Right of centre |
|---|---|---|---|
| 10 cm | | | |
| 50 cm | | | |
| 1 m | | | |
| 2 m | | | |

Captured beacon codes (from `esphome/ir-sniffer.yaml`):

```
left  :
right :
centre:
field :
```
