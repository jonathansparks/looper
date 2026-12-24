# Looping Instrument

Rebuild of a 10-year-old MIDI looping instrument. Originally Arduino Leonardo (fake USB keyboard) -> Max/MSP -> Ableton Live, with NeoPixel feedback. New version removes the laptop.

The developer (Jonathan) is experienced with Arduino, fabrication and electronics but new to Claude Code. Explain what you are doing and why when you install tools, change project structure, or run unfamiliar commands. Keep changes small and reviewable.

## How the instrument works

- **Sound tower** (8 segments): one button cycles through 8 sounds. The selected segment lights in that sound's color.
- **Octagon** (8 segments, one button under each): plays one of 8 notes in the selected sound. The segment lights while the pad is held, in the color of the sound the pad is playing.
- **Record button** (out of view on the stationary base that holds the wheel): arms recording of the octagon performance.
- **Middle wheel**: rotating it trips a limit switch, which stops recording and starts playback of the new loop along with all other loops.
- **Loop tower** (8 segments): each segment flashes in the color of its loop's sound, in time with that loop's notes.
- **8 loop toggle buttons** (behind the loop tower): turn each recorded loop on or off.
- Record and loop on/off are quantized: the player presses anytime and the action happens at the next loop boundary. The wheel acts immediately; the new loop's length is fitted retroactively (see Looping rules). Armed/waiting states are shown on screen only, never on the LEDs (see LED rules).
- Planned feature: **New song**. Switch to a fresh set of 8 sounds and empty loops instantly, saving the current song.

## Architecture (decided)

- **Loops are stored as MIDI note events, never audio.**
- **Teensy 4.1 is the instrument brain**: reads all buttons and the limit switch, runs the master clock, quantized arm/record/launch state machine, 8 loop tracks, song save/load to SD, and drives the NeoPixels.
  - Presents as composite USB device: MIDI (notes out, one channel per loop/sound, channels 1-8) + Serial (state for the UI, commands from the UI).
  - NeoPixels via WS2812Serial or OctoWS2811 (non-blocking). Do not use FastLED or Adafruit_NeoPixel: they block interrupts and break timing.
  - 74AHCT125 level shifter on LED data lines.
  - Optional 5-pin DIN MIDI out for external synths (secondary; too slow for all 8 loops at once).
- **Sound module + touchscreen UI** (later stage): Raspberry Pi 5 receiving USB MIDI, running a synth (candidates: FluidSynth, sfizz, Surge XT), plus a local web UI in kiosk mode. During development the Windows laptop plays this role: FluidSynth + a GM SoundFont, fed through the LoopBe1 virtual MIDI port (Surge XT plays only one patch for all channels).
  - Audio needs a **4-output USB audio interface**: outputs 1-2 = mix + click to the performer (headphones/in-ear), outputs 3-4 = mix without click to the house.
  - Latency target: about 10 ms or less from button press to sound. Measure the Pi + audio interface early in milestone 6, before building on them.
  - The metronome is plain MIDI from the Teensy on its own channel (default 10); the Pi routes it to the performer outputs only.
- **Song settings** (tempo, time signature, metronome, loop-length policy) are per-song runtime values (`SongSettings`), edited on the Pi touchscreen and sent to the Teensy over USB serial. Changing them never requires reflashing. They are saved with the song (milestone 5).
- The instrument must remain usable as a class-compliant MIDI controller/looper with any computer running Ableton.

## Looping rules (decided, implemented in `lib/looper_core`)

- Sound *n* records into loop slot *n* on MIDI channel *n* (1-8). Re-recording a slot replaces it.
- First loop: record press starts the transport and a count-in (default 1 bar of click); recording starts on the following downbeat.
- Loop length is decided **retroactively at the wheel** by one function, `computeLoopLength()` (`LengthPolicy.cpp`):
  - first loop: nearest whole bar to the wheel time; it becomes the master cycle.
  - later loops: nearest allowed multiple of the master, default {0.5, 1, 2, 3, 4}.
  - Each loop keeps its own length and anchor, so future policies (phasing, offsets) fit without restructuring. "Resync all loops on wheel" is a stubbed setting.
