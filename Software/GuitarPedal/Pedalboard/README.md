# Pedalboard: five reorderable slots

Code for the five-slot touchscreen pedalboard. It sits beside upstream's single-effect host
(`guitar_pedal.cpp`) and does not change it.

## What is here

| File | What it does |
|---|---|
| `slot_board.h/.cpp` | The chain: five positions, per-effect on/off with a short fade, reordering, assigning effects. |
| `../Hardware-Modules/guitar_pedal_board.h/.cpp` | Pin map for 5 footswitches, 5 LEDs (VARIANT_PEDALBOARD). |
| `preset_switches.h` | The two preset footswitches: back one and forward one, and the hold that opens the tuner. |
| `tuner.h/.cpp` | The tuner's pitch detection. |
| `pedalboard_main.cpp` | The application: footswitches, screen, LEDs and the audio callback. |
| `BENCH_BUILD.md` | Parts, wiring and test steps for trying the firmware on a breadboard. |
| `tests/` | Host-side tests for the chain, presets, setlists and screens. Run `tests/run_tests.sh` (needs only g++). |

## How the chain behaves

- Footswitch N toggles the effect in position N, wherever it was moved to.
- **Each effect keeps its own on/off state when moved.** If you drag an effect that is on to a new
  position, it stays on there. (Easy to flip to "state stays with the position" if you prefer.)
- A move re-orders the row like drag-and-drop: the effect is lifted out and inserted at the new position,
  and the ones in between shift by one place.
- A move or assign dips the output to silence for about 12 ms, changes the chain, and brings it
  back up, so there is no click. Toggling an effect fades it over 50 ms.
- A bypassed effect is not processed at all, which saves CPU. The echoes and the
  reverb are the exception: they keep running, with no guitar going in, until they have died away.
- The same effect object cannot sit in two positions. Several upstream effects share buffers and
  are single-instance only. An empty position passes audio straight through.
- New effects assigned to a position start switched off.

### Standalone effects

Some effects (a big reverb such as CloudSeed, neural amp models) may use too much processor time to
run alongside others. Register them with `board.SetStandalone(effect)` before `Init()`. Then:

- While a standalone effect is on, every other effect is faded out and skipped. Their own on/off
  states are kept, so they all come back as they were when the standalone effect is switched off.
- Only one standalone effect can be on at a time. Turning on a second one replaces the first.
- Pressing a normal effect's footswitch while a standalone effect is on is ignored (`ToggleSlot`
  returns false). The UI can grey those slots out using `IsSuppressed(position)`.
- A standalone effect and the normal effects are never audible at the same time, even during the
  fade, so the processor load cannot spike at the hand-over. The cost is a short dip to the dry
  guitar (about 50 ms) between them.
- Nothing is registered yet: the five starting effects are all light. Which effects to register
  should be decided from the CPU load readings on the real board.

## Threading

`Process`, `ToggleSlot` and `SetTempo` belong in the audio callback. `RequestMove` and
`RequestAssign` can be called from the main loop (touchscreen). They only queue a
command (up to 8) which the audio callback applies.

## Building and flashing

From `Software/GuitarPedal`, with the Daisy toolchain set up as in upstream's README:

    make -j8 PEDALBOARD=1

This produces `build/pedalboard.bin`, flashed the same way as upstream's firmware (bootloader first, then
`make program-dfu`). Without `PEDALBOARD=1` the Makefile builds upstream's single-effect pedal as before.

It builds cleanly with the xPack arm-none-eabi-gcc 10.3.1 toolchain: about 188 KB of program memory
(37% of the Daisy's 480 KB) and 14.6 MB of the 64 MB SDRAM. It has not been run on a board yet.

## Using it (no screen yet)

- Footswitch N toggles the effect in position N.
- The two preset switches go back and forward one preset (or one song, with a setlist running). Holding either for 3 seconds opens the tuner.
- It starts with the preset called STANDARD: Compressor, Overdrive, Metal, Delay, Reverb, until another board is saved over it.
- Straight after switching on, a tap of the left preset switch brings back the preset that was used last.

## Not done yet

- Display, touch UI and editing effect settings. This hardware has no knobs, so settings stay at their defaults.
- Saving anything across power cycles (order, on/off, settings). Presets for the whole board are a later step.
- Running on real hardware. Whether the Daisy can keep up with five effects at once is not known yet,
  especially with heavier effects such as CloudSeed or the NAM amp model.
- Relay true-bypass: audio always passes through the Daisy's converters.
