# Main board (draft 0.2, not built)

The circuit for the board behind the right half of the case: the Seed, the three audio sockets, the screen's ribbon and the plugs
for the switches and LEDs. **Drawn and laid out, but nothing here has been built or ordered.** The numbered
blocks below match the diagram. The rechargeable power board is separate: ../PowerBoard.

- `MainBoard.kicad_sch`: the diagram, for KiCad 7 or later. `Pedal.kicad_sym`: the Seed, screen and power switch symbols.
- `MainBoard.kicad_pcb`: the board, 94 x 100 mm, four copper layers, all parts on top. `build_board.py` lays it out, with `../kicad_board.py`
  (needs freerouting for the thin tracks). KiCad's design checks find only outlines printed past the edge, at the jacks. All plug and header
  positions follow the case drawing and are ESTIMATES until real parts have been tried.
- `build_schematic.py` draws it, with `../kicad_drawing.py`. `check_schematic.py` compares every connection with the pins in the firmware's source and with
  the bench wiring table in PROJECT_NOTES.md. Run it after every change.

## What each block does

1. **Guitar in.** A guitar pickup is weak, so this stage reads it without loading it (about 1.1 Mohm), then passes on a sturdy copy to
   the Seed. Same MCP6022 chip and idea as the breadboard, plus: a radio filter (R1, C1), protection from static (D1), and
   silence when nothing is plugged in. The 1 uF input capacitor is now 22 nF in a better type (C0G), because the
   common kind can pick up knocks as sound. Bass still passes down to about 3 to 7 Hz.
2. **Clean supply.** Filters the Seed's 3.3 V before the guitar chip uses it. R5 and R6 make the half-way voltage the signal rests on.
3. **Out to the amp.** C7 blocks any steady voltage from reaching the amp, which the breadboard didn't do. R7 protects the
   Seed if the lead is shorted. D4, with R7 and R42 on either side, protects it from static and from something powered plugged in by
   mistake. It can't protect against an amp's speaker output: nothing on this board can. R8 stops a pop when plugging in.
4. **Foot pedal.** As in BENCH_BUILD.md, plus D2, which protects D21 (it can't take 5 V).
5. **Seed.** In sockets, so it can be left out until the voltages are measured, and swapped later.
6. **5 V in, and the screen's power switch.** 5 V and the battery level come from the power board on a 5-pin plug, wired
   ground, 5 V, battery level, 5 V, ground, so a cable made either way round is safe, and a 2-pin switch lead can't go in it. U3 lets the Seed turn the screen's power off and on, so a stuck screen
   can be restarted without unplugging anything. It is off until the Seed asks. R13 is 1 ohm, not the Seed datasheet's 3.3, so that the
   Seed keeps enough voltage from a weak charger.
7. **Screen.** The pin numbers match the screen's own socket (JP1). The small resistors calm the fast signals along the ribbon.
8. **Seven footswitches**, each with its own 2-pin JST XH plug. The resistor and capacitor filter out static and contact bounce.
9. **Five LEDs**, each with its own 2-pin plug. Pin 1 is +. 330 ohm: all five LEDs are red (Anthony, 2026-12-23).
10. **Test points**, and the battery level, which the Seed reads on D22.

## Needs a firmware change

Today's firmware never touches D4, so on this board the screen would stay dark. The firmware must set D4 high before it starts the
screen, wait at least 20 ms (the screen's supply takes about 12 ms to come up), and hold the screen's signal wires low until then. It does no harm on the breadboard, where D4 is not connected.
D22 reads half the battery's voltage (about 1.5 to 2.1 V) for a battery symbol on the screen. It reads zero when the pedal's
switch is off, for example when only the laptop is plugged in, so the firmware can then leave the screen alone.

## To settle before the board is ordered

- The real current of the Seed and the screen (0.8 A in total is an estimate).
- Check that one of the bought 2-pin plugs fits a genuine JST B2B-XH-A socket.
- Check stock again on the day of ordering, above all the ribbon header (XKB X9555WR-2x20, C2682225): only 121 on 2026-12-23. Its drawing matches the
  board's holes and outline. Don't swap it for one with latching arms, such as C2906134: those are about 12 mm longer and 8 mm deeper.
- `parts_list.csv` is the order list, written by `../build_parts_list.py`. It uses parts without a loading fee wherever that doesn't affect sound
  or safety. JLCPCB fits everything, including the audio jacks and the Seed's two 20-way sockets (Anthony, 2026-12-23).
- All three jacks are the stereo Neutrik NMJ6HCD2, because JLCPCB had none of the mono NMJ4HCD2. The body is the same; on the guitar and amp jacks
  the extra contact (ring) is joined to ground, so ordinary mono leads work as usual.
- `../build_order_files.py` makes the files for the order.
- D3 is a one-way part. In the board maker's preview its marked end must be on the 5 V side.
- **The ribbon plug on the screen has no key.** Plugged in the wrong way round it would put 5 V on the touch chip, so it must only go on through the
  keyed window in the right-hand screen retainer.
