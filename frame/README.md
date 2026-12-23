# The frame and its gift box

3D-printable parts around the Kindle: a picture frame that hangs on a wall
or stands on a plug-in stand, and a gift box that holds the frame, the stand
and the cable.

Everything comes from one parametric OpenSCAD file,
`kindle_bilderrahmen.scad`. The switch `kindle = "pw2"` selects the Kindle
Paperwhite 2, `"touch"` the Kindle Touch (2011). The variable names and the
detailed notes in `LIESMICH.md` are in German.

| Part | File | Printed in |
|---|---|---|
| Back: tray for the Kindle, cable opening, four screw holes, hub for the stand | `kindle_bilderrahmen_back_paperwhite2.stl` | black |
| Decorative frame, slides onto the back from above | `kindle_bilderrahmen_front_paperwhite2.stl` | yellow |
| Passepartout, a loose 1.2 mm plate (print-bed side is the visible side) | `kindle_bilderrahmen_passepartout_paperwhite2.stl` | black |
| Plug-in stand (insert at 45°, turn an eighth) | `kindle_bilderrahmen_aufsteller_paperwhite2.stl` | black |
| Plinths and stand board for standing upright with an angled cable | `kindle_bilderrahmen_sockel*_paperwhite2.stl`, `…_stellbrett_…` | black |
| Gift box: base, insert (stand cradle and cable channel), lid | `geschenkbox_*_paperwhite2.stl` | as you like |

The files without `_paperwhite2` are for the Kindle Touch. All parts print
without supports, flat side on the bed (designed on a Bambu Lab A1, PLA).
Print `kindle_bilderrahmen_teststueck.stl` first to check the sliding fit.

Render a part yourself:

```sh
podman run --rm -v "$PWD:/w:z" -w /w docker.io/openscad/openscad \
    openscad -D 'kindle="pw2"' -D 'part="front"' -o front.stl kindle_bilderrahmen.scad
```

The original box has a drawing pressed into its lid and a mark on its
underside. Both are left out here: the lid in this repository is plain.
`logo_trace.py` turns an SVG of your own into `deckel_bild.scad`
(then set `bx_img = true`), and `bx_sig` takes a short text for the
underside.

`fonts/Literata-SemiBold.ttf` is under the SIL Open Font License
(`fonts/Literata-OFL.txt`).
