# Bench build: Daisy Seed on a breadboard

This is the first hardware stage. It wires the five footswitches, five LEDs and the jog wheel to a Daisy Seed
on a breadboard, so you can try the pedalboard firmware (`make -j8 PEDALBOARD=1`) before any PCB or enclosure is made.
There is no screen, no guitar input stage and no knobs at this stage.

Nothing here has been run on real hardware yet. The Seed 3 in particular is untested with this firmware (see the end).

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | Daisy Seed (the 65 MB version) | Seed 3 is on order. |
| 1-2 | Full-size 830-point breadboard | The Seed takes up a lot of the width. |
| 5 | Momentary (normally open) footswitches | Any will do for the bench. Two wires each. |
| 1 | Rotary encoder with push button (EC11 type) | Three pins for turn (A, common, B) and two for the push button. |
| 5 | 5 mm LEDs | One each of red, yellow, white, blue and green. |
| 3 | Resistors, 220 ohm | For the red, yellow and green LEDs. |
| 2 | Resistors, 100 ohm | For the white and blue LEDs (see the note under LEDs). |
| - | Jumper wires, male-male and male-female | |
| 1 | USB cable for the Seed | Power and flashing. Use USB only at this stage. |

## Wiring

Use the pin names below. The physical pin numbers are from the Seed 3 datasheet (v2.1.0), counting 1 to 20 up one
side from the USB-C end and 21 to 40 back down the other.

| Name | Physical pin | Name | Physical pin |
|---|---|---|---|
| D15 | 22 | D24 | 31 |
| D16 | 23 | D25 | 32 |
| D17 | 24 | D26 | 33 |
| D18 | 25 | D27 | 34 |
| D19 | 26 | D28 | 35 |
| D21 | 28 | 3V3 digital | 38 |
| D22 | 29 | VIN | 39 |
| D23 | 30 | DGND | 40 |

Every "GND" below goes to DGND (pin 40). The datasheet also says AGND (pin 20) must be connected to DGND, outside
the Seed, and that ground should be connected before anything is connected to VIN.

The firmware turns on the Seed's internal pull-up resistors for all switches, so each one has one leg on its pin and
the other leg on GND. No resistors are needed for the switches.

### Footswitches

| Switch (left to right) | Seed pin | Other leg |
|---|---|---|
| 1 | D19 | GND |
| 2 | D18 | GND |
| 3 | D17 | GND |
| 4 | D16 | GND |
| 5 | D15 | GND |

The five switches use five neighbouring pins, D19 down to D15 (pins 26 to 22), so with the USB end on the left they read 1 to 5 left to right along the top row. D0 is kept for a sixth preset switch later, and D1 to D4 are kept free for a possible microSD card.

### LEDs

A high output turns the LED on. For each LED: Seed pin, then the resistor, then the LED's long leg (anode).
The short leg (cathode) goes to GND.

| LED | Colour | Resistor | Seed pin |
|---|---|---|---|
| 1 | Red | 220 ohm | D28 |
| 2 | Yellow | 220 ohm | D27 |
| 3 | White | 100 ohm | D26 |
| 4 | Blue | 100 ohm | D25 |
| 5 | Green | 220 ohm | D24 |

The LEDs use five neighbouring pins, D28 down to D24 (pins 35 to 31), so they read 1 to 5 left to right with the USB end on the left. D29 and D30 (pins 36 and 37) did not drive an LED when tested on the bench, so they are not used.
The colour belongs to the position, left to right, and the screen's coloured bars will follow it later.

White and blue LEDs need about 3 V to light and the Seed's pins give 3.3 V, so they get very little current and
may be dim. The lower resistor helps. If they are still too dim to see, tell me. The fix is a small transistor
stage running them from 5 V, or accepting dimmer blue and white LEDs. Red, yellow and green are not affected.

### Jog wheel

| Encoder pin | Seed pin |
|---|---|
| A | D21 |
| B | D22 |
| Common (middle pin of the three) | GND |
| Push button, one leg | D23 |
| Push button, other leg | GND |

If the wheel moves the selection the wrong way, swap the wires on D21 and D22.

#### Using a KY-040 module instead

The KY-040 is an EC11 encoder on a small board with five pins. Its pins are named CLK, DT, SW, + and GND.

