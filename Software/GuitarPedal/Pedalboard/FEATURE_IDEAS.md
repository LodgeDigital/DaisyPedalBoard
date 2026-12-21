# Feature ideas

Ideas we have talked about and not built. Nothing here is a commitment. Move an item to the README's
"Not done yet" list when we decide to build it.

## Screen and controls
- **Play mode.** Decided against (2026-12-21): no touch lock while playing. See PROJECT_NOTES.md, Touchscreen UI plan.
- **Preset name overlay.** Now part of the UI plan, with set lists, back-one hold and tuner hold: see PROJECT_NOTES.md, Touchscreen UI plan.
- **On-screen keyboard** for naming presets: now in the UI plan (PROJECT_NOTES.md).
- **Press-feedback LED** on the preset switch (a brief flash on each click). Left off the drawings for now.
- **Startup logo animation.** Needs artwork (a vector file with a transparent background is best). The logo
  would live in the Seed's flash chip and be animated by the display's own graphics hardware.
- **Jog wheel.** Kept for the breadboard stage, probably dropped if the touchscreen works well in testing.
  Possible smaller role: one knob that only fine-tunes the setting selected on the screen.

## Sound
- **Wah and expression pedal input.** Stereo 6.35 mm jack, firmware setting to reverse polarity and calibrate
  the heel and toe positions. Pedal still to be chosen.
- **Delay and reverb tails.** Decided 2026-12-21: they ring out when switched off. Today the code still cuts them.
- **Power-on and power-off thump.** Output stays silent until startup finishes. A muting relay only if the bench
  test shows a thump the software can't hide.

## Presets and connectivity
- **Presets.** Save and recall effect order, on/off state and settings in the Seed's flash memory. Write only
  when the user asks to save, never continuously.
- **Phone control over Bluetooth** for naming and editing presets, using a small ESP32 module on the spare
  serial pins (D13 and D14). The Seed has no radio of its own.

## Possible upgrades
- **microSD card slot.** The Seed 3 has a card interface (pins D1 to D6; the simpler 1-bit mode needs D4, D5, D6 only)
  and its datasheet gives wiring guidance. Presets are tiny and fit in the Seed's flash, so the card is not needed for
  them. It would help with moving presets to and from a computer, large files such as amp or cabinet captures, longer
  startup animations and firmware updates from the card. Needs a slot on the case, pull-up resistors on the data
  lines and short wiring on the PCB. D1 to D6 are kept free for it.
- **Addressable LEDs** (one data pin, level shifter, driver code) so each effect keeps its own colour. V1 uses plain
  LEDs with colours tied to positions.

## Build and hardware
- **Clear screen cover.** Thin polycarbonate or acrylic over the window. Touch through it has to be tested.
- **Larger cap for the small footswitch plungers** if the Cenpek switches feel fiddly. An easy printed part.
- **Lid, handle and screen protection** beyond the recessed frame. Deferred.
