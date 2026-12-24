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
- LEDs: RGB, 30 per metre, 11 per segment. When the wheel hit the limit switch, all 8 wheel pads flashed white.
- The wheel's cables came out at the bottom back.

## Decided

- **Buttons are read by 74HC165 shift registers** in each module, not a matrix. The wheel's 9 buttons would need a 3 x 3 matrix (6 wires) plus a diode per button; the shift registers need 3 signal wires for any number of buttons, and any combination can be held.
- **All 8 pads can be played at once**, with no missed or phantom notes, and no noticeable added latency.
- **RGBW pixels at 60 per metre**, 22 per segment, so white uses the single white LED instead of red + green + blue.
- **One Ethernet cable per module**, about 2 feet long, carrying signals and LED power, with LED current limited in firmware.
- **White flash:** when the wheel sets a loop, all 8 wheel pads flash white for a fraction of a second. Wheel only, not the towers (see LED rules in `CLAUDE.md`).
- Teensy 4.1 pins are **3.3 V only**. Never feed 5 V into an input (the original's 5 V button line would damage it). No external pull-downs; buttons connect to ground, with pull-ups.

## LED power

RJ45 contacts are typically rated 1.5 A each. Two wires for 5 V and two for ground give 3 A with no margin, so the budget is **2.5 A per module**. Expected voltage drop over 2 feet: about 0.25 V.

Estimates for the wheel (176 pixels, 20 mA per color channel):

| Case | Unlimited | At the 2.5 A budget |
|---|---|---|
| 1 pad held, evened-out color | 0.44 A | full brightness |
| 5 pads held, evened-out color | 2.2 A | full brightness |
| 8 pads held, evened-out color | 3.5 A | about 70% |
| White flash (white LED only) | 3.5 A | about 70% |
| 8 pads held, mixed color such as pink, not evened out | 6.4 A | about 40% |

- 70% power looks like roughly 85% brightness. For one-channel colors it is still about 1.4 times the light of the original 88 pixels at full power.
- **Even out the colors** (milestone 4): scale each sound's color so its channels add up to 255. Mixed colors then draw the same current as single ones and look closer in brightness. Adafruit NeoPixel does not do this; FastLED's "rainbow" colors do something similar. We can use neither library for output (they block interrupts), but the math is simple and belongs in `LedView`.
- **Current limiter** (milestone 4): add up each frame's current and scale the frame down if it is over budget. This is required, because the cable depends on it.
- Fuse each module's 5 V line at the supply, at about 3 A.
- Supply: 5 V, 10 A covers three modules at budget.

## Wiring (proposed)

- Wheel: 2 x 74HC165, chained. Loop tower: 1. Sound tower: 1 (or wire its single button directly).
- Each module makes its own 3.3 V from the cable's 5 V with a small regulator (e.g. MCP1700-3302). This frees a wire for power, and keeps the chips' output safe for the Teensy.
- The Teensy's button data inputs use internal pull-ups, so an unplugged module reads as "nothing pressed".
- Each button gets a 10 k pull-up to 3.3 V in the module (the 74HC165 has none built in), and each chip a 100 nF capacitor.
- The limit switch stays separate: one Teensy pin with its internal pull-up, plus ground.
- Debounce without delay: act on the first contact, then ignore changes for a few milliseconds.

Ethernet cable, same pinout for every module. All 8 wires are used, and every signal is twisted with a steady power wire:

| Twisted pair | Wire 1 | Wire 2 |
|---|---|---|
| 1 | NeoPixel data | ground |
| 2 | clock | ground |
| 3 | button data | 5 V |
| 4 | latch | 5 V |

- **One NeoPixel data output per module, sent in parallel.** RGBW sends 32 bits per pixel, so 176 pixels take about 7 ms. One line for all 528 would take about 21 ms.
- Library: OctoWS2811 1.5 and WS2812Serial both have RGBW modes (checked in the installed source). Choose in milestone 4.
- `LedView` computes RGB today; it needs a white channel for the flash.
- NeoPixel data: 74AHCT125 level shifter at the Teensy end and a resistor of about 300-500 ohm in series. Put a large capacitor (about 1000 uF) across 5 V in each module.

## Mechanical

- The wheel is 20 inches in **diameter** and open in the middle: the octagon of pads surrounds the opening, and the player's hand works inside it. There is no axle, so boards and cable must sit on the rim.
- It turns about a quarter turn, which moves the rim about 16 inches.
- **Fix the cable's stand end at the middle of that travel.** The rim socket is then never more than about 8 inches from it, so a 2-foot cable has enough slack. Clamp the cable at both ends so the plugs never take the strain.
- Use stranded 24 AWG patch cable. Avoid thin "slim" cables (28-30 AWG), which can't carry the LED current, and solid-core, which breaks when flexed.
- Tower segments are horizontal: about 12 inches wide and 3 inches tall, 8 stacked to about 2 feet.
- **Label the sockets "not Ethernet".** Plugging a module into network equipment could damage it.
- Test one module on a breadboard with the real cable length before making all three.

## Open questions

- Exact segment widths. 22 pixels at 60 per metre is 14.4 inches; a 12 inch tower segment fits about 18.
- Where the record button sits. It was described as behind the middle circle, but the middle is open.
