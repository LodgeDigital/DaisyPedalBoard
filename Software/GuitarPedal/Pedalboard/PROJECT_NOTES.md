# Project notes: decisions, pin map and test log

A running record so nothing is lost between work sessions. Newest facts win; correct this file when something changes.

## What this is

A multi-effects guitar pedal for Eli, built round a Daisy Seed 3. Five effect slots shown on a 7.84" 1280x400 capacitive touchscreen
(BuyDisplay ER-TFTM0784-2, arrived and working on the bench 2026-12-21), five stomp switches, two more preset stomp switches either side of the screen (back, forward),
five 5 mm LEDs. Based on bkshepherd and GuitarML DaisySeedProjects code. Hobby project: vendor and demo code is reused freely.

## Decisions

- Whole pedal runs on **5 V (USB-C)**, not 9 V.
- Five slots. Footswitch N toggles whichever effect sits in position N. The board starts with the preset called STANDARD (v0.14 below; the code calls it the Startup preset).
- Default lineup (`LINEUP=0`, what STANDARD is first made from): Compressor, Overdrive, Metal, Delay, Reverb (Anthony, 2026-12-23). `LINEUP=1`: Overdrive, Boost, Chorus, Delay, Reverb.
  Boost goes after overdrive.
- Plain 5 mm LEDs for V1, **all five red** (Anthony, 2026-12-23; the breadboard list of five colours is history). Addressable LEDs may come later.
- Controls on the real pedal: the **touchscreen is the primary way to set up a preset** (lay out the up to five pedals in order, drag to
  reorder) and to set its knobs. No pots on the real pedal.
- **No jog wheel (Anthony, 2026-12-22).** In use the touchscreen did everything it was for. Its place on the case, right of the screen, goes to a
  second preset footswitch. Older entries below that mention the wheel are history.
- Effects are chosen from a menu compiled into the firmware (no runtime plugin loading, unlike the pi-Stomp). Order and on/off change while playing.
- Bench power for playing: power bank USB-A to the screen cable, power bank USB-C to the Seed (C-to-C cable). Laptop only for flashing.
- Mono signal path: guitar into audio in LEFT (pin 16), amp from audio out LEFT (pin 18). Right channels unused. Verified working on the bench (2026-12-19).
- Input buffer built and working on the breadboard (see "Input buffer as built"): MCP6022-I/P op-amp follower with 2 x 100 kohm bias. **MCP6022-I/P arrived 2026-12-19.** AGND must be tied to DGND for audio.
  Powered from **pin 38 (3V3D), not pin 21**: on the bench pin 21 (3V3A) read 4.08 V, while pin 38 read 3.19 V. Chip rated 2.5 to 5.5 V, but
  powering it from 3.3 V keeps its output within the Seed's audio input range. Step 1 passed (pin 8 = 3.19 V, pin 4 = 0 V). Pin 1 is the dot (lower-left when the text reads upright).
- Display module is the **pin header, 4-wire SPI** version (not the ZIF flat cable). Controller chip is an **LT7683** (marked 2435-L02),
  although the vendor datasheet says RA8876. Bring-up passed all five stages on 2026-12-21: see "Display bring-up results".
- Effect menu (decided 2026-12-21): everything already tested, all tone and drive, all modulation, all time-based, the pitch effects
  (Pitch Shifter, PolyOctave, SciFi), Looper, Tuner and Metronome, and CloudSeed if CPU allows. Left out: amp modelling (NAM), Scope,
  instrument effects, Pluck Echo (not built by default, failed to link), Reverb-Delay (name clash with Delay), Dattorro Reverb (GPL-3, off by default).
- Stomp switches: Cenpek momentary, 12 mm thread, two terminals, normally open. Plunger cap may need to be larger (FEATURE_IDEAS.md).
  The switches were measured with callipers earlier and the enclosure drawings were adapted from that: switch holes are Ø12.5 mm,
  and the body depth was checked and fits under the top with enough clearance. The exact calliper figures were not written down.
  Lug length, bracket size and lug spacing are still not measured (not needed for the bench build).
- Enclosure: see Hardware/Enclosure/README.md.
- Main board circuit: draft 0.1 in Hardware/MainBoard (2026-12-23), not built. It needs firmware that sets D4 high to power the screen.
- PCB later (JLCPCB, assembled). Keep microSD as a possible upgrade (the display plan currently uses pins D1 to D3, so a card would need other pins).

## Pin map (flashed and verified on the bench)

Seed with USB on the left: top row pins 40 to 21 left to right, bottom row pins 1 to 20 left to right.

| Function | Seed pins |
|---|---|
| Footswitches 1 to 5 | D19, D18, D17, D16, D15 = pins 26, 25, 24, 23, 22 (to ground, internal pull-ups) |
| LEDs 1 to 5 | D28, D27, D26, D25, D24 = pins 35, 34, 33, 32, 31 (330 ohm resistors) |
| Preset forward switch (right of the screen) | D0 pin 1 (to ground, internal pull-up) |
| Preset back switch (left of the screen) | D23 pin 30 (to ground, internal pull-up) |
| Foot pedal | D21 (pin 28) |
| New circuit board only | D4 (pin 5) switches the screen's power on; D22 (pin 29) reads the battery level; VIN (pin 39) takes 5 V. The firmware doesn't use D4 or D22 yet |
| Picture of all 40 pins | `Hardware/MainBoard/seed_pinout.png`, drawn and checked against the board by `build_pinout.py` |
| Ground rail | pin 40 |

**Avoid D29 and D30 (pins 36 and 37) for outputs.** They did not drive an LED on the bench. Cause unknown, not being investigated.

Not 5 V tolerant: D17, D18, D21, D22, D23. Pin 38 is 3V3D (always 3.3 V). Pin 21 is labelled 3V3A but read 4.08 V on the bench: do not rely on it.

Display pins (verified on the bench 2026-12-21): LT7683 RESET D5, CS D7, SCLK D8, MISO D9, MOSI D10; SSD2828 CS D6, RST D13, SDI D1, SCLK D20;
GT911 SCL D11, SDA D12, RST D2, INT D3; backlight D14. D4 is free. Wire-by-wire table in "Display bring-up results".
D20 is now the SSD2828 clock, so the expression pedal planned there needs another pin: D21 (pin 28), free since the jog wheel went, can read
an analogue voltage. Coded 2026-12-22 (step 8), not wired yet.

