# Enclosure

Case for the five-slot touch pedal: two folded steel sheets copied from a Line 6 case, a 3D-printed screen frame
and two printed support posts. 350 x 160 mm, 60 mm high at the rear and 30 mm at the front (plus 5 mm feet).

![The finished pedal, artist's impression, from the front](pictures/pedal_front.png)
![The back, artist's impression](pictures/pedal_back.png)

These two pictures show how it should look: satin black, red LEDs, silver footswitches. ChatGPT made them on 2026-12-23 from our 3D model and the
real screen picture. They are not photos and not to be measured from; the rocker switch and the screw cap are guesses until the parts arrive.

## Layout

| Folder | What |
|---|---|
| `cad/` | CadQuery scripts. `build_case.py` builds both STEP files; `drawing.py` makes the threaded-holes drawing. |
| `step/` | The two parts to send to a sheet-metal service. **Upload only the two part files**, never the `VIEW_ONLY` assembly (they price each STEP as a part). |
| `drawings/` | Threaded-holes drawing for Sheet 2 (JLCCNC and PCBWay both ask for it). |
| `pictures/` | How the finished pedal should look (made with ChatGPT). |
| `pages/` | HTML source of the Case drawing, the 3D model and the support-post page. Open in a browser (the 3D pages load three.js from a CDN). |

## Parts

- **Sheet 1** (1 mm): base plate and two side walls with inward flanges. Unfinished mild or cold-rolled steel, painted by hand.
- **Sheet 2** (1.5 mm): wrap: front, sloped top and rear. The top rests on the side-wall flanges with no screws.
- Six M3 screws from underneath go into the wrap's front and rear flanges (3 each).

## Hole positions (mm)

Origin at the rear left of the base, seen from the player's side. x is across to the right, y is from the rear. In the STEP files x runs the other way (350 - x), as those axes would otherwise give a mirrored case.

**Sheet 1, base**
- Feet: Ø4.5 at (35, 30), (315, 30), (35, 130), (315, 130)
- Screws up into the wrap: Ø4.5 at x = 60, 175, 290 and y = 9 and 151 (oversize on purpose, to absorb bend error)
- Support posts: screw hole Ø4.5 at (140, 109) and (210, 109); peg hole Ø4.2 at (140, 131) and (210, 131)

**Sheet 2, wrap**
- Flange holes: Ø2.5 (M3 tap drill, tapped or clinch nut) at the same six x, y positions
- Stomp switches: Ø12.5 at x = 35, 105, 175, 245, 315, 127 mm down the slope (moved 5 mm to the front on 2026-12-23; the support posts stayed)
- Preset switches: Ø12.5 at x = 26 (back one) and x = 324 (forward one), 50 mm down the slope (each centred between the case edge and
  the bezel flange edge, at x = 52 and x = 298). The right-hand one replaced the jog wheel's Ø7.5 hole on 2026-12-22; not yet test-fitted.
- Slot LEDs: Ø4.8 at x = 35, 105, 175, 245, 315, 105.5 mm down the slope: midway between the bezel (93) and the switch nut (118), 10.1 mm clear each side
- Charge light: Ø4.8 in the rear wall at x = 60, 33 mm above the underside of the base. Unlike the other rear holes, this one is already where the new back panel wants it
- LEDs have no holders (Anthony, 2026-12-23): a 5 mm LED is pushed up from behind and glued, legs in heat-shrink. By calculation its tip stands about 0.3 mm
  above the steel. ESTIMATE: the power strip in `printed/back_panel_test/` has 4.7, 4.8 and 5.0 mm holes to try; paint makes a hole smaller
- Screen cut-out: 230 x 78 centred at x = 175, 50 mm down the slope
- Rear wall, centres 21 mm up: USB-C power x = 60 (13.2 x 7.4 slot, M3 bracket holes at 45 and 75), charge light x = 60 at 33 mm up (Ø4.8), on/off rocker x = 99 (13.5 x 8.5), screw-cap USB x = 150 (Ø15), jacks x = 238, 268, 304 (Ø12). ESTIMATES until tried with the real parts

## Support posts

Two printed posts stand on the base between the stomp switches (x = 140 and 210) and carry the underside of the top through a
2.5 mm foam pad. Each is a slot shape, 34 mm front to back by 16 mm wide, with its top cut to the lid slope (about 10.6 degrees).
A self-tapping screw (3 mm, 10 mm long, with a washer) from underneath goes into a 2.5 mm pilot hole about 10 mm deep at the rear
end. A 4 mm peg at the front end sits in the second hole so the post cannot twist. See `pages/SupportPost3D.html`. Print file: `printed/Support_post_print.stl` (print 2; built by `cad/build_support_post.py`), printed with the sloped top flat on the bed so the lid angle is as accurate as the bed face.

## Screen mount (printed, PETG)

Parts in `printed/`, built by `cad/build_screen_mount.py`. See `pages/ScreenMount3D.html` for a pull-apart view.

- **Bezel** (1 off, about 246 x 86 mm, so it needs a 256 mm bed): flat 2.5 mm flange on the steel (8 mm lip at the ends, 4 mm on the long sides),
  body through the 230 x 78 cut-out, 193 x 62 window chamfered to 200 x 69. Pockets: touch glass 2.5 mm below the steel, board behind it.
  The ledge at the header end has a recess 55 mm long and 2 mm deep for the header's solder pins, which hit it on the first test print.
  Four 2.1 mm pilot holes in the end-wall ledges take the M2.5 corner screws; the two at the header end sit 0.5 mm further out (108.4 mm from the middle, not 107.9). Print rim down; no supports apart from the window chamfer.
- **Retainer** (left end; the right end has its own version with a window for the cable, see below): a Z shape. A 16.5 x 74 bar
  behind the board, an arm up beside the bezel wall and a 10 mm hook under the steel. Print standing on the 74 mm end so every layer is the full Z.
- **Fixings**: four M2.5 x 10 mm self-tapping screws (they bite 5.9 mm; the pilot holes are 6 mm deep, so 12 mm is too long), up through the retainer bar's Ø2.8 holes and the board's Ø3.0 holes into the bezel ledges.
  The 2.1 mm pilot is a first guess: if the screws bite too loosely or the PETG splits, change it by 0.1 mm. Don't over-tighten; heat-set inserts are the fallback.
- **Stack** (down from the top of the steel): foam gasket 1.8 to 2.5 (0.8 mm closed-cell PE foam, single-sided, lightly squeezed into the 0.7 mm gap; strips up to 2.8 mm wide
  along the long sides and 6.5 mm at the ends; estimate, not test-fitted), glass to 4.05, LCD to 8.9, board to 10.5. The hook sits 0.2 mm under the steel,
  the arm is 0.6 mm clear of the bezel wall. These are the figures to tune on a first print.
- No underside fillet on the flange: it would hit the sharp edge of the steel cut-out.
- Still estimated: glass-to-board thickness, flex tail route (needs a slot in one bezel end wall), what sits behind the board at the header end.

## Test-fit print of the whole case

`cad/build_test_print.py` splits both sheets at X = 124 mm (clear of all holes, posts and switch nuts, and giving 130 and 232 mm pieces) into four pieces for a 256 mm bed (Bambu X1C or P1),
in `printed/test_enclosure/`. The wrap pieces are turned so the sloped top lies flat on the bed, outer face down. The plastic stands in for the
steel at its real thickness (1 mm and 1.5 mm), so it is floppy but tests fit. Seven glue-on lap tabs (2 mm thick, 12 mm wide, 6 mm either side of the cut)
sit on the inside faces: three on the base plate, two on the underside of the front band of the top, one on the rear wall and one on the front wall. Each tab is
printed on one half and overhangs the other, alternating, so the halves register when glued. The tabs are for the printed test only; they are not in the steel files.
Supports are needed under the flanges and under the tab overhangs. Largest piece 232 x 167 x 58 mm. Slicer: 0.4 mm nozzle, 0.2 mm layers, thin-wall detection on (the sheets are only 2 to 4 lines wide, so they print as solid perimeters), supports everywhere (NOT "on build plate only": the folded edges stand over the part itself).

## Open items

- PCB standoff holes are not in the base yet: they wait for the PCB layout.
- Stomp switch lug length, bracket size and lug spacing are not measured.
- Jack hole height differs between the Case drawing and the 3D page (31 mm vs 23 mm above the base).
- Printed mock-up still to test: fit of the switches, posts and screen frame.

## Back panel: jacks on the PCB (2026-12-23; in the steel and test-print files since 2026-12-25, still to be tried with real parts)

Anthony wants the back jacks and the power socket on the circuit boards instead of on wires. `cad/build_back_panel.py` holds the layout, checks
the clearances and makes two flat strips to print (`printed/back_panel_test/`): the whole back, in two halves that clip together, with spare trial holes for the rocker and LED. Every size there marked ESTIMATE is still to be measured.
- `cad/build_screen_end_test.py` makes a flat 1.5 mm frame, the cable end of the screen opening, to try the bezel end piece, lid and right retainer together

- Two boards. **Main** (94 x 100 mm): on the right (Anthony's idea: the screen's cable comes out there), guitar in x = 238, foot pedal x = 268, amp out x = 304 (12 mm holes), the Seed and the input buffer. **Power** (50 x 47 mm, with the battery charger): on the left, USB-C
  at x = 60 with the charge light above it (z = 33). One 5-wire cable joins them.
- Screw-cap USB (firmware updates) x = 150, on a lead to the Seed's own USB socket. On/off snap-in rocker x = 99 (13.5 x 8.5 mm hole, ESTIMATE), wired to the power board.
- All openings centred 21 mm up (was 31), so that the main board clears the screen.
- Screen cable (proposed): 40-way ribbon with 2.54 mm IDC sockets at both ends, into a keyed right-angle 2 x 20 box header on the main board.
  The screen's JP1 is a plain, unkeyed 2 x 20 header on one short edge: rows 2.0 and 4.54 mm from the edge, pins 8.5 mm tall (datasheet p. 9).
  The old retainer's bar covered exactly that strip, so the right-hand end now has its own retainer, `printed/Screen_retainer_right_print.stl`,
  with a window for the plug. A recess on its outer side takes the plug's key bump, so that it only goes in one way round. The plug's sizes in it
  are ESTIMATES: measure a real one before printing. The header is so close to the board's edge that the plug's key bump hangs about 1 mm over it;
  that leaves about 3 mm to the retainer's upright. Both retainers were also cut back where Anthony's photos show parts under the bar: resistors R1 and R2
  at the header end, the display's folded flex at the other. Neither had been allowed for before.
- Guitar in is the jack furthest from the ribbon. Main board's box header lies on its side at the right-hand edge (y 33 to 91) and opens
  to the right: the side walls come off with the base, so the plug can be reached by hand. Ribbon 10 to 15 cm (Anthony needs room to plug and unplug it);
  its slack bulges to the right, under the preset switch, whose tags need heat-shrink. Fitting order: plug into the screen, put the board in and do up the
  jack nuts, then plug into the board.
- Main board support: a printed seat on the base with a soft pad, not screwed to the board, as the base comes off separately from the back wall.
- Foot pedal between the two audio jacks, to keep input and output apart. Case earthed at one point, next to the guitar jack.
- Jacks: Neutrik NMJ4HCD2 (in, out) and NMJ6HCD2 (foot pedal, stereo). Centre 8.14 mm above the board, body 18.2 wide, 23.5 deep, 15.7 high (Neutrik drawing ST-NMJ6HCD2).
- Tight spots: the main board's front edge under the screen (about 15 mm), and the
  ribbon plug behind the screen, taken as 15 mm (ESTIMATE): about 7 mm is left above the main board at y = 75, so only low parts there.
- No 3D printer for now (Anthony, 2026-12-23), so the layout goes on from measurements. The strips are for when the printer is back, before any steel is cut.
- Once the sizes are measured, correct the holes in `build_back_panel.py` and `build_case.py` and rebuild the steel files, drawing and test case.

## Rebuilding

```
pip install cadquery matplotlib
mkdir out && python3 cad/build_case.py out
python3 cad/drawing.py out
python3 cad/build_screen_mount.py out
python3 cad/build_test_print.py step out
python3 cad/build_support_post.py out
```
