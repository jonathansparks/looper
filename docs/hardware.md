# Hardware notes

Status: **nothing is wired yet and no pins are assigned.** Wiring starts from scratch for this version.
Sections marked *Proposed* are ideas to confirm in the milestone 3 plan, not decisions.

## Inputs

| Module | Buttons | Notes |
|---|---|---|
| Wheel | 9 | 8 octagon pads + the record button behind the middle circle |
| Loop tower | 8 | loop toggles |
| Sound tower | 1 | cycles through the sounds |
| Stand | 1 limit switch | fixed to the stand that holds the wheel; does not move |

## Original build (for reference, from memory)

- A PCB with external pull-down resistors for the buttons (built before using the chip's internal pull-ups).
- Wheel: 2 Ethernet cables. One carried the 8 pad inputs, one wire each. The other probably carried the buttons' shared 5 V plus NeoPixel power, ground and data.
- One Ethernet cable to each tower, with NeoPixel power, ground and data probably on jumper wires.
- Limit switch: jumper wires.

## Requirements (decided)

- **One Ethernet cable per module** (wheel, loop tower, sound tower): plug in and play.
- **All 8 pads can be played at once**, with no missed or phantom notes.
- The wiring scheme adds no noticeable latency.
- No external pull-down resistors. Buttons connect to ground, with pull-ups.
- Teensy 4.1 pins are **3.3 V only**. Never feed 5 V into an input (the original's 5 V button line would damage it).

## Matrix or shift registers?

An Ethernet cable has 8 wires. NeoPixels need 3 (5 V, ground, data), which leaves 5.

- **Matrix:** the wheel's 9 buttons need 3 x 3 = 6 wires, one too many. The loop tower's 8 buttons (2 x 4) also need 6. Playing all pads at once would also need a diode per button.
- **Shift registers (74HC165):** a small chip in each module reads its buttons and sends them down one data wire. Every button has its own input, so any combination works without diodes. Reading them takes microseconds. The same cable pinout fits every module.

### Proposed: 74HC165 in each module

- Wheel: 2 chips, chained. Loop tower: 1. Sound tower: 1 (or wire its single button directly).
- Chips run on 3.3 V from the Teensy, so their output is safe for its inputs. Each button gets a 10 k pull-up to 3.3 V in the module (the 74HC165 has none built in), and each chip a 100 nF capacitor.
- The limit switch stays separate: one Teensy pin with its internal pull-up, plus ground.
- Debounce without delay: act on the first contact, then ignore changes for a few milliseconds.

Proposed pinout, the same for every module:

| Twisted pair | Wire 1 | Wire 2 |
|---|---|---|
| 1 | 5 V (LEDs) | ground |
| 2 | NeoPixel data | ground |
| 3 | button data | 3.3 V |
| 4 | clock | latch |

NeoPixel data is the fast, noisy signal, so it gets its own ground wire. Button data is paired with a steady voltage. The button signals can run slowly, which makes them tolerant of long cables.

### Check before building

- **LED current.** A NeoPixel can draw up to about 60 mA at full white, and thin Ethernet wires drop voltage. The LED count per segment decides whether one 5 V wire is enough, or whether to cap brightness or feed LED power separately.
- **Cable twist.** The wheel rotates, so its cable needs slack and strain relief. Use stranded patch cable, not solid-core.
- **Label the sockets "not Ethernet".** Plugging a module into network equipment could damage it.
- NeoPixel data: 74AHCT125 level shifter at the Teensy end and a resistor of about 300-500 ohm in series. Put a large capacitor (about 1000 uF) across 5 V in each module.
- Test one module on a breadboard with the real cable length before making all three.