## Test log

- All five switch and LED pairs toggle, using the real Cenpek switches (2026-12-15).
- CPU with all five effects on: about 52% average, 59.6% max (no audio input connected yet). Idle: 2.7%.
- Jog wheel works on the final wiring. **Direction is reversed: anticlockwise moves the selection right.** Not yet flipped in code.
- Audio through the whole chain works: guitar, buffer, Seed, amp (2026-12-19). Overdrive (switch 2) gives obvious distortion, reverb (switch 5) and delay audibly work.
- CPU with audio, default lineup (average / max): idle 2.7 / 2.8; compressor 6.2 / 6.5; overdrive 8.1 / 8.5; chorus 10.1 / 10.7; delay 21.4 / 23.5;
  reverb 17.0 / 23.6; all five on 52 / 57. About 40% headroom under the 80% target. Costs add up as expected. This is audio load only; re-measure when the screen is running.
- Noise: a quiet high-pitched whine while powered from the laptop USB almost disappeared on a power bank, so it was a ground loop through the laptop, not the pedal.
  Run the pedal from a phone charger or power bank, not a laptop.
  2026-12-21: on the power bank via USB-C a faint whine remains. Overdrive about doubles it, compressor raises it slightly, chorus and reverb
  change its tone, delay changes nothing. So it enters before the effects (input, breadboard wiring or supply), and the effects just amplify
  or colour it. Expect the PCB (short tracks, filtered VIN, star ground) to fix most of it; recheck then. A floating (unplugged) input socket is noisier than with a guitar plugged in, which is normal.
- Not yet tested: plain press of the jog wheel, press-and-turn carrying an effect, lineup 1 firmware.
- Display bring-up stages 0 to 4 all pass (2026-12-21). Details below.
- Pedal firmware now drives the screen (2026-12-21): Pedalboard/screen.cpp (driver from DisplayBringUp) and
  pedal_view.cpp (five slot boxes, name, ON/OFF, jog selection outline, CPU readout). Retries the screen every 2 s until it answers. Touch not used yet.
  Bench 2026-12-21: works, switches show on screen. Idle 3%, all five on 51% CPU (2.7% and 52% before the screen), so drawing costs the audio nothing.
  Redrawing the CPU twice a second caused an audible pulse (SPI coupling on the breadboard); redrawing only on a change, at most every 2 s, made it much quieter.
  Touch added (untested): tap a box to toggle it; touch one box and lift off over another to move that effect there. GT911 polled
  over I2C every 25 ms from the main loop: audible as a steady buzz on the breadboard (bench, 2026-12-21). Now read only after the panel's
  INT pulse (D3 = PC9, EXTI9_5 interrupt, either edge), plus every 25 ms while a finger is down. Bench 2026-12-21: buzz gone, tap and
  drag both work, idle CPU still 3%. Only the original faint whine remains (breadboard, see Test log).
- Board view with knobs (2026-12-21): cards drawn with the controller's rectangle and circle engine (circle = reg 0x76 0xC0,
  centre 0x7B-0x7E, radii 0x77-0x7A; untested on the LT7683). Each card: LED, first 4 parameters as knobs, name band, grooved footplate.
  Tap a knob: slider bar over the title (drag, - / +, jog wheel 1% per click; DONE, jog press or 5 s idle closes). Knob values go to the
  effect through a queue applied in the audio callback. Shaded bitmap pedals (QSPI + BTE) still to come.
  Bench 2026-12-21: works well (circle engine OK on the LT7683). Anthony's changes: tap-to-switch only from the name band down;
  the white jog outline shows only while the jog wheel is in use (2 s after a turn), not all the time.
  Fix: touch toggles sometimes bounced (on then straight off). Cause: a 'no new report' read was taken as 'finger lifted'. Now only a ready
  report with 0 fingers (or 300 ms with no report) counts as a lift. Card redraws now go to an off-screen page and are copied to the
  screen with the BTE (canvas 0x50-0x53, BTE 0x90-0xB4, memory copy with ROP 0xC2), so a pedal changes at once. Both confirmed on the bench;
  OFFSCREEN=0 builds the old direct drawing.
- Choosing effects with reels (2026-12-21, untested): the whole effect menu is now in the firmware (effect_menu.cpp, in groups Drive,
  Tone, Modulation, Time, Pitch, Tools). Swipe a pedal card up or down: one effect per 50 px, the name band shows the group and the
  candidate in its colour. Effects already in another slot are skipped; Empty sits between the end and the start. Let go: the effect is
  assigned (RequestAssign) and starts off. Sideways drag still moves a pedal, taps still toggle and open knobs. CloudSeed runs standalone.
  Memory with the whole menu: SRAM 75.6% (371,436 B), SDRAM 71.8%. Bin: pedalboard_reels.bin. Check CPU with pitch and CloudSeed.
  Bench 2026-12-21: hard to pick an effect, and after a while touch stopped completely (footswitches still worked).
  Likely cause: an I2C read failure was never treated as a lift, so the code waited for a finger forever, and an uncleared GT911
  report stops its INT pulses. Fix (pedalboard_reels2.bin, untested): failed reads count towards the 300 ms lift timeout; 3 failures
  in a row restart touch (TouchStart); a single status read every 5 s when idle catches a missed pulse. Reel now stays open after
  you let go (more swipes carry on, 40 px per step, 20 px to start), the jog wheel turns it and a press confirms; it goes in 1.5 s
  after the last move or on a tap. Footswitch redraws no longer paint over the reel preview.
  Bench 2026-12-21 (reels2): better but still slow and hard to pick. Anthony's idea, now built (pedalboard_picker.bin, untested):
  reels removed. Hold a finger still on a card's name band for 0.6 s: a full-screen picker opens ("SELECT PEDAL FOR SLOT n"),
  8 x 4 tiles of every effect in menu order plus EMPTY, colour strip and group on each, current effect framed white, effects in
  other slots greyed ("IN SLOT n") and not pickable. Tap a tile to put it in (starts off), CANCEL or a jog press closes. Touch
  recovery from reels2 kept.
  Bench 2026-12-21: picker took about 9 s to appear (each letter = many rectangles, each rectangle 12 register writes over slow
  SPI). Fix (pedalboard_picker2.bin, untested): fill colour/corner registers are only rewritten when they change; the picker is
  pre-drawn a tile at a time while idle into spare controller pages (2 = tiles, 3 = greyed tiles), and the board is saved to
  page 4 while the picker is open, so opening and closing are just BTE copies. screen::DrawToPage / CopyRect added.
