# Looping instrument

MIDI looping instrument: Teensy 4.1 brain, 8 loops stored as MIDI note events.
See `CLAUDE.md` for the design and milestones.

## Layout

| Path | What |
|---|---|
| `lib/looper_core/` | Hardware-independent looper core (no Arduino includes): clock, tracks, length policy, metronome, state machine |
| `src/teensy/` | Teensy 4.1 firmware (thin adapters only) |
| `src/sim/` | Windows desktop simulator |
| `scripts/start-synth.ps1` | Starts FluidSynth as the simulator's synth |
| `soundfonts/` | SoundFont for FluidSynth (not in git) |
| `docs/breadboard.md` | Breadboard wiring and first Teensy test |
| `docs/hardware.md` | Wiring notes: original build, decisions, LED power, open questions |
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
pio run -e teensy41_breadboard -t upload  # same, buttons wired straight to pins
```

## Simulator

One-time setup:

- [LoopBe1](https://www.nerds.de/en/loopbe1.html) virtual MIDI port (free for personal, non-commercial use)
- `pacman -S mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-fluidsynth` in MSYS2
- A General MIDI `.sf2` file in `soundfonts/`, e.g. `GeneralUser-GS.sf2` from [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS)

Run, in two terminals:

```sh
powershell -ExecutionPolicy Bypass -File scripts/start-synth.ps1   # synth; type quit to stop
pio run -e sim                                                     # build
.pio/build/sim/program.exe                                         # play
```

| Key | Action |
|---|---|
| `A S D F G H J K` | octagon pads 1-8 |
| `Tab` | sound button |
| `Space` | record button |
| `Enter` | wheel |
| `1`-`8` | loop toggles |
| `F2` | dim glow between loop notes (experiment) |
| `F5` | new song (erases all loops) |
| `F12` | save a picture of the window |
| `Esc` | quit |

`--log` prints every MIDI event with its timing; `--play <file>` replays timed keys; `--help` lists all options.
If the sound stops for good, check the LoopBe1 tray icon: it mutes itself when it detects a MIDI feedback loop.

### Audio delay

Which output the synth plays through matters more than any setting. Measured on the
development laptop, from MIDI note to Windows' audio output (keyboard and output hardware not included):

| Output | Delay |
|---|---|
| Built-in Realtek speakers | about 155 ms (unplayable) |
| USB audio adapter (C-Media) | about 36-39 ms (playable) |
| LG monitor (NVIDIA audio) | about 32-34 ms |

The simulator and LoopBe1 together add under 2 ms. Don't judge feel on the built-in speakers or on Bluetooth.

In VS Code, the PlatformIO sidebar has the same actions under *native*, *sim* and *teensy41*.
