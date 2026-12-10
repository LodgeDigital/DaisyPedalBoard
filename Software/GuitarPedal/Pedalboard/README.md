# Pedalboard: five reorderable slots

Code for the five-slot touchscreen pedalboard. It sits beside upstream's single-effect host
(`guitar_pedal.cpp`) and does not change it.

## What is here

| File | What it does |
|---|---|
| `slot_board.h/.cpp` | The chain: five positions, per-effect on/off with a short fade, reordering, assigning effects. |
| `../Hardware-Modules/guitar_pedal_board.h/.cpp` | Pin map for 5 footswitches, 5 LEDs and the jog wheel (VARIANT_PEDALBOARD). |
| `tests/` | Host-side tests for the chain. Run `tests/run_tests.sh` (needs only g++). |

## How the chain behaves

- Footswitch N toggles the effect in position N, wherever it was moved to.
- **Each effect keeps its own on/off state when moved.** If you drag an effect that is on to a new
  position, it stays on there. (Easy to flip to "state stays with the position" if you prefer.)
- A move re-orders the row like drag-and-drop: the effect is lifted out and inserted at the new position,
  and the ones in between shift by one place.
- A move or assign dips the output to silence for about 12 ms, changes the chain, and brings it
  back up, so there is no click. Toggling an effect fades it over 50 ms.
- A bypassed effect is not processed at all, which saves CPU. Delay and reverb tails are cut when the
  fade ends (same as upstream's `EffectChain`).
- The same effect object cannot sit in two positions. Several upstream effects share buffers and
  are single-instance only. An empty position passes audio straight through.
- New effects assigned to a position start switched off.

## Threading

`Process`, `ToggleSlot` and `SetTempo` belong in the audio callback. `RequestMove` and
`RequestAssign` can be called from the main loop (touchscreen or jog wheel). They only queue a
command (up to 8) which the audio callback applies.

## Not done yet

- The main application that connects the hardware, the chain and the audio callback.
- Display, touch and jog wheel UI.
- Makefile entry for `Pedalboard/slot_board.cpp`. Add it with the main application.
- Effects are assumed to have had `Init(sampleRate)` called before they are handed to the board.
- Presets for the whole board (order, on/off states, knob values).
- Compiling for the Daisy Seed. The chain logic is tested on a normal computer, and the hardware
  file follows the same pattern as the existing variants, but neither has been built with the ARM
  toolchain yet.
