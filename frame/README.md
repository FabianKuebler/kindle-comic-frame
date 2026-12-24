# The frame and its gift box

3D-printable parts around the Kindle: a picture frame that hangs on a wall
or stands on a plug-in stand, and a gift box that holds the frame, the stand
and the cable.

Everything comes from one parametric OpenSCAD file,
`kindle_bilderrahmen.scad`. The switch `kindle = "pw2"` selects the Kindle
Paperwhite 2, `"touch"` the Kindle Touch (2011). The variable names and the
comments in that file are German.

## Files

| Part | File | Printed in |
|---|---|---|
| Back: tray for the Kindle, cable opening, sliding rails, four screw holes, hub for the stand | `kindle_bilderrahmen_back_paperwhite2.stl` | black |
| Decorative frame, slides onto the back from above | `kindle_bilderrahmen_front_paperwhite2.stl` | yellow |
| Passepartout, a loose 1.2 mm plate | `kindle_bilderrahmen_passepartout_paperwhite2.stl` | black |
| Plug-in stand (88 × 70 × 6 mm, print lying flat) | `kindle_bilderrahmen_aufsteller_paperwhite2.stl` | black |
| Plinths and stand board for standing upright with an angled cable | `kindle_bilderrahmen_sockel*_paperwhite2.stl`, `…_stellbrett_…` | black |
| Gift box: base, insert, lid | `geschenkbox_*_paperwhite2.stl` | as you like |
| Test piece for the sliding fit (a corner of front and back) | `kindle_bilderrahmen_teststueck.stl` | |

The files without `_paperwhite2` are for the Kindle Touch;
`kindle_bilderrahmen_back_ohne_aufsteller.stl` is a back without the hub,
for hanging only.

Outer size for the Paperwhite 2: 193.5 × 132.8 × 20.2 mm (Touch:
187.8 × 135.8 × 21.2 mm). That fits a print bed of about 200 mm (Bambu Lab
A1, P1, X1, Ender 3), but not the A1 mini.

## Printing

- Print every part as it comes out of the STL: flat side on the bed, no
  supports. Designed on a Bambu Lab A1, where each part is a print of its
  own.
- PLA or PETG, 0.2 mm layers, 3 perimeters, 15 % infill.
- The passepartout's visible side is the one on the print bed. It takes on
  the texture of the plate: a fine grain on textured PEI, a gloss on a
  smooth plate.
- Print the test piece first (20 to 30 minutes) and slide the two halves
  together, with the same filament and settings as the frame. Too tight:
  raise `slide_gap` in the `.scad` (for example to 0.18). Loose: lower it
  (for example to 0.08).

## Assembly

1. To hang it, screw the back to the wall. There is a countersunk hole in
   each corner of the Kindle's tray; two screws (the upper ones) are enough.
   Use the back as the drilling template. Countersunk screws of 3.5 or 4 mm
   (head up to 8 mm) must sit flush, or the Kindle lies crooked. Leave about
   14 cm free above the frame, so the front can be pulled off upwards.
2. Put the Kindle into the back, display to the front. Lay the passepartout
   on it, print-bed side to the front. The walls of the back align it; no
   glue is needed.
3. Plug in the USB cable. The opening is on the left as seen from the
   front. It is open to the side (straight plug) and to the back (plug
   angled backwards).
4. Hold Kindle and passepartout with one hand. With the other, set the
   front onto the two rails from above and push it down until it stops and
   the two catches at the bottom snap in.
5. To open, pull the front off upwards. The back stays on the wall.
6. To stand it up, push the stand into the slot at the back at 45° and turn
   it an eighth: downwards for landscape, towards the cable side for
   portrait. The frame then leans back by 16°. Pull the stand off to hang
   the frame.
7. If the Kindle rattles when tapped, stick one or two thin felt dots onto
   the back wall behind it.

## Frame and passepartout on the Paperwhite 2

Measured bezels in portrait: 27.6 mm at the bottom (USB, logo), 18.9 mm at
the top, 13.3 mm at the sides. The display is 122.5 × 90.4 mm.

- In landscape the wide bottom edge with the USB socket is on the left. The
  display is not centred in the device; to centre it in the frame, the
  right wall is 8.7 mm thicker. Outside, the frame is symmetric.
- The moulding ends 1 mm before the display. Left and right a strip of the
  passepartout, 14.3 mm each, fills the gap.
- The passepartout is not symmetric (borders 26.5 and 17.8 mm). Put it in
  with the wide border on the USB side.
- The cable opening is 39 to 81 mm from the corner. The position of the
  socket on the Paperwhite was not measured again.

Options in the `.scad`: `usb_side` (`"left"`, `"right"`, `"both"`),
`stand = "none"` for a back without the hub, `home_hole = true` for the
Kindle Touch's home button.

## Standing upright with an angled cable

A plug angled backwards sticks out 13 mm behind the Kindle and would end up
in the table when the frame stands upright. The plinth solves that: put the
frame into its slanted slot from above, USB side down.

- 16° tilt, no stand needed, 140 × 78 × 30 mm. The middle is open down to
  the base plate, and the cable leaves at the back.
- Variants (`cr_style`): `voll` (one bar), `schuhe` (two short pieces at the
  ends), `flach` (20 mm high, 62 mm deep). `cr_tilt`, `cr_c` and `cr_floor`
  set tilt, play in the slot and height.
- Earlier plug-in feet were dropped: their pegs broke in the test.
- To use the stand upright instead, put frame and stand on the T-shaped
  stand board.

## Gift box

`part="box"` (base), `part="boxins"` (insert) and `part="boxlid"` (slip
lid). Outside 201 × 140 × 36 mm, about 200 to 220 g of filament for all
three. Print base and insert with the floor on the bed, the lid with its
top on the bed.

- The insert (12 mm high) has a rim the frame rests on, a recess for the
  stand and a round channel with small clamps for the cable; the plugs lie
  in the middle of the ring. Its floor is open under the stand and inside
  the ring, which is where you grip it to lift it out.
- Without the insert the box is smooth inside (33 mm deep) and can be used
  for something else.
- Two grip notches on the long sides help to lift the frame out
  (`bx_notch`).
- Other ways to hold stand and cable: `bx_ins="fest"` (built into the
  floor), `"platte"` (a loose tray), `"stecken"` (two plug-in parts).
- The original box has a drawing pressed into its lid and a mark on its
  underside. Both are left out here: the lid in this repository is plain.
  `logo_trace.py` turns an SVG of your own into `deckel_bild.scad` (then
  set `bx_img = true`), and `bx_sig` takes a short text for the underside.

## Rendering a part yourself

```sh
podman run --rm -v "$PWD:/w:z" -w /w docker.io/openscad/openscad \
    openscad -D 'kindle="pw2"' -D 'part="front"' -o front.stl kindle_bilderrahmen.scad
```

`fonts/Literata-SemiBold.ttf` is under the SIL Open Font License
(`fonts/Literata-OFL.txt`).
