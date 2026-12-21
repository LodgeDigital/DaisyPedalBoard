# Display bring-up (ER-TFTM0784-2: LT7683 + SSD2828 + GT911)

Test programs for the 7.84" 1280x400 touchscreen on a Daisy Seed. **Written before the screen
arrived, so none of it has run on real hardware yet.** Everything compiles; the register
sequences come from the vendor's 8051 demo (4-wire SPI folder) and interface PDF.

Run the stages **in order**, one at a time. Each tells you one thing.

| Stage | File | What it proves | What you should see |
|---|---|---|---|
| 0 | `prebuilt/stage0.bin` | Power, backlight wire | Screen backlight on 1 s, off 1 s (the Seed's LED follows) |
| 1 | `prebuilt/stage1.bin` | SPI link to the LT7683 | USB serial: `LINK OK` and two `OK` register read-backs |
| 2 | `prebuilt/stage2.bin` | SSD2828 + LT7683 init, picture | Red, green, blue, white, black, then four corner squares |
| 3 | `prebuilt/stage3.bin` | GT911 touch | USB serial: `GT911 product ID: 911`, then x/y when you touch |
| 4 | `prebuilt/stage4.bin` | Everything together | A tap draws a yellow square; top-right corner clears |

Open the USB serial monitor within 4 s of power-up (the program waits, then prints).
Flash like the earlier tests (flash.daisy.audio > File Upload, or `make program-dfu`).
Flashing these overwrites the pedal firmware and Daisy bootloader on the Seed; re-flash the
bootloader and `pedalboard.bin` afterwards.

## Wiring

Module power: 5 V on module pins 3 and 4, GND on 1, 2 and 13. Logic is 3.3 V from the Seed.
Seed GND must be tied to module GND. Leave module pins 9-30 (parallel bus) unconnected.

| Signal | Module pin | Seed D | Seed pin |
|---|---|---|---|
| LT7683 CS | 5 | D7 | 8 |
| LT7683 SDO (to Seed MISO) | 6 | D9 | 10 |
| LT7683 SDI (from Seed MOSI) | 7 | D10 | 11 |
| LT7683 SCLK | 8 | D8 | 9 |
| LT7683 RESET | 11 | D5 | 6 |
| Backlight (high = on) | 14 | D14 | 15 |
| SSD2828 CS | 31 | D6 | 7 |
| SSD2828 RST | 32 | D13 | 14 |
| SSD2828 SDO | 33 | not connected | |
| SSD2828 SDI | 34 | D1 | 2 |
| SSD2828 SCLK | 35 | D20 | 27 |
| Touch RST | 37 | D2 | 3 |
| Touch SDA | 38 | D12 | 13 |
| Touch SCL | 39 | D11 | 12 |
| Touch INT | 40 | D3 | 4 |

Seed header pins are numbered as in the pedal docs (pin n = D(n-1) for pins 1-15; pins 22-32 =
D15-D25). These do not clash with the pedal's switches (D15-D19), preset switch (D0), LEDs (D26-D28, D25, D24) or jog wheel
(D21-D23). SSD2828 SDI uses D1 and the touch reset and interrupt use D2 and D3, which are pins kept for a
possible microSD card, so a card slot would need other pins. D20 is also planned for an expression pedal in the board header, which clashes with SSD2828 SCLK
and is not resolved yet. The 15 module signals use 14 Seed pins because the
SSD2828 read line is not needed.

Check the solder jumpers on the module match the vendor PDF's 4-wire SPI list
(J2, J4, J6-J10, J21-J24, J27, J30, J32, J33 short; J1, J3, J5, J11-J20, J25, J26, J28, J29,
J31, J34, J35 open). **Conflict in the vendor material:** that PDF list shorts both J23 and J24,
but a comment in their demo code says external backlight control (module pin 14) needs J23
short and J24 **open**. The vendor email says the module ships set for external control. If
stage 0 does nothing, look at J23/J24 on the board first.

## Things not known yet (check when the screen arrives)

1. **Controller is LT7683, the vendor demo is for RA8876.** The register map is believed to be
   very close but the LT7683 datasheet was not available when this was written. The most
   likely place for a difference is `LtSdram()` (the vendor sets up external SDRAM for the RA8876;
   the LT7683 has its own built in). If stage 1 passes but stage 2 stays blank, start there.
2. **Resolution.** Levetop's short-form table lists 800x600 as the LT7683 maximum; this panel is
   400x1280 (512,000 pixels vs 480,000). The vendor says the module works. If stage 2 fails
   only at the full size, ask the vendor.
3. **Landscape is software.** The controller drives a 400-wide, 1280-tall portrait canvas.
   `FillLandscape()` maps 1280x400 onto it. If the corner squares are in the wrong corners, change
   `LANDSCAPE_ROTATION` (0-3) at the top of `display_bringup.cpp`.
   On the bench (2026-12-21) rotation 0 came out mirrored left to right; 2 is correct and is now the default.
4. **Touch orientation.** The vendor's touch config reports X up to 1280 and Y up to 400, so it
   should already be landscape. If x/y come out swapped, set `TOUCH_SWAP_XY 1`.
5. **SSD2828 sequence** is exactly what the vendor demo runs. The panel register table in
   their `2828.h` (`LCD_initial`) is never called by the demo, so it is not included here.
6. SPI runs slowly (prescaler 64) for jumper wires. Speed it up later via `LT_SPI_PRESCALER`.

## Building yourself

```
make clean && make STAGE=2        # needs arm-none-eabi-gcc and the built libDaisy
```
The Makefile uses the libDaisy bundled with the pedal firmware
(`../GuitarPedal/dependencies/libDaisy`, build it once with `make` there).

## Source and licence

Register values and the SSD2828 sequence were transcribed from EastRising's ER-TFTM0784-2 8051
demo code (supplied by BuyDisplay for this module; no licence text in the files). The program
itself is new code for the Seed. Hobby use.