- Effect menu trimmed (Anthony 2026-12-21): CloudSeed, SciFi and SpctDelay removed (too heavy on CPU). 28 effects left.
  Memory now SRAM 66.0%, SDRAM 56.3%. Not yet measured and possibly heavy: GranDelay, PolyOctave, Pitch, IR (1024-tap FIR, about
  50 M multiply-adds a second). Bin: pedalboard_picker3.bin.
  Bench 2026-12-21, each on its own: GranDelay 16%, PolyOctave 36%, Pitch 11%, IR 22%. IR = 2 unnamed cab captures (Rhythm, Lead), 1024 taps.
  Anthony 2026-12-21: IR (cab sim, doubles up with a real amp) and PolyOctave (36%) removed too. 26 effects left. Bin: pedalboard_picker4.bin.
  Looper, Metronome and Tuner removed from the menu too (Anthony 2026-12-21; the tuner opens from a hold of a preset switch,
  so it will need its own tuner instance then). 23 effects + EMPTY = 24 tiles, picker now 6 x 4 with a 16 x 32 font (FONT_LARGE,
  tools/make_font.py). Memory: SRAM 63.1%, SDRAM 22.0%. Bin: pedalboard_picker5.bin, layout preview picker_preview.png.
  "IN SLOT n" on greyed tiles now white (Anthony), name stays grey. Bin: pedalboard_picker6.bin.
  Bench 2026-12-21: picker fast now and easy to read, but holding the name band was unreliable and not obvious. Anthony chose
  option A of three mockups (/mnt/project-files/ui-options/): a grey CHANGE button with a down arrow over each pedal in the
  top bar (y 10-56) opens the picker; the hold is gone. Title text left the bar (it is on the splash); the CPU readout moved
  to small text under the last pedal. Bin: pedalboard_change_buttons.bin.
  Then Anthony (2026-12-21): choose all five in one visit instead. Built (pedalboard_choose5.bin, untested): top bar = title +
  one CHOOSE PEDALS button. Picker "CHOOSE UP TO 5 PEDALS" opens with the board's pedals already chosen; tap to choose (white
  frame + number badge in tap order), tap again to drop (later ones renumber), CLEAR tile drops all, DONE / CANCEL (or jog press).
  DONE sends SlotBoard::RequestLineup (new command, one dip): kept pedals keep on/off state, new ones start off, left-out ones
  switched off; host test added (all SlotBoard tests pass). Drag to reorder on the board still works.
  Anthony 2026-12-21: CLEAR tile replaced by a RESET button between CANCEL and DONE (drops every choice). Fewer than five
  are spread with gaps: 1 -> slot 3, 2 -> slots 2 and 4 (he said "2 and 3"; 2 and 4 used as the symmetric reading, to confirm),
  3 -> 1, 3, 5; 4 -> 1, 2, 4, 5. Empty slots are drawn as bare board (nothing). Bin: pedalboard_choose5_v2.bin.
- No dimming (Anthony 2026-12-21): off pedals look the same as on ones, like real pedals; only the on-screen LED and the
  footswitch LED show on/off. Bin: pedalboard_no_dim.bin.
- Shaded pedal artwork (Anthony 2026-12-21, APPROVED v2 look): tools/make_pedal_art.py renders the cards (painted body with
  sheen and bevel, black name plate set into the body with rivets, domed LED, knurled knobs, metal footplate with rubber pad).
  Mockups in /mnt/project-files/artwork/. In the firmware: see "Pictures in the firmware" below.
  LED made as bright as possible (glow, full red dome, white-hot centre); knob labels now a 9 x 18 font (FONT_LABEL), max
  6 characters with a short-name table. Bin: pedalboard_labels.bin.
  Realistic pass APPROVED by Anthony 2026-12-21 22:14 ("perfect", no other image AI needed): make_pedal_art.py now models
  each part as a height map with colour and shine, lit from the top left (diffuse + gloss, ambient occlusion, cast shadows).
  Mockup: /mnt/project-files/artwork/board_mockup_v4_realistic.png.
- Pictures in the firmware (2026-12-21, first bench build pedalboard_pictures_v1.bin, not yet tried): the Seed draws each
  pedal itself. pedal_art.cpp is the C++ port of make_pedal_art.py (same height maps and lighting; 9 MB scratch in SDRAM);
  lettering comes from pedal_art_text.h (anti-aliased name and label masks plus body colours, generated by
  `python3 tools/make_pedal_art.py . text`). Host check: tests/pedal_art_preview.cpp draws all 23 as a contact sheet
  (artwork/seed_drawn_pedals.png), matching the mockups. Each picture is drawn the first time its pedal is shown, sent at
  SPI /4 (bench: /64 7.8 s, /8 1.1 s, /4 0.63 s, /2 0.39 s per picture, all read back clean) and kept in screen pages 5..9
  (five per page); the other pedals are drawn in the background after 2 s with no touch. Cards are a block copy; knob
  pointers (white dots), the knob ring, the lit LED and the slot number are drawn live. Footswitches and audio are never
  held up (callback); touch waits while a picture is being drawn. Draw and send times show under the first pedal.
  Bench v1 (2026-12-21): draw 4.5-5.8 s per pedal on the Seed, send 0.635 s. v2 (pedalboard_pictures_v2.bin): each
  part only works on the pixels near it and the vertical blur runs row by row (2.7x faster on a PC, same look), and
  finished pictures are saved in the QSPI flash (offset 4 MB, 36 x 4 KB per picture, 8-byte tag = magic + hash of name,
  labels and kArtVersion), so each is drawn once; later starts just load and send. Bump kArtVersion when the look changes.
  Restart: load 0 ms, send 0.635 s. Then (Anthony OK) timing line removed and pixel sends moved to SPI /2 (about
  0.39 s per pedal, about 2 s for the board): pedalboard_pictures_v3.bin. Back to PS_4 in screen.cpp if speckles appear.

