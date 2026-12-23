# Looping instrument

MIDI looping instrument: Teensy 4.1 brain, 8 loops stored as MIDI note events.
See `CLAUDE.md` for the design and milestones.

## Layout

| Path | What |
|---|---|
| `lib/looper_core/` | Hardware-independent looper core (no Arduino includes): clock, tracks, length policy, metronome, state machine |
| `src/teensy/` | Teensy 4.1 firmware (thin adapters only) |
| `src/sim/` | Windows desktop simulator |
| `test/` | Unit tests (Unity), run on the PC; `test/support/` holds shared test helpers |

## Tools

- PlatformIO Core (`pio`), plus the PlatformIO IDE extension for VS Code
- MSYS2 UCRT64 GCC (`C:\msys64\ucrt64\bin` on PATH) for the native test build

## Commands

```sh
pio test -e native                 # run all unit tests on the PC
pio test -e native -f test_looper  # run one suite
pio run -e teensy41                # build the Teensy firmware
pio run -e teensy41 -t upload      # build and flash (Teensy connected)
```

In VS Code, the PlatformIO sidebar has the same actions under *native* and *teensy41*.