- The wheel is never delayed. Rounded down: recording closes immediately and late notes wrap to the loop start. Rounded up: recording stays open until the rounded loop end, then closes and plays from the top.
  - Late wheel (rounded down): playback continues from the wheel position. Loop notes between the loop end and the wheel are *not* fired late on that first pass (no flam); only what was played live is heard there. Decided; keep it.
- After the first loop, arm (record start) and loop on/off are quantized to the next master-cycle restart. A re-enabled loop resumes in phase with its own position.
- Pre-roll grace: notes played up to 1/32 note (setting) before any record start land on tick 0.
- While a slot is armed or recording, pads play and record on that slot's channel; the sound button still changes the selection, which takes effect for pads after the recording closes.

## LED rules (decided)

- **LEDs never show transport or record state.** Armed, Recording, closing and Pending states appear on screen only (simulator text panel, later the Pi touchscreen), and must be prominent there.
- **One exception, the white flash**: when the wheel trip sets a loop (ends a recording), all 8 octagon segments flash white for a fraction of a second. Never on the towers, and not when the wheel trips with nothing recording. `LedStyle.flashMs`, 250 ms to start.
- **Sound tower**: only the selected sound's segment is lit, solid, in its color. Never blinks.
- **Octagon**: a segment is lit while its pad is held, in the color of the sound that pad is playing (under channel lock, the armed/recording slot's color). Dark on release.
- **Loop tower**: a segment is lit only while its track's notes sound during playback. Empty, Stopped, Armed, Recording, closing and PendingOn are dark. PendingOff keeps flashing until the loop actually stops.
  - Re-recording a playing slot: it keeps flashing while the old loop is still audible, then goes dark when the new recording starts.
- A dim glow between notes for playing loops is a simulator experiment (F2). Off for now, also on the real instrument.

## Code structure rules

- The looper logic (clock, state machine, tracks, quantization, song model) lives in a **hardware-independent C++ library** with no Arduino/Teensy includes. It must compile and run unit tests on the Windows laptop (PlatformIO `native` environment).
- Hardware layers (buttons, LEDs, USB MIDI, SD) are thin adapters around the core.
- Timing: the core takes time as an input (ticks/microseconds) rather than reading a clock itself, so tests can simulate time.

## Development environment

- Windows (Lenovo Legion laptop), VS Code + PlatformIO, Git for Windows.
- Ask before installing system-wide software. Explain each install.
- Commit to git after each working milestone with a clear message.

## Milestones

1. **Done.** Repo + PlatformIO project (Teensy 4.1 env + native test env). Looper core with unit tests: clock, 8 tracks, quantized record/play, loop on/off, note storage.
2. **Done.** Desktop simulator on Windows: keyboard keys stand in for buttons, on-screen LED display, MIDI out to a virtual port so a synth on the laptop plays it.
3. Teensy firmware: buttons + limit switch + USB MIDI out. Test on the laptop with FluidSynth or Ableton, through a low-latency output such as the USB audio adapter: the built-in Realtek speakers add about 150 ms (see README).
4. NeoPixel layer: sound tower, octagon, loop tower (see LED rules).
5. Song save/load on SD and the New Song function. Also: a **"stop all / end piece"** control, and **"clear loop"** (empty a slot without re-recording it).
6. Raspberry Pi 5 sound module + touchscreen web UI.
7. Power: UPS on the Pi side, read-only filesystem.

## Open details (fill in)

- NeoPixel count per segment and total: wheel 22 per segment (RGBW, 60/m), 176 total. Towers: the same for now, 528 in all. Measure the segments before buying strips.
- Pin assignments: `src/teensy/Pins.h` (final and breadboard); breadboard wiring in `docs/breadboard.md`. See `docs/hardware.md` for the original build, decisions (74HC165 shift registers in each module, RGBW pixels, Ethernet cables), LED power and open questions.
- Default tempo / loop length: 120 BPM, 4/4, 1-bar count-in, click on MIDI channel 10 (continues after the first loop by default). Loop length is set by the first loop (nearest bar at the wheel, max 16 bars); later loops are 0.5/1/2/3/4x of it. All per-song settings.
- Sound and color assignments for the 8 sounds: placeholders in `Sounds.h` in the core (GM programs) and `LedStyle` in `LedView.h` (colors). Jonathan tried them and is happy with both for now.
