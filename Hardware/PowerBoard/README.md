# Power board, rechargeable (draft 0.2, not built)

USB-C charging, a battery pack and a steady 5 V for the main board. **Drawn and laid out, but nothing here has been built or tested.**

- `PowerBoard.kicad_sch`: the diagram (KiCad 7 or later). `build_schematic.py` draws it, `check_schematic.py` checks it.
- `PowerBoard.kicad_pcb`: the board, 50 x 47 mm, four copper layers, all parts on top. `build_board.py` lays it out. KiCad's design checks
  find only the USB socket's outline printed at the edge.

## How it works

1. **USB-C.** Asks the charger for 5 V at up to 3 A. A fuse (F1) that resets itself, and protection against voltage spikes (D1).
   **Flat battery, power bank plugged in:** by the datasheet the pedal runs straight away and the pack charges with the rest. The booster has its
   own start divider (R14, R15) for this: it waits until the charger has its supply up.
2. **Charger (BQ25606).** Runs the pedal from USB and charges the pack with what is left over, or runs the pedal from the pack when USB is unplugged.
   It charges at 2 A and stops at 4.2 V. It won't charge if the pack is too hot or cold, or if the temperature sensor is missing.
3. **Battery.** A 5 A fuse (F2), and a transistor (Q1) that blocks a pack wired backwards. The plug (JST VH, 2 pins) is bigger
   than every other one, so nothing else fits it.
4. **Steady 5 V (TPS61022).** Makes 5.2 V from the pack as it drops from 4.2 to about 3 V. The on/off toggle works this part only, so the
   pack still charges with the pedal off. It switches at a steady 1 MHz, far above hearing, and the output is filtered.
   U3 brings the 5 V up gently, so that switching on doesn't pull a surge from the pack.
5. **Charge light.** A red LED on the back (Anthony, 2026-12-23): on = charging, off = full or no charger, flashing = a fault.
6. **Test points.**

## The battery pack

Use a ready-made, protected pack, never loose cells:
three 18650 cells side by side (sold as **1S3P**, 3.7 V, about 7,500 to 10,500 mAh), built-in protection rated at least 3 A each way, and two bare
wires. Suggested: Ansmann 2447-3034-01, 7,800 mAh, 68 x 56 x 19 mm, at most 3 A charging and 3 A discharging (figures from the dealer Schukat) (CPC BT06041, Cell Pack Solutions). It needs a separate 10k temperature
sensor (NTC, 103AT type), soldered to a spare 2-pin lead and taped to the pack. The pack must fit in 86 x 61 x 21 mm. Not 3S (11.1 V): that would be destroyed by this charger, or destroy it.
At the estimated 0.8 A the pedal would play for roughly 6 hours on 7,800 mAh, and charge in about 5 hours with the pedal off.

## Before it is built

- The layout round L1 and L2 decides how quiet and cool the board is. It was compared with the example pictures in the two chips' datasheets
  (2026-12-23), and the main parts sit in the same order. C11 stands right beside U2, with the coil's track under it.
- Check stock again on the day of ordering. On 2026-12-23 JLCPCB's pages listed the USB socket, both chips and the coils (C165948, C374063,
  C915088, C408355). Both chips' pads match TI's drawings (RGE0024H, RWU0007A). Every part now has a number, in `parts_list.csv` (written by `../build_parts_list.py`).
- D1 is a one-way part. In the board maker's preview its marked end must be on the USB power side.
- Measure the real current. First power-up on a bench supply with a current limit, before any battery is connected.
- Try the charge light's hole (4.8 mm, no holder) with a real LED in the printed back panel strip.
- Try it with the power bank Eli will take to gigs. A bank seen as a plain USB computer port gives only 500 mA, too little for the pedal alone.
