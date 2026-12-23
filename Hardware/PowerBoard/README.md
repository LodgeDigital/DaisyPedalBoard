# Power board, rechargeable (draft 0.1, not built)

USB-C charging, a battery pack and a steady 5 V for the main board. **It is a drawing only: nothing here has been built or tested.**

- `PowerBoard.kicad_sch`: the diagram (KiCad 7 or later). `build_schematic.py` draws it, `check_schematic.py` checks it.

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

- Lay out the board following the two chips' datasheets: the short, heavy tracks round L1 and L2 decide how quiet and cool it is.
  It will be bigger than the 44 x 37 mm in the case drawing.
- Confirm the BQ25606's pad size against TI's drawing (footprint RGE0024H assumed), and stock at JLCPCB.
- Measure the real current. First power-up on a bench supply with a current limit, before any battery is connected.
- A hole in the back for the charge light.
- Try it with the power bank Eli will take to gigs. A bank seen as a plain USB computer port gives only 500 mA, too little for the pedal alone.
