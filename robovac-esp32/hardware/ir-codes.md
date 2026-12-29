# Captured IR codes

Fill this in from `esphome logs ir-sniffer.yaml`. Record the decoded protocol if
there is one; keep the raw timings as a backup in case the decode is wrong.

Remote model: ______________________
Carrier measured: ______ kHz (38 unless the sniffer said otherwise)

| Button | Protocol | Address | Command | Notes |
|---|---|---|---|---|
| Clean / Start | | | | |
| Stop / Pause | | | | |
| Dock / Home | | | | |
| Spot | | | | |
| Max / Turbo | | | | |
| Up | | | | repeats when held |
| Down | | | | |
| Left | | | | |
| Right | | | | |
| Schedule | | | | |

## Raw backups

```
Clean:
[ ... paste the raw timing array from the log ... ]

Stop:
[ ... ]
```

## Things to note while capturing

- Did any button send a *different* code on a second press (toggle bit)?
  RC5/RC6 do this — if so, ESPHome's `transmit_rc5` handles the toggle for you,
  but a raw replay will only work every other press.
- Does holding a button send a repeat frame (NEC `0xFFFF` ditto) or re-send the
  full code?
- Does the robot respond to a single frame, or does it need 2–3? Tune
  `repeat.times` in `robovac.yaml` to the minimum that works reliably.
