# Hardware notes

Status: **nothing is wired yet and no pins are assigned.** Wiring starts from scratch for this version.
Items marked *proposed* are ideas to confirm in the milestone 3 plan, not decisions.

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

- LEDs: RGB, 30 per metre, 11 per segment. **When the wheel hit the limit switch, everything flashed white.**
- The wheel's cables came out at the bottom back.

## Decided

- **Buttons are read by 74HC165 shift registers** in each module, not a matrix. The wheel's 9 buttons would need a 3 x 3 matrix (6 wires) plus a diode per button; the shift registers need 3 signal wires for any number of buttons, and any combination can be held.
- **All 8 pads can be played at once**, with no missed or phantom notes, and no noticeable added latency.
- **RGBW pixels at 60 per metre**, 22 per segment, so white uses the single white LED instead of red + green + blue.
- Each module plugs in with an Ethernet cable, about 2 feet long.
- Teensy 4.1 pins are **3.3 V only**. Never feed 5 V into an input (the original's 5 V button line would damage it). No external pull-downs; buttons connect to ground, with pull-ups.

## LED power

Estimates for one 8-segment module of 22 pixels per segment (176 pixels), at 20 mA per color channel:

| Case | Current at 5 V |
|---|---|
| White flash, RGBW (white LED only) | 3.5 A |
| White flash, if it were RGB at this density | 10.6 A |
| Original: white flash, 88 RGB pixels | 5.3 A |
| Every segment lit in a two-channel color such as pink | up to about 6.4 A |

- RJ45 contacts are typically rated 1.5 A, so **LED power cannot share the Ethernet cable at full brightness**.
- *Proposed:* a separate 2-wire 5 V power lead per module (18 AWG, locking connector, fused), next to the Ethernet cable.
- Alternative: keep one cable and cap each module at about 1 A in software. The white flash would then run at under 30% brightness.
- White is not the worst case: 8 held pads in a mixed color draw more. The firmware should cap total current either way.
- Totals depend on the towers' pixel counts (open question below).

## Wiring (proposed)

- Wheel: 2 x 74HC165, chained. Loop tower: 1. Sound tower: 1 (or wire its single button directly).
- Chips run on 3.3 V from the Teensy, so their output is safe for its inputs. Each button gets a 10 k pull-up to 3.3 V in the module (the 74HC165 has none built in), and each chip a 100 nF capacitor.
- The limit switch stays separate: one Teensy pin with its internal pull-up, plus ground.
- Debounce without delay: act on the first contact, then ignore changes for a few milliseconds.

Ethernet cable, same pinout for every module, assuming a separate power lead. Every signal is twisted with a quiet wire:

| Twisted pair | Wire 1 | Wire 2 |
|---|---|---|
| 1 | NeoPixel data | ground |
| 2 | button data | 3.3 V |
| 3 | clock | ground |
| 4 | latch | ground |

- **One NeoPixel data output per module, sent in parallel.** RGBW sends 32 bits per pixel, so 176 pixels take about 7 ms. All modules on one line would take three times as long if they were equal in size.
- Library: OctoWS2811 1.5 and WS2812Serial both have RGBW modes (checked in the installed source). Choose in milestone 4.
- `LedView` computes RGB today; it needs a white channel in milestone 4.
- NeoPixel data: 74AHCT125 level shifter at the Teensy end and a resistor of about 300-500 ohm in series. Put a large capacitor (about 1000 uF) across 5 V in each module.

## Mechanical

- The wheel turns through part of a turn, so its cables need slack and strain relief. Use stranded patch cable, not solid-core.
- **Bring the cables out near the axle, not the rim.** Travel shrinks with radius: a quarter turn moves a cable 31 inches at a 20 inch radius, but about 3 inches at 2 inches. Two-foot cables are too short for a rim exit.
- **Label the sockets "not Ethernet".** Plugging a module into network equipment could damage it.
- Test one module on a breadboard with the real cable length before making all three.

## Open questions

- White flash on the wheel: keep it? Which modules, how long, and does it happen when nothing is recording? It would be an exception to the LED rules in `CLAUDE.md`.
- Pixels per segment on the two towers. (22 at 60 per metre is a 14.4 inch segment, which suits the octagon; 8 of those stacked would make a 9.6 ft tower.)
- Wheel size and angle. A 16 inch travel at a 20 inch radius is about an eighth of a turn; a quarter turn would match a 20 inch *diameter*.
- Separate power lead, or one cable with capped brightness?