## Input buffer as built (breadboard)

MCP6022-I/P, dot = pin 1 (lower-left with the writing upright; pins 1 to 4 along the bottom left to right, pins 8 to 5 along the top left to right).
- Pin 8 to 3V3D (pin 38 strip). Pin 4 to the ground rail. Pins 5 to 7 (second op-amp) unused.
- Bias: two 100 kohm resistors from 3V3D to ground, midpoint about 1.4 to 1.6 V. Midpoint feeds pin 3 through 1 Mohm.
- Input: socket tip, through a 1 uF ceramic (marked 105), to pin 3. Socket sleeve to the ground rail.
- Follower: pin 1 linked to pin 2. Pin 1 measured 1.58 V.
- Output: pin 1, through a 10 uF ceramic, to Seed pin 16 (audio in left). Pin 17 (audio in right) is empty.
- Seed pin 18 (audio out left) to the amp lead tip, lead sleeve to ground. Seed pin 20 (analog ground) tied to the ground rail.
- Powered from 3V3D, not 3V3A: pin 21 read 4.08 V on the bench.

## Display bring-up results (2026-12-21)

Wiring, screen header JP1 pin to Seed physical pin (count screen pins from the corner printed "1"/"2"; odd pins on the row nearest the board edge):

| Screen pin | Signal | Seed pin |
|---|---|---|
| 1 | Ground | ground rail |
| 3 | 5 V from a cut USB-A cable on a power bank (red core; braid to ground rail) | none |
| 5, 6, 7, 8 | LT7683 CS, MISO, MOSI, SCLK | 8, 10, 11, 9 |
| 11 | LT7683 reset | 6 |
| 14 | Backlight | 15 |
| 31, 32, 34, 35 | SSD2828 CS, reset, SDI, SCLK | 7, 14, 2, 27 |
| 37, 38, 39, 40 | GT911 reset, SDA, SCL, INT | 3, 13, 12, 4 |

- **Power:** the screen runs from its own 5 V supply (power bank, measured 5.13 V) with grounds joined. Order: flash with the power bank
  unplugged, then plug the power bank in, then press RESET. If the Seed starts before the screen has power, stage 4 setup fails (fast LED blink).