| KY-040 pin | Seed pin |
|---|---|
| CLK | D21 |
| DT | D22 |
| SW | D23 |
| + | **3V3 digital** (pin 38, the Seed's 3.3 V output) |
| GND | GND |

Connect + to 3.3 V, **not 5 V**. These boards normally have pull-up resistors that go to the + pin (the listing
doesn't show the circuit), so 5 V there could put 5 V on the Seed's pins, which are only meant for 3.3 V.

## Audio

For this stage, feed the Seed a **line-level** signal, such as a phone or laptop headphone output turned low, and
take the output to a powered speaker or an amplifier's line input. Don't plug a guitar straight in: a pickup needs a
proper buffered input stage, which we haven't built yet. Don't connect headphones to the Seed's output either.
The datasheet gives the audio inputs (pins 16 and 17) an absolute maximum of 1.8 V either way, about 3.6 V peak to peak
or 1 V RMS, and says they are AC coupled. A phone turned well down is safely inside that. The outputs
(pins 18 and 19) are line level, about 1 V RMS at full scale.

Keep the volume low for the first test. The effects run at their default settings and the overdrive can be loud.

## Flashing

You need `pedalboard.bin`. It can be built from the repo (`make -j8 PEDALBOARD=1` in `Software/GuitarPedal`,
which needs the ARM toolchain from upstream's README), or you can be given a ready-made copy.

Put the Seed in its bootloader (hold BOOT, tap RESET, release BOOT), then either:

- upload `pedalboard.bin` with the Daisy web programmer, or
- run `make program-dfu PEDALBOARD=1` (needs `dfu-util`).

## Test steps

Do these in order and change one thing at a time. Stop at the first step that doesn't work.

1. **Power only.** Plug in USB with the audio unplugged. Nothing should get warm and no LED should be lit.
   (All five effects start switched off.)
2. **One switch, one LED.** Press footswitch 1. LED 1 should light and stay lit. Press again and it goes out.
   Repeat for 2 to 5. If an LED never lights, check its direction (long leg towards the resistor) first.
   (At power-up the sound fades in over about a tenth of a second, to hide any thump. Effects fade in and out over
   about 50 ms when you switch them, and re-ordering dips the output for about 12 ms.)
3. **Audio passes.** Connect the line-level source and the speaker, with the volume low. You should hear the
   source clean with all LEDs off.
4. **Effects.** Switch each on in turn and listen: 1 compressor (subtle), 2 overdrive (obvious), 3 chorus,
   4 delay (repeats), 5 reverb (tail). Switching should be free of clicks.
5. **Jog wheel, selecting.** Turn the wheel a click. The selected slot's LED should flash for about two seconds.
   The first turn after a pause only wakes the selection. Turn again to move along the row.
6. **Jog wheel, moving.** Select slot 2, then press the wheel in and turn. The overdrive should move along the
   row. Footswitch 3 should then switch the overdrive, since the switches belong to positions. An effect that was
   on stays on when it moves.
7. **Leave it running** for 10 minutes with everything switched on. Note any crackles, dropouts or heat.
8. **Read the CPU load.** The firmware prints the audio processing load twice a second over the USB cable, as
   `cpu avg 23.4% max 31.0%`. Open the Daisy web serial monitor (or any serial terminal, e.g. PuTTY on the
   port the Seed appears as) with the Seed connected by USB. Note the numbers with all effects off, then with
   each effect on alone, then all five on. Under about 80% is comfortable. Near 100% the audio will crackle.
   `max` is the worst single block since power-up, so it only goes up. Power-cycle to reset it.

## What to tell me

Which step failed and what you saw. If audio breaks up with several effects on, say which ones, because that
tells us how much processing the Seed has left. Include the step 8 load numbers if you can.

## Seed 3

The Seed 3 datasheet lists its audio codec as the TAC5242. The libDaisy copy in this repo knows three older codecs
(AK4556, WM8731 and PCM3060) and doesn't mention the TAC5242. Forum reports say existing firmware runs on the Seed 3,
but I haven't confirmed that or how. If there is no audio after flashing but the LEDs and switches work, the likely
fix is a newer libDaisy and a rebuild.

Other facts from the datasheet that affect this build:

- The Seed is 51 x 18 mm with its pin rows 15.24 mm (0.6 inch) apart. On a breadboard it fits across the centre
  channel using columns c and g, which leaves four free holes on each pin's strip.
- Power can come in through the USB-C port, or through VIN at 4 to 17 V (so 9 V works directly). Both inputs are
  reverse protected and can be connected at the same time.
- All pins except D17, D18, D21, D22 and D23 tolerate 5 V. The jog wheel uses D21 to D23, so keep it at 3.3 V. Footswitches 2 and 3 are on D18 and D17, which is fine because they only connect to ground.
