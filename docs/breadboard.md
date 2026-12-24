# Breadboard test (milestone 3)

Tests the firmware with every button wired straight to its own Teensy pin. The final instrument uses shift registers instead (`docs/hardware.md`); only the record button and limit switch keep the same pins.

## Rules

- **Unplug USB while wiring.**
- Every button connects its **pin to ground (GND)**. Nothing else: no resistors, and nothing to 5 V (Vin) or 3.3 V. 5 V on a pin would damage the Teensy.
- Unwired pins read as "not pressed", so start with a few buttons and add more later.

## Where the pins are

USB socket at the top, looking down at the chip side. Check against the labels printed on the board.

```
             +-- USB --+
        GND  |         |  Vin (5 V) - leave empty
          0  |         |  GND
          1  |         |  3.3 V - leave empty
 RECORD   2  |         |  23
 WHEEL    3  |         |  22
        ...  |         |  ...
         12  |         |  13
      3.3 V  |         |  GND
 LOOP 1  24  |         |  41  SOUND
 LOOP 2  25  |         |  40  PAD 8
 LOOP 3  26  |         |  39  PAD 7
 LOOP 4  27  |         |  38  PAD 6
 LOOP 5  28  |         |  37  PAD 5
 LOOP 6  29  |         |  36  PAD 4
 LOOP 7  30  |         |  35  PAD 3
 LOOP 8  31  |         |  34  PAD 2
         32  |         |  33  PAD 1
             +---------+
```

## Wiring

1. Seat the Teensy across the breadboard's center gap, USB at the end.
2. Run a wire from any Teensy **GND** to the breadboard's **blue (-) rail**. If the rail is split halfway, or you use both sides, join the pieces with wires.
3. For each button, straddle the center gap, then use two **diagonally opposite** legs. (Legs on the same side pair may always be connected, which reads as permanently pressed.)
   - one leg to its Teensy pin
   - the opposite leg to the blue (-) rail

| Wire first | Pin | | Add later | Pin |
|---|---|---|---|---|
| Pad 1 | 33 | | Pad 4-8 | 36-40 |
| Pad 2 | 34 | | Loop toggle 3-8 | 26-31 |
| Pad 3 | 35 | | | |
| Sound | 41 | | | |
| Record | 2 | | | |
| Wheel (limit switch, or a button) | 3 | | | |
| Loop toggle 1 | 24 | | | |
| Loop toggle 2 | 25 | | | |

Limit switch: use the terminals marked **COM** (to ground) and **NO** (to pin 3). Leave **NC** empty.

## Upload and play

```sh
pio run -e teensy41_breadboard -t upload
powershell -ExecutionPolicy Bypass -File scripts/start-synth.ps1 -Port Teensy
```

If the upload waits for the board, press the small white button on the Teensy once.

To see what the instrument thinks, open the USB serial monitor (`pio device monitor`):

| Key | Does |
|---|---|
| `?` | status and timing |
| `n` | new song (erases all loops) |
| `s` | send the sound selections again |
| `t` | 12-second self-test (starts a new song) |

Loop letters in the status line: `.` empty, `A` armed, `R` recording, `P` playing, `S` stopped, `+` turning on, `-` turning off.
