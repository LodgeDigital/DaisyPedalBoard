# Enclosure

Case for the five-slot touch pedal: two folded steel sheets copied from a Line 6 case, a 3D-printed screen frame
and two printed support posts. 350 x 160 mm, 60 mm high at the rear and 30 mm at the front (plus 5 mm feet). A 65/35 draft was dropped on 2026-12-28: the screen's ribbon has enough flex.

![The finished pedal, artist's impression, from the front](pictures/pedal_front.png)
![The back, artist's impression](pictures/pedal_back.png)

These two pictures show how it should look (the steel's finish is now matte black, as JLC has only matte or glossy; Anthony, 2026-12-29): satin black, red LEDs, silver footswitches. ChatGPT made them on 2026-12-23 from our 3D model and the
real screen picture. They are not photos and not to be measured from; the rocker switch and the screw cap are only roughly the right shape.

## What has been test-fitted (2026-12-30)

All trials so far were in printed plastic. The steel files went to JLC for review on 2026-12-29 (not paid for yet). On 2026-12-30 they refused the groove across the ends of the base's top flanges: a mistake, now removed (every end cut goes straight through the sheet). The revised base is in `step/`; the printed pieces differ only by up to 1 mm at those four hidden corners.

| Part | State |
|---|---|
| End joint of lid and base | Test-fitted, fits very well |
| Bezel v7 and centre support v5 | Printed, the clip fits very well. The foam hasn't arrived, so the screen isn't at its final height |
| Screen end supports, in their latest versions | Printed, fit perfectly (Anthony, 2026-12-29) |
| Rocker hole 14 x 9, LED holes 5.0 | Tried on the flat strips with the real parts |
| Screw-cap USB hole 12.2 | Anthony's size, 2026-12-28 (was 12); not printed at 12.2 |
| Jack spacing | Fine with real plugs; the real jacks and boards are NOT tried yet |
| Screen ribbon | Fits round the main board dummy, more than 2 mm over its socket. Not closed up with a base yet |
| Lid support posts | NOT test-fitted |
| Board posts, blocks and seat | NOT test-fitted |
| Main board, power board, USB-C opening | NOT test-fitted: the real boards haven't arrived |
| Battery (size and place) | ESTIMATE until the pack arrives |
| Inspection base (`printed/inspection_base/`) | NOT printed yet. Its closed-case check at 60 mm comes before paying for the steel |
| M3 holes and 5 mm feet | NOT test-fitted |
| Powder coat allowance, raised M3 collars, earthing | NOT tried: they need the steel |

The four pieces in `printed/test_enclosure/` have the final holes and end joint. Remade on 2026-12-29 at Anthony's request, to match the steel sent to JLC, with the base's joining tabs 3 mm clear of the lid's lips (they used to run 2 mm under them). Not printed in this version yet.

## Layout

| Folder | What |
|---|---|
| `cad/` | CadQuery scripts. `build_case.py` builds both STEP files; `drawing.py` makes the threaded-holes drawing. |
| `step/` | The two parts to send to a sheet-metal service. **Upload only the two part files**, never the `VIEW_ONLY` assembly (they price each STEP as a part). |
| `drawings/` | Threaded-holes drawing for Sheet 2 (JLCCNC and PCBWay both ask for it). `Pedal_lid_order_drawing_2026-12-29.pdf` is the one sent to JLC, with the raised collars (`python3 cad/drawing.py DIR order`). |
| `pictures/` | How the finished pedal should look (made with ChatGPT). |
| `pages/` | HTML source of the Case drawing, the 3D model and the support-post page. Open in a browser (the 3D pages load three.js from a CDN). |

## Parts

- **Sheet 1** (1 mm): base plate and two side walls with inward flanges. Cold-rolled steel, powder coated.
- **Sheet 2** (1.5 mm): wrap: front, sloped top and rear. The top rests on the side-wall flanges with no screws.
- Six M3 screws from underneath go into the wrap's front and rear flanges (3 each).
  Threads: punched, pulled-up holes tapped M3, collar into the case, if the steel shop offers them; otherwise plain cut threads (Anthony, 2026-12-27).
- **Powder coat, smooth matte black** (Anthony, 2026-12-27 and 29, instead of painting by hand): it makes an opening about 0.16 mm smaller, so `COAT` in `cad/build_case.py` cuts every opening 0.2 mm bigger
  than the finished size listed below (the screen cut-out 0.4 mm). The six M3 tap holes are not enlarged: the shop keeps the threads free of powder. For plastic test prints, `python3 cad/build_case.py DIR plastic` leaves it out.
- **Coat both sheets all over, inside and out, cut edges too.** No bare strips where they meet: it is ungalvanised steel and may stand on damp floors (Anthony, 2026-12-27).
- **Earthing** (agreed with Anthony, 2026-12-27; to be proved with a meter): the six closing screws join lid and base. After coating, run an M3 tap through the lid's threads,
  and put toothed washers under two of the screw heads, with a dab of grease. Lid to base should read under 1 ohm.
- **Earth tag:** one M12 ring tag (13 mm hole, 19.2 mm across, 1 mm thick) under the lid, clamped by the slot 5 footswitch's inner nut with a toothed washer, paint scraped off
  under it. A short wire joins it to that switch's own ground leg (pin 2 of J10 on the main board: check with a meter which leg it is). No extra hole.

## Hole positions (mm)

Origin at the rear left of the base, seen from the player's side. x is across to the right, y is from the rear. In the STEP files x runs the other way (350 - x), as those axes would otherwise give a mirrored case.

**Sheet 1, base**
- Feet: Ø3.4 (Ø3.6 in the steel file, with the powder coat allowance) at (20, 30), (330, 30), (20, 130), (330, 130), for M3 bolts and nuts. Feet are 5 mm tall (Anthony, 2026-12-28; the 13 mm ones were too high). No bolt end more than 10 mm above the base
- Board mounts: Ø4.5 at (224.05, 33.05) and (310.25, 29.85) for the main board posts, (41.25, 28.55) and (60.65, 39.05) for the power board posts, (238, 91.5) and (298, 91.5) for the seat
- Screws up into the wrap: Ø4.5 at x = 60, 175, 290 and y = 9 and 151 (oversize on purpose, to absorb bend error)
- Support posts: screw hole Ø4.5 at (140, 109) and (210, 109); peg hole Ø4.2 at (140, 131) and (210, 131)

**Sheet 2, wrap**
- Flange holes: Ø2.5 (M3 tap drill, tapped or clinch nut) at the same six x, y positions
- Stomp switches: Ø12.5 at x = 35, 105, 175, 245, 315, 127 mm down the slope (moved 5 mm to the front on 2026-12-23; the support posts stayed)
- Preset switches: Ø12.5 at x = 26 (back one) and x = 324 (forward one), 50 mm down the slope (each centred between the case edge and
  the bezel flange edge, at x = 52 and x = 298). The right-hand one replaced the jog wheel's Ø7.5 hole on 2026-12-22; not yet test-fitted.
- Slot LEDs: Ø5.0 at x = 35, 105, 175, 245, 315, 105.5 mm down the slope: midway between the bezel (93) and the switch nut (118), 10.1 mm clear each side
- Charge light: Ø5.0 in the rear wall at x = 60, 33 mm above the underside of the base. Unlike the other rear holes, this one is already where the new back panel wants it
- LEDs have no holders (Anthony, 2026-12-23): a 5 mm LED is pushed up from behind and glued, legs in heat-shrink. By calculation its tip stands about 0.3 mm
  above the steel. On the printed strip only the 5.0 mm hole took the LED, snugly (4.7 and 4.8 were too tight). The LED body measures 4.7 mm, so 5.0 suits the steel too: paint makes a hole 0.1 to 0.2 mm smaller
- Screen cut-out: 230 x 78 centred at x = 175, 50 mm down the slope
- Rear wall, centres 21 mm up: USB-C power x = 60 (13.2 x 7.4 slot, two Ø3.4 M3 holes at x = 50.85 and 75.05, 27.5 mm up, for the power board blocks), charge light x = 60 at 33 mm up (Ø5.0), on/off rocker x = 99 (14 x 9, tried with the real switch), screw-cap USB x = 150 (Ø12.2), jacks x = 238, 268, 304 (Ø12). The USB-C slot and the jack holes are ESTIMATES until tried with the real boards

## Support posts

Two printed posts stand on the base between the stomp switches (x = 140 and 210) and carry the underside of the top through a
1.4 mm gap that holds two layers of 0.8 mm foam tape, lightly squeezed (a 2.5 mm foam pad until 2026-12-25). Each is a slot shape, 34 mm front to back by 16 mm wide, with its top cut to the lid slope (about 10.6 degrees).
A self-tapping screw (3 mm, 10 mm long, with a washer) from underneath goes into a 2.5 mm pilot hole about 10 mm deep at the rear
end. A 4 mm peg at the front end sits in the second hole so the post cannot twist. See `pages/SupportPost3D.html`. Print file: `printed/Support_post_print.stl` (print 2; built by `cad/build_support_post.py`), printed with the sloped top flat on the bed so the lid angle is as accurate as the bed face.

## Board mounts

Built by `cad/build_board_mounts.py`, print files in `printed/board_mounts/`. All screws are M3 x 6 mm self-tappers into 2.5 mm pilot holes, with washers under the base's oversize holes.
- **Posts** (two per board): screwed to the board from above before it goes in; the base then screws into them from below.
- **Power board blocks** (two): stand on the power board near the USB socket, screwed from below the board and through the back panel.
- **Main board seat**: screwed to the base, carries the board's front edge on two layers of 0.8 mm foam tape. The jack nuts hold the back edge.

## Right screen support, print version
`printed/Screen_retainer_right_with_webs_print.stl` (`python3 cad/build_right_support_print.py printed`, after `build_screen_mount.py`) is the same part with two breakaway webs in its window: they tie the thin
strip to the body every 6 mm as it grows (it flapped without them, Anthony, 2026-12-29) and carry the bridge at the top. No slicer supports; cut the webs away afterwards.

## Support behind the middle of the screen

`cad/build_screen_support.py` makes a one-piece bar that stops the middle of the screen bowing when it's touched (`printed/screen_support/`). It touches the screen board
on two 0.8 mm foam pads only. It is 3 mm thick instead of 5.5 where the plug of the screw-cap USB lead passes under it (1.7 mm clear in the model). It hooks 1.8 mm into a recess in the bezel's rear wall and snaps 1.8 mm into one in the front wall (1.1 until 2026-12-28; Anthony wanted more grip. Bezel and bar must be from the same version), after the bezel is in the lid; pull the finger tab at the front
to release it. The recesses are cut into the walls by `cad/build_screen_mount.py`, so the bezel still drops in from outside (an earlier version had glued-on sockets, which would have
stopped that). Printed on 2026-12-28 and the clip fits very well; the foam pads are still to be tried.

## Inspection base (test tool, not part of the steel case)

`cad/build_inspection_base.py` makes a flat printed base with 13 windows and no end walls (`printed/inspection_base/`), to look at how things fit in the closed printed lid. Its inside face is at the steel base's
height and it has all the same holes. It is 2 mm thick with 6.5 mm ribs underneath, in two halves with dovetails and four glued tabs. Fits both the old and the current printed lid in the model. Not printed yet.

## Battery dummy

`cad/build_battery_dummy.py` makes a light stand-in for the battery pack (`printed/battery_dummy/`), with the rounded long sides of its cells, at the seller's size of 68 x 56 x 19 mm: an ESTIMATE until the real pack is measured.
It lies with its 68 mm side front to back, x = 90 to 146, y = 25 to 93, clear of the screw-cap USB lead. There is room there for a pack up to about 74 x 60 x 23 mm.

## Dummy boards

`cad/build_board_dummies.py` makes printed stand-ins for both circuit boards, for the test case only (`printed/board_dummies/`). Outlines, screw holes and part positions come
from the ordered layouts. The jack necks are separate pegs, glued in so that they print round; a cap and an M3 x 6 self-tapper stand in for each nut.
The USB-C block has a pocket for a real cable's plug. The rocker dummy matches the real switch's 14 x 9 hole.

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
  along the long sides and 6.5 mm at the ends; estimate, not test-fitted), glass to 4.05, LCD to 10.35, board to 11.95: the screen measures 9.4 to 9.5 mm from the front of the glass to the back of the board, Anthony, 2026-12-25. The hook sits 0.2 mm under the steel,
  the arm is 0.6 mm clear of the bezel wall. These are the figures to tune on a first print.
- No underside fillet on the flange: it would hit the sharp edge of the steel cut-out.
- The two 3D pages (`ScreenMount3D`, `Pedal3D`) still show the screen 1.45 mm thinner than it is.
- Still estimated: flex tail route (needs a slot in one bezel end wall), what sits behind the board at the header end.

## Test-fit print of the whole case

`cad/build_test_print.py` splits both sheets at X = 124 mm (clear of all holes, posts and switch nuts, and giving 130 and 232 mm pieces) into four pieces for a 256 mm bed (Bambu X1C or P1),
in `printed/test_enclosure/`. The wrap pieces are turned so the sloped top lies flat on the bed, outer face down. The plastic stands in for the
steel at its real thickness (1 mm and 1.5 mm), so it is floppy but tests fit. Seven glue-on lap tabs (2 mm thick, 12 mm wide, 6 mm either side of the cut)
sit on the inside faces: three on the base plate (3 mm clear of the lid's lips), two on the underside of the front band of the top, one on the rear wall and one on the front wall. Each tab is
printed on one half and overhangs the other, alternating, so the halves register when glued. The tabs are for the printed test only; they are not in the steel files.
Supports are needed under the flanges and under the tab overhangs. Largest piece 232 x 167 x 58 mm. Slicer: 0.4 mm nozzle, 0.2 mm layers, thin-wall detection on (the sheets are only 2 to 4 lines wide, so they print as solid perimeters), supports everywhere (NOT "on build plate only": the folded edges stand over the part itself).

## Open items

- The board mounts are designed but not test-fitted: ESTIMATES.
- Footswitches measured from photos on 2026-12-25 (sizes in `cad/build_exploded.py`): set as low as they go, 23 mm deep inside, about 10 mm above the base, button 13.8 mm above the lid. Slot switches lie across the pedal, preset switches front to back with their tags towards the player.
- `pages/Case.dc.html`, `Inside.dc.html`, `Pedal3D.html`, `ScreenMount3D.html` and `SupportPost3D.html` are older drawings and don't show the present holes. Trust `step/`, `pages/Exploded3D/` and `pages/Chassis3D/`.
- Printed mock-up still to test: fit of the switches, posts and screen frame.

## End joint and end test piece (printed and test-fitted 2026-12-27: "very good")
The end walls stand 0.8 mm clear of the lid's front and rear (was 2.0) and their top corners are cut back a little. The lid's flanges start 12 mm in from each end, so the one-piece base
goes straight in from below: before this it would have caught at all four corners. The base plate stops 2.3 mm in at the front and rear.
At each corner the lid's end stays straight, parted from the folded lip by a 1.5 x 3.5 mm slit, because JLCCNC needs 6 mm of sheet past a bend in 1.5 mm steel. The end walls' tops
sit 0.5 mm below the lid, for bend tolerance and paint (they touched it before).
`cad/build_end_test.py` cuts a 30 mm slice off the right-hand end of both sheets to try this: `printed/end_test/End_test_lid.stl`, `End_test_base.stl`, or both on one plate.
No supports, 0.2 mm layers, 3 walls, 5 mm brim. `step/`, `printed/test_enclosure/` and the drawing all have this joint since 2026-12-28.

## Back panel: jacks on the PCB (2026-12-23; in the steel and test-print files since 2026-12-25, still to be tried with real parts)

Anthony wants the back jacks and the power socket on the circuit boards instead of on wires. `cad/build_back_panel.py` holds the layout, checks
the clearances and makes two flat strips to print (`printed/back_panel_test/`): the whole back, in two halves that clip together, with spare trial holes for the rocker and LED. Every size there marked ESTIMATE is still to be measured.
- `cad/build_screen_end_test.py` makes a flat 1.5 mm frame, the cable end of the screen opening, to try the bezel end piece, lid and right retainer together

- Two boards. **Main** (94 x 100 mm): on the right (Anthony's idea: the screen's cable comes out there), guitar in x = 238, foot pedal x = 268, amp out x = 304 (12 mm holes), the Seed and the input buffer. **Power** (50 x 47 mm, with the battery charger): on the left, USB-C
  at x = 60 with the charge light above it (z = 33). One 5-wire cable joins them.
- Screw-cap USB (firmware updates) x = 150, on a lead to the Seed's own USB socket. On/off snap-in rocker x = 99 (14 x 9 mm hole: the real switch fits it in 1.5 mm plastic, 2026-12-27), wired to the power board.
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
- Foot pedal between the two audio jacks, to keep input and output apart. Case earthed at one point (see Parts).
- Jacks: Neutrik NMJ4HCD2 (in, out) and NMJ6HCD2 (foot pedal, stereo). Centre 8.14 mm above the board, body 18.2 wide, 23.5 deep, 15.7 high (Neutrik drawing ST-NMJ6HCD2).
- Tight spots: the main board's front edge under the screen (about 15 mm), and the
  ribbon plug behind the screen, taken as 15 mm (ESTIMATE): about 7 mm is left above the main board at y = 75, so only low parts there.
- Once the sizes are measured, correct the holes in `build_back_panel.py` and `build_case.py` and rebuild the steel files, drawing and test case.

## Raised M3 collars, for the shop to review
JLCCNC wants the collars modelled in the STEP file, with a drawing (their email, 2026-12-28). `python3 cad/build_collar_review.py STEP_DIR`, then `python3 cad/drawing.py STEP_DIR collar`,
make `FOR_REVIEW_lid_with_collars` (.step and .pdf). Collar 3.5 mm outside, 2.5 mm tall with the sheet: ESTIMATES. Not for production; plain cut threads are the fallback.

## Chassis view
`pages/Chassis3D/` shows just the lid and base, with the new end joint, at the 60/30 height. Rebuild with `python3 cad/build_chassis_view.py STEP_DIR pages/Chassis3D`.

## Exploded view
`pages/Exploded3D/` is a web page with sliders that takes the whole pedal apart, both boards included (serve the folder; it loads `parts.json`).
Rebuild its parts with `python3 cad/export_board_outlines.py DIR` (needs KiCad 7) and `python3 cad/build_exploded.py DIR pages/Exploded3D`.
The second script also checks that nothing collides, and that both boards come out through the open bottom. The main board has to slide 10 mm forward and
tip its front edge down, as the jacks' threads would catch the lid's back flange. Board parts are simple blocks.

## Rebuilding

```
pip install cadquery matplotlib
mkdir out plastic
python3 cad/build_case.py out                  # the steel files, for step/
python3 cad/drawing.py out
python3 cad/build_case.py plastic plastic      # the same without the powder coat allowance, for the prints
python3 cad/build_test_print.py plastic out
python3 cad/build_end_test.py plastic out
python3 cad/build_screen_mount.py out
python3 cad/build_screen_support.py out
python3 cad/build_support_post.py out
python3 cad/build_board_mounts.py out
```