- **Flashing the display programs:** they run from internal flash, so use the chip's own bootloader: unplug USB, **hold BOOT while plugging USB in**,
  release, then flash.daisy.audio, File Upload, "DFU in FS Mode". This overwrites the Daisy bootloader. Restored 2026-12-21: Daisy bootloader v6.4 (flash.daisy.audio Bootloader section, from the chip's own bootloader), then pedalboard.bin
  (LINEUP=0) via the Daisy bootloader. Footswitches, overdrive and reverb confirmed working. Re-do these two steps after any display test program.
- **Picture:** sharp, no flicker, no dead pixels, colours correct. Landscape was mirrored left to right with `LANDSCAPE_ROTATION 0`; **2 is correct** (now the default).
- **Touch (GT911):** product ID 911, already landscape (X max 1280, Y max 400), 5 touches. Corners read (5, 15), (1246, 16), (14, 392), (1250, 386).
  Two fingers report n = 2. With the picture fixed, taps land directly under the finger. `TOUCH_SWAP_XY` stays 0.
- **Module dimensions (datasheet p. 9, touch + pin header version):** board 221.8 x 71.8 x 1.6 mm, parts up to 4.5 mm above the board.
  Mounting hole centres 215.8 x 65.8 mm (3.0 mm in from each edge), holes measured about Ø3.0 with callipers, so use **M2.5** fixings.
  Touch glass 210.0 x 70.0 mm, active area 190.08 x 59.40 mm. Still to measure: how far the header pins stand above the board.

## Memory budget (test build with the whole effect menu, 2026-12-21)

- Internal RAM for code: about 340 KB of 480 KB (69%). SDRAM: about 48 MB of 64 MB (72%). QSPI flash: unused, about 7.9 MB free.
- UI estimate: a hand-written UI using the LT7683 drawing commands needs roughly 30 to 80 KB of code and almost no SDRAM (the controller holds the frame).
  LVGL would probably need 150 to 250 KB and would not fit. Full-frame pushes over SPI take about 0.2 s, so draw only what changes.
  If code space runs out, the program can run from QSPI flash (slower).
- CPU not yet measured for the pitch effects or CloudSeed, or with the screen running.

## How to flash and monitor

- Build: `cd Software/GuitarPedal; make clean; make -j2 PEDALBOARD=1 LINEUP=0` (or `LINEUP=1`), file at `build/pedalboard.bin`.
- Flash at flash.daisy.audio in Chrome or Edge: File Upload tab, choose the file, Flash, pick "DFU in FS Mode".
  Enter the bootloader by tapping RESET, then pressing BOOT while the LED pulses. Windows needs the Zadig WinUSB driver (already installed).
- Serial monitor: serialmonitor.org (close the flash tab first). The Seed appears as "Daisy Seed built-in". It prints `cpu avg X% max Y%` twice a second.

## PCB: screen connection (revisit when PCB work starts)

The prototype screen is the same module that goes in the finished pedal. The PCB therefore needs a female header socket that matches the
module's pin header (4-wire SPI, pin header version).

Header is two rows of 20 (JP1). Mounting holes: see "Display bring-up results". Still to measure: how far the header pins stick out.

The socket position decides where the PCB sits behind the screen, which affects the enclosure (bezel, support post), so check the measurements against the CAD before locking the PCB.

Design points:
- Vibration: a plain header can work loose on a stomped pedal. Fix the module to the PCB or case with standoffs and screws, so the header carries signals and not weight.
- Assembly: JLCPCB placement suits surface-mount parts. Through-hole sockets often cost extra, so plan to hand-solder the socket and leave it off the assembly order.
- Noise: keep the screen's power and signal tracks short and away from the audio input. Forum reports mention noise problems after connecting the screen.

## Touchscreen UI plan (decided 2026-12-21)

Mock-ups of every screen, drawn at the real 1280 x 400 size: https://claude.ai/artifact/TpNsi2M4dxrSXj25GSv63G
(screens 15, 13, 9 to 12 are the current design; earlier screens show the thinking). Eli will try the demo and timings may change.

**Look.** Board view is home: five pedals side by side in footswitch order, drawn in a shaded compact-pedal style (screen 15):
coloured metal body, a row of up to 4 shaded black knobs with labels, black name band, grooved footplate, glowing red LED.
Classic colours (yellow overdrive, light blue chorus, white delay...). Our own lettering, no Boss logos or model names.
A switched-off pedal is drawn darker. The case LEDs are all red in V1, so the pedal colours live on the screen only.

**Knobs.** Each pedal card shows its main 4 controls. Tap a knob: a slider bar drops over the top of the screen (drag, tap - / +,
or tap - / +); the knob gets a white ring. Done, or a few seconds idle, closes it. Pedals with more controls (Delay has 12)
have a round expand button in the top right corner (Anthony chose it from three, 2026-12-22): a page with every knob of that pedal at once, the slider staying along the top.

**Building a preset (screen 13).** Each slot is a reel: swipe up or down to click through the effect list (grouped by type, plus Empty).
Effects already used in another slot are skipped (each effect object can only sit in one slot). The sound changes only when a reel stops.
Clicking from one effect to the next is fine; no smooth spinning needed.
Moving a pedal: hold and drag; the others slide along (current SlotBoard RequestMove). Swapping (screen 14) is parked until tried in use.

**Presets.** Up to five pedals plus every knob value and on/off state. Named with an on-screen keyboard (screen 10, up to 20 letters).
Stored in their own flash area with a format version number, so reflashing the firmware does not wipe them and newer firmware can read older presets.

**Set lists (screens 11, 12).** A set list (a gig) is an ordered list of songs; each song points at a preset, so one preset can serve several songs.
"Start this gig" makes the preset switch step through that gig's songs. With no gig running it steps through all presets.
Stops on the last song ("End of set") rather than looping.

**Preset switches (Anthony, 2026-12-22; pedalboard_two_switches_v1.bin, then tuner_v1.bin; bench: both switches work).** Replaces tap = next, hold = back.
- Right of the screen: forward one. Left of the screen: back one. They act when let go, because holding either one opens the tuner.
- The next song or preset name shows full screen at once. Keep pressing to skip on. 1 s after the last press the sound changes and the
  pedals reappear.
- On the END OF SETLIST page each switch works the button on its side: left RESTART, right EXIT.
- **Tuner (tuner_v1.bin, bench: works, needle calmed in step 9):** hold either switch for 3 s (Anthony: two switches together is too hard to press standing
  up). Covers the screen, output silent; a tap of either switch, or of the screen, closes it. The slot switches do nothing meanwhile.
  tuner.cpp is our own code, not the Q-library tuner module: the callback only filters and stores the guitar, the main loop works out
  the pitch 20 times a second. On made-up strings, low B to high E 12th fret, it is within 1.2 cents. The "too quiet" level (kQuietest) is a
  guess to set on the bench. Green within 3 cents.

**Presets, first part (built 2026-12-21, pedalboard_presets_v1.bin, not yet bench-tested).** preset_store.cpp keeps up to 64
presets in QSPI from 0x7C0000 (one 4 KB sector each: magic, format 1, name, effect names, on/off mask, raw values of up to 16
params per pedal). PRESETS button in the top bar opens a 4 x 4 page: tap a preset to load it, SAVE NEW (named "Preset n"
until the keyboard exists), UPDATE (save over the one last loaded), CANCEL. The loaded preset's number and name show in the top
bar. Preset switch on D0 (pin 1, to ground): tap = next (wraps), hold 1 s = back one, name full screen, sound changes 1 s after
the last step (SlotBoard::RequestPreset applies the on/off states). Then (Anthony): the stepping name fills the screen
(large font up to 5x), and the preset name replaces "MULTI BORKER 5000" in the top bar. Naming (presets_v3.bin): SAVE NEW
opens an on-screen keyboard (capitals, digits, space, delete; empty DONE keeps "Preset n"); RENAME renames the loaded one.
Page reworked after Anthony found it confusing (presets_v4.bin, not yet bench-tested): tap a
preset to load it; each has an EDIT button for RENAME, REPLACE (save the board over it) and DELETE, the last two needing a second tap.
Top bar: SAVE BOARD AS NEW (keyboard first, nothing saved on CANCEL), BACK, and PAGE n OF m (12 to a page). Deleting leaves a
gap in flash that the list skips. tests/presets_test.cpp runs the store on a pretend flash chip and draws each screen as a picture
(`sh tests/run_tests.sh FOLDER`).

**Set lists (built 2026-12-21, setlists_v1.bin, Anthony: "working well").** The PRESETS page has two tabs, PRESETS and SET LISTS.
Tap a set list to start it (loads song 1), EDIT to build it: tap presets on the left to add them in order, tap a song on the right
to choose it, then EARLIER, LATER or REMOVE; with a song chosen, added presets go in after it. The same preset can appear more than
once. While one runs, the preset switch steps through its songs, stops at each end, and the top bar shows the set list
and song number; STOP SET LIST goes back to stepping through all presets. A restart forgets which one was running.
After the last song an END OF SETLIST page stays up until RESTART SETLIST or EXIT SETLIST (Anthony's design, setlists_v2.bin); EXIT is
highlighted and a press of the preset switch does it too (since 2026-12-22 the right one; the left one restarts), except in the first 0.5 s, so fast tapping can't overshoot.
set_store.cpp: up to 12 set lists of 40 songs in QSPI from 0x7A0000, one sector each. Songs hold a preset's sector number, which never
changes, so renaming carries through; deleting a preset takes it out of every set list first. flash_list.h is the storage code
presets and set lists share. Songs have no names of their own yet; they show the preset's name.

**Smooth text (built 2026-12-21, smooth_text_v1.bin).** The jagged letters were ours, not the display's font chip
(we don't use it): small 1-bit bitmaps, multiplied up for the big sizes. screen_text.cpp now draws each letter from its outline
(screen_font.h, made by tools/make_font.py) with soft edges at any size, and sends the line of text as one picture at SPI /2. Text calls
take the background colour they sit on, to blend with. Only the tiny slot number on the pedal pictures keeps hard edges. The outlines are
smaller than the old bitmaps, and one picture per line should be quicker than a rectangle per row of every letter (not measured).
Anthony on the bench: "the fonts all look great now".

**Preset switch presses can't get lost (built 2026-12-21, switch_fix_v1.bin, bench-confirmed by Anthony).** Anthony found the first press in a
running set list did nothing. The main loop watched the switch, and it is busy for over half a second at a time while the other pedals'
pictures load after start-up, so a quick tap then was never seen. preset_switch.h now notes and times presses in the audio callback and
the main loop acts on them when free. Loading also waits 2 s after a press.

**Other decisions.** No touchscreen lock while playing (he has to crouch to reach it). Delay and reverb tails ring out when switched off:
SlotBoard keeps processing a switched-off delay or reverb with its input muted until the tail dies (built 2026-12-22).

**Startup splash (decided 2026-12-21).** The finished image is `assets/splash.png` (1280 x 400), shown as soon as the screen
powers up and kept up while the pedal pictures load. Left: "MULTI BORKER 5000" in white Bungee, with "For Eli, from a very proud Dad"
underneath in Inter. Right, 80 px in from the edge to match the text margin: a logo of five shaded compact pedals arranged as
petals, knobs pointing inward, no writing, in turquoise #178E94, green #49BB5B, pink #E159AE, red #EB2429 and orange #EF651D
(sampled from Anthony's photo of the compact-pedal colour range). Stored on the pedal as one picture (about 1 MB at 16-bit)
in the spare QSPI flash. `assets/splash_source.html` regenerates it (open in Chrome at 1280 x 400 and screenshot).
Both fonts are SIL Open Font Licence, so using them in the image needs no notice.

**Drawing plan.** The LT7683 has 16 MB of picture memory; one screen is 1 MB. Each pedal body is a pre-drawn picture (about 160 KB, 16-bit)
kept in the Seed's spare QSPI flash, copied into the controller's spare memory at power-up (about 1 s), then placed on screen by the
controller's own block copy in milliseconds. Knobs are small pre-drawn pictures at about 32 angles. Off pedals: a darker copy or the
controller's blend mode (try on the bench). Almost no Seed RAM used. Not yet tested on the hardware.

## PCB: power (decided 2026-12-21, design not started)

The pedal is USB powered, and the Seed cannot power the screen from its pins (found on the bench: the screen needs its own 5 V feed).
So the PCB takes 5 V in once and splits it, and the Seed is just one load on it.

Power budget at 5 V (worst case):
- Screen module: up to **630 mA** (datasheet IDD at 5 V, backlight included; module set for 5 V, J29 open). Dimming the backlight with pin 14 lowers it.
- Seed: roughly 100 to 200 mA (estimate, not in the datasheet; measure it).
- Five LEDs about 4 mA each, op-amp negligible.
- **Total about 0.8 A.** That is over the 500 mA a plain USB port promises, so the pedal needs a **USB-C socket with 5.1 kohm pull-downs on CC1 and CC2**
  and a charger rated **5 V, 2 A or more**. A laptop port is not enough (and caused the whine earlier).

Plan for the PCB:
- USB-C power-only socket, then a resettable fuse (about 1.5 A hold), a 5 V TVS diode, and bulk capacitance.
- **Screen branch:** 5 V straight to screen VDD (header pins 3 and 4), with a ferrite bead and 220 to 470 uF near the header. Wide tracks.
  **Fit** a high-side load switch on this branch, off by default (pull-down), driven by D4, so the firmware powers the screen up after the Seed is
  running and can switch it off and on again if it gets stuck (bench, 2026-12-22: a stuck screen ignored its reset wires; see step 11). While it is
  off, every signal wire to the screen must be held low, or the screen is half powered through them.
  That also matches the bench finding that the screen must have power before the Seed initialises it.
- **Seed branch:** 5 V to VIN (pin 39) through the datasheet filter (3.3 ohm 1/4 W or 1 mH, with 100 uF either side; drop is small at Seed current,
  VIN minimum is 4 V). AGND (pin 20) tied to DGND (pin 40) at one point.
- Ground: star the returns so the screen's current does not flow through the audio input ground. Keep screen power tracks away from the input buffer.
- The Seed's own USB stays usable for flashing and serial; its input is reverse protected and can be plugged in while VIN is powered.
- Firmware: until the load switch exists, wait (or retry) a few hundred ms before initialising the screen, since both power up together.
- Still to do: measure the real current of the Seed and of the screen at full and dimmed backlight.

**Rechargeable (Anthony, 2026-12-23).** The pedal gets an internal battery pack, so the power board has charging from the start. Circuit: Hardware/PowerBoard.
It replaces the USB-only plan above and below.

**Two boards (Anthony, 2026-12-23).** Jacks and power socket sit on the boards, at the back wall. A main board (jacks, Seed, input buffer) and a small
power board at the other end, to keep a later battery charger's switching noise away from the guitar input. The power board starts as USB only;
a battery version (ready-made protected pack, not loose cells) can replace it without changing the main board or the case. The Seed sits in
sockets, with test points, so that 5 V at pin 39 is measured before it goes in. Switches and LEDs are wired by Anthony. Layout: Hardware/Enclosure/README.md.

Flashing with the PCB power scheme:
- Flashing and the serial monitor only work through the **Seed's own USB-C socket** (the chip's USB FS pins, which are not on the header).
  So the planned **panel extension from the Seed's USB stays**, but as a data/flashing port, not the pedal's power input.
- Case therefore has two USB-C sockets: **POWER** (to the PCB, charger only) and **FLASH/DATA** (extension to the Seed).
  Anthony (2026-12-23): both on the back. FLASH is the round panel cable with a **screw cap**, left on except for firmware updates, so a charger
  isn't plugged in there by mistake. POWER is an ordinary USB-C panel socket. **To do in the CAD:** the rear wall still has the old DC socket cut-out
  (x = 300, 9.4 x 11.8); it becomes the POWER opening once the socket is chosen. The FLASH hole (x = 250, 15 mm) stays.
- Plugging the laptop into FLASH while POWER is in is fine: the Seed's USB input is reverse protected alongside VIN. Expect the laptop ground-loop
  whine while it is connected; unplug it to play.
- Flashing with only the laptop connected also works (the Seed runs from laptop USB), but the screen stays dark, since it is fed from POWER.
- Alternative if one socket is wanted later: a single USB-C on the PCB, with power to the split above and D+/D- passed to the Seed's socket by a short
  internal USB lead. More parts, one hole; decide when the PCB is drawn.

## Open questions (decide once the screen is here and the UI is being coded)

  Possible design: in the arrangement view, turn to select and press-and-turn to carry a pedal (as now); inside a pedal, turn changes the
  selected level; a plain press enters and leaves a pedal. The screen shows which view you are in. Both inputs call the same SlotBoard
  move function, and the board already queues moves, so a drag and a turn cannot collide.
- Should the effect menu ever become browsable or extendable without a reflash? (Not possible at runtime on the Seed; see Decisions.)

## Open items

- Measure CPU with the screen running, and for the pitch effects and CloudSeed.
- Start the touchscreen UI (plan above).
- Move the expression pedal off D20. Measure the display header pin height for the PCB socket.
- Measure the Cenpek switches for the enclosure.
- Feature ideas live in FEATURE_IDEAS.md.

## Effect ideas

- A Boss Metal Zone style effect (Eli uses one). Nothing in the repo models it. A one-slot test version now exists: MetalModule
  (Effect-Modules/metal_module.*), built into **LINEUP=2**: Overdrive, Metal, Chorus, Delay, Reverb. Chain: noise gate, tighten high-pass, three clipping
  stages, low shelf, swept mid cut (default scooped at about 630 Hz), high shelf, level. Parameters: Gain, Level, Low, Mid, Mid Freq, High, Gate.
  Tuned by ear only, not yet heard on the bench. Filter maths checked offline (stable, defaults give about -12 dB at 630 Hz, output peak about 0.4).
  Heard on the bench 19 Dec: sounded brilliant, CPU 6.9% avg / 7.2% max with the metal on (about 4% above idle). The noise gate closes quickly
  (release is fixed; could be slowed or given its own control). Tone ranges now follow the Boss MT-2: Low, Mid, High are each -15 to +15 dB
  (knob centre = flat), Mid Freq sweeps 200 Hz to 5 kHz; High shelf kept at 3.2 kHz because the 7 kHz fizz filter would hide a 10 kHz shelf.
  Defaults unchanged in sound (Low 0.66, Mid 0.1, Mid Freq 0.3565, High 0.66). No knobs yet, so these use the defaults until the screen exists.
  A neural amp (NAM) capture of a Metal Zone is another route, but it costs far more CPU.

## Working preferences

Direct corrections when something is wrong. One change at a time when testing, with the reasoning explained. Short replies (read on a phone).
Complete beginner with breadboards: baby steps. Cost-conscious: buy only what blocks the next test.
Ask before downloading files or widening network access. Personal projects stay out of the Kwirking org.


## Lineups for bench testing (build with `make PEDALBOARD=1 LINEUP=n`)
- 0 (default): Compressor, Overdrive, Metal, Delay, Reverb
- 1: Overdrive, Boost, Chorus, Delay, Reverb
- 2: Overdrive, Metal, Chorus, Delay, Reverb (Metal Zone style test)
- 3: Phaser, Flanger, Chorus, Metal, Reverb (modulation comparison; flanger depth 0.7 / feedback 0.6, phaser feedback 0.5 so they are easy to hear)
- 4: Compressor, Overdrive, Boost, Delay, Reverb (Parisienne Walkways style; levels set in pedalboard_main.cpp, untested by ear)
- 5: Overdrive, Boost, Chorus, Reverb, Delay (SRV Lenny style; chorus stands in for a Vibratone; reverb time 0.45 / mix 0.25 after he found it too washy)
- Chorus defaults raised for audibility: Wet 0.85, Depth 0.75, Feedback 0.4 (affects every lineup).
- Flashing tip: enter the Daisy bootloader with RESET, then tap BOOT while the LED pulses. Holding BOOT during RESET gives the wrong bootloader and the flasher says "incompatible binary".

## Stacked changes of 2026-12-22 (built while Anthony was out; none bench-tested yet)

Each .bin contains the ones before it. Flash in this order: pedalboard_tuner_v1, then
1. **pedalboard_step1_screen_restart**: `screen::Init()` holds both display chips in reset together first, then sets them up as from
   cold. An attempt to end the unplugging of the screen at each restart; the cause is a guess (the LT7683 still sending
   video while the SSD2828 is set up). **Bench, 2026-12-22: works**, about five
   restarts and a full power cycle with the screen left plugged in. Not enough when only the Seed loses
   its power: see step 11.
2. **pedalboard_step2_tails**: Delay, MultiDelay, TapeDelay, DualEcho and Reverb ring out when switched off (`SlotBoard::SetRingsOut`). They
   stop after 4 s of silence, or are faded out from 15 s. GranDelay is left out (its hold would never stop). They use CPU until
   they have finished. A preset change that takes the pedal off the board still cuts its tail.
   Bench, 2026-12-22: the delay rings out as intended; the reverb seemed cut. The real reverb run through the board code on a PC says it
   isn't: its tail is the same switched off as left on. It is only short (30 dB down in 1.1 s at the usual Time of 0.45, 2.2 s at
   0.75, 5.3 s at 0.9), and strings that still ring cover it. No change made.
3. **pedalboard_step3_splash**: `assets/splash.png` at switch-on for at least 3 s while the pedal pictures load. Packed by
   `tools/make_splash.py` into splash_data.h (42 KB); if the background glow can't be drawn it falls back to plain black.
4. **pedalboard_step4_all_knobs**: the page of all the knobs, from an ALL KNOBS button on the slider bar (replaced in step 6).
5. **pedalboard_step5_search**: SEARCH on the presets list and on the setlist page (matches: name starts with it, a word does, anywhere). Room for
   256 presets instead of 64: numbers 64 and up are at flash 0x100000 to 0x1C0000, the first 64 stay where they were.
6. **pedalboard_step6_expand**: the round expand button on the 16 pedals with more than four knobs, instead of ALL KNOBS. Those 16
   pictures are drawn again once after flashing (about 3 s each, the board's own behind the splash).
7. **pedalboard_step7_update_page**: flashing without opening the case (Anthony, 2026-12-22: no BOOT or RESET buttons on the outside).
   Tap Update on the start-up picture (since step 12; before that, a 5 s hold on the preset name): a page with CANCEL and START. START restarts the Seed into the Daisy
   bootloader, which waits for a .bin over the Seed's own USB (`System::ResetToBootloader(DAISY_INFINITE_TIMEOUT)`). Second way in,
   for when the screen doesn't work: hold both preset switches while switching the power on; the five lights blink three times.
   If firmware ever fails before that: the bootloader always listens for about 2 s at power-on (`dfu-util -w` waits for it).
   Needs the Daisy bootloader on the Seed; flashing a .bin never touches it. The screen can't be unplugged in a closed case,
   so this also depends on step 1 working, or on the D4 load switch.
8. **pedalboard_step8_wah_v2**: a Wah (own code, `Effect-Modules/wah_module.cpp`): Position, Q, Range, Mode (PEDAL or AUTO), Auto Sens,
   Level, Foot On/Off (rocking the foot pedal switches it on, 1 s at the heel switches it off; Anthony, 2026-12-22). 24th and last tile that fits on the chooser. A foot pedal on D21 (pin 28) moves it from the audio callback; the knob on the
   screen catches up when the foot stops. SET UP FOOT PEDAL is on the wah's page of knobs (heel, then toe; either way round); the
   ends are saved at flash 0x7B0000 (`settings_store`). Until set up, the socket is ignored. The pedals after ParaEQ in the menu
   get their pictures redrawn once after flashing.
9. **pedalboard_step9_calm_tuner**: on the bench (2026-12-22, tuner_v1) both preset switches and the tuner worked, but the needle swung
   about 1 cm (6 cents) either side as the string wavered. `TunerNeedle` (tuner.h) now takes the middle of the last five readings
   and moves slowly near the note, faster when far off or off to one side for half a second. In the test a 6 cent waver shows as
   2.3 cents or less, and the needle settles within 0.8 s of a change. The bins for steps 1 to 8 still have the old needle.
10. **pedalboard_step10_clean_start** (replaces step 9): on the bench (2026-12-22, step 3) the splash worked, but a very brief glitch showed just
   before it. The light behind the screen was coming on before the splash was drawn. Now it stays off (from the start of the program) until the
   splash is complete. Likely cause of the glitch, not proven: the splash's big glow circles reach past the off-screen page they are
   drawn on, and the page before it in the chip's memory is the visible one.
11. **pedalboard_step11_screen_retry** (replaces step 10): on the bench (2026-12-22, step 10) the Seed's USB was unplugged and plugged back in with
   the screen still powered. The screen stayed completely dark, RESET didn't help, the footswitch lights still worked. So the program was
   running and `screen::Init()` kept failing: the LT7683 didn't answer, even after its reset wire was used. Why is not known; a guess is that
   the chip is left stuck when the unpowered Seed's pins drag on its wires. Step 11 holds both chips in reset from the first moment of the
   program, and after a failed try holds every wire to the screen low for a second before the next one. If it still fails, a footswitch light
   blinks: 1 busy or not there, 2 registers don't read back, 3 stuck in its own restart, 4 picture memory doesn't start.
   **Bench, 2026-12-22 17:37: works.** Seed alone unplugged and plugged back in, screen left powered: 4 starts out of 4, no glitch. (Light 1 is also
   what blinks when the screen isn't plugged in.) The D4 load switch stays recommended for the PCB as a safety net.
12. **pedalboard_step12_splash_update**: Anthony (2026-12-23): the 5 s hold worked but is replaced. The start-up picture has the firmware version and "Update" at
   the top right; a tap on Update opens the update page. The logo sits 12 px lower, centred in the space under that line. The picture stays
   for 4 s instead of 3, and touch starts while it shows.
13. **pedalboard_step13_dedication**: "For Eli, from a very proud Dad" on the start-up picture is 40 px instead of 28 (Anthony, 2026-12-23).
14. **v0.14** (`multi-borker-5000_v0.14.bin`): Anthony (2026-12-23). The board at switch-on is a preset called STARTUP, made at the first start (Comp, Overdrive,
   Metal, Delay, Reverb, all off). It can be replaced (EDIT, REPLACE, or SAVE NEW with that name) but not renamed or deleted. It loads
   before the sound starts, with its own knobs and on/off states. The first tap after switching on, if it is the left switch, goes to the
   preset used last before the power went off (`last_preset`, flash 0x7B1000: a 4-byte entry per change, erased every 1024). Startup itself
   doesn't count as last used, and knob changes that weren't saved are not remembered. A setlist that was running isn't resumed.
15. **v0.15** (not built as a .bin yet): the preset at switch-on is called STANDARD, as STARTUP looked like a command (Anthony, 2026-12-23).
   One saved by v0.14 is renamed at the first start, keeping its pedals and settings.

### Firmware versions

Anthony (2026-12-23) asked for a naming scheme, with v0.x while the pedal is in pre-production. Every .bin handed over gets its own number, never used twice:

- **v0.15, v0.16, ...**: something new or changed. (v0.9 is followed by v0.10: the parts are whole numbers, not a decimal.)
- **v0.14.1**: only a repair to v0.14.
- **v1.0**: the finished pedal, when Anthony says so. After that v1.1 for something new, v1.0.1 for a repair.

The file is called `multi-borker-5000_v0.14.bin`. The number is `kVersion` in build_date.cpp, and shows on the start-up picture and the
update page. Steps 1 to 13 above count as v0.1 to v0.13; those files keep their old names (12 and 13 show "v12" and "v13" on the screen).

Only one kind of preset: the songs / sounds split was dropped by Anthony (2026-12-22).
The program now uses 93% of the 480 KB it has to fit in (the splash is 9% of that). If it runs out, move the splash into the flash chip.
