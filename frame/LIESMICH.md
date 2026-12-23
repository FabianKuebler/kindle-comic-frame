# Bilderrahmen für Kindle Touch (4. Gen, 2011), Querformat

English summary: [`README.md`](README.md).

## Dateien
- `kindle_bilderrahmen_front.stl`: Zierrahmen mit Profilleiste
- `kindle_bilderrahmen_passepartout.stl`: Passepartout als eigenes Teil (zum separaten Drucken in einer anderen Farbe)
- `kindle_bilderrahmen_back.stl`: Rückteil mit Kindle-Wanne, Kabeldurchgang (Seite und hinten offen), Schiebeschienen, 4 Schraublöchern und Nabe für den Aufsteller
- `kindle_bilderrahmen_aufsteller.stl`: steckbarer Aufsteller (flach liegend drucken, 88 × 70 × 6 mm)
- `kindle_bilderrahmen_sockel_paperwhite2.stl`: Sockel zum Hochkant-Hinstellen mit 90°-Winkelkabel (Bodenplatte aufs Bett), dazu `_sockel_schuhe_` und `_sockel_flach_`
- `kindle_bilderrahmen_stellbrett_paperwhite2.stl`: Stellbrett für hochkant mit Aufsteller und Winkelkabel
- `kindle_bilderrahmen_back_ohne_aufsteller.stl`: Rückteil nur zum Aufhängen, ohne Nabe
- `kindle_bilderrahmen_teststueck.stl`: kleines Teststück (obere linke Ecke beider Teile), um die Schiebe-Passung zu prüfen
- `*_paperwhite2.stl`: dieselben Teile für den **Kindle Paperwhite 2** (back, front, passepartout, aufsteller)
- `kindle_bilderrahmen.scad`: Quelle mit allen Maßen als Parameter (OpenSCAD)

Außenmaß 187,8 × 135,8 × 21,2 mm. Passt auf jedes Druckbett ab ca. 195 mm (Bambu A1/P1/X1, Ender 3).
Auf den A1 mini (180 mm) passt es nicht.

## Druck
- Alle Teile so drucken, wie sie aus der STL kommen: flache Seite aufs Bett, keine Stützen.
  Auf dem A1 ist jedes Teil ein eigener Druck.
- PLA/PETG, 0,2 mm Schicht, 3 Perimeter, 15 % Infill
- Das Passepartout ist ein eigenes Teil (Platte in Kindle-Größe mit Ausschnitt, 171,8 × 119,8 × 1,2 mm, ca. 30 min).
  So kannst du den Zierrahmen bemalen und das Passepartout z. B. in Weiß drucken.
  **Sichtseite ist die Unterseite** (Druckbett-Seite): Sie bekommt die Struktur der Druckplatte,
  bei der Textured-PEI-Platte des A1 eine feine Körnung. Mit glatter Platte wird sie glänzend.
- **Zuerst das Teststück drucken** (ca. 20–30 min) und zusammenschieben:
  - zu stramm → `slide_gap` in der `.scad` erhöhen (z. B. 0,18)
  - wackelt deutlich → `slide_gap` verringern (z. B. 0,08)
  - Gleiche Einstellungen und Filament wie für den Rahmen verwenden.

## Zusammenbau und Aufhängen
1. Zierrahmen bemalen und trocknen lassen.
2. **Rückteil an die Wand schrauben:**
   - In jeder Ecke der Kindle-Tasche ist ein Senkloch. Quer oder hochkant, 2 Schrauben (die oberen) reichen, 4 halten besser.
   - Das Rückteil an die Wand halten, mit der Wasserwaage ausrichten und durch die Löcher anzeichnen. Das Rückteil ist die Bohrschablone.
   - Bohren und Dübel setzen, z. B. 5er Dübel mit **Senkkopfschraube 3,5 oder 4 mm** (Kopf bis 8 mm).
   - Die Schrauben fest anziehen, bis die Köpfe bündig in der Senkung liegen. Sie dürfen nicht überstehen, sonst liegt der Kindle schief.
   - Über dem Rahmen ca. 14 cm Platz lassen, damit sich der Zierrahmen nach oben abziehen lässt.
3. Den Kindle mit dem Display nach vorne ins Rückteil stellen. Er steht unten auf und sitzt dann mittig.
   Das Passepartout mit der **Druckbett-Seite nach vorne** auf den Kindle legen. Es hat Kindle-Größe,
   die Wände des Rückteils richten es aus. Kleber ist nicht nötig.
4. USB-Kabel einstecken. Der Durchgang ist auf der **linken** Seite (von vorne gesehen), 42 mm breit, 4 bis 8 cm von der Kindle-Ecke.
   Er ist seitlich offen (gerader Stecker, Kabel geht zur Seite raus) und hinten offen (nach hinten gewinkelter Stecker, Kabel geht hinter dem Rahmen weg).
5. Kindle und Passepartout mit einer Hand festhalten. Mit der anderen den Zierrahmen von oben auf die
   beiden Schienen links und rechts setzen und nach unten schieben, bis er oben anschlägt und unten
   die zwei Rastnasen einrasten. Über die Nasen braucht es einen leichten Druck.
6. Zum Öffnen den Zierrahmen nach oben abziehen. Das Rückteil bleibt an der Wand.
7. **Hinstellen:** Aufsteller schräg (45°) in den Schlitz hinten stecken und eine Achteldrehung drehen:
   nach unten = quer, zur Kabelseite = hochkant. Neigung 16°. Hochkant steht der Rahmen auf der Kabelseite,
   das Kabel geht hinten raus und neben dem Aufsteller weg. Zum Aufhängen den Aufsteller abziehen.
8. Die Power-Taste liegt nur ca. 7,5 mm tief im Durchgang.
9. Klappert der Kindle beim Antippen, hinten 1–2 dünne Filzpunkte auf die Rückwand kleben.

## Leiste und Passepartout
Gemessene Ränder: Seiten je 14,5 mm, oben 24 mm, unten 24,5 mm. Daraus ergibt sich ein Display von 123,5 × 91 mm.
- Der Rahmen sitzt eng um den Kindle (7,5 mm Wand mit Schiebeschiene).
- Oben und unten (im Querformat) deckt die Leiste den schmalen 14,5-mm-Rand direkt ab. Zum Display bleiben 1,5 mm Luft.
- Links und rechts liegt der breite 24-mm-Rand. Dort füllt das Passepartout mit einem 10,25 mm breiten Streifen die Lücke. Der Rest des Passepartouts liegt unsichtbar unter der Leiste.
- Der sichtbare Ausschnitt ist 125,5 × 94 mm groß und sitzt mittig, links und rechts gleich breit.

Anpassen in der `.scad`:
- Seite des Kabeldurchgangs: `usb_side = "left"` (aktuell), `"right"` oder `"both"`
- Ohne Nabe für den Aufsteller: `stand = "none"`
- Loch für die Home-Taste: `home_hole = true`

STL neu erzeugen (im Ordner):
```
podman run --rm -v "$PWD:/w:z" -w /w docker.io/openscad/openscad openscad -D 'part="front"' -o kindle_bilderrahmen_front.stl kindle_bilderrahmen.scad
podman run --rm -v "$PWD:/w:z" -w /w docker.io/openscad/openscad openscad -D 'part="back"'  -o kindle_bilderrahmen_back.stl  kindle_bilderrahmen.scad
```

## Paperwhite 2
In der `.scad` umschalten mit `kindle = "pw2"`.
- Gemessene Ränder (hochkant): unten 27,6 mm (USB, Logo), oben 18,9 mm, Seiten 13,3 mm -> Display 122,5 × 90,4 mm.
- Im Querformat liegt die breite Unterkante mit USB **links**. Das Display sitzt nicht mittig im Gerät;
  damit es mittig im Rahmen sitzt, ist die rechte Wand 8,7 mm dicker. Außen ist der Rahmen symmetrisch.
- Außenmaß 193,5 × 132,8 × 20,2 mm. Leiste 1 mm vor dem Display, Passepartout-Streifen links und rechts je 14,3 mm.
- Kabeldurchgang wie beim Touch: links, 39–81 mm von der Ecke. Die Lage der Buchse am Paperwhite ist nicht nachgemessen.
- Teststück und Schiebepassung sind identisch mit der Touch-Version.
- Das Passepartout ist **nicht symmetrisch** (Ränder 26,5 / 17,8 mm), weil das Display im Gerät versetzt sitzt.
  Einlegen: Druckbett-Seite nach vorne, **breiter Rand auf die USB-Seite** (links). Sichtbar sind dann links und rechts je 14,3 mm.

STL für den Paperwhite neu erzeugen: zusätzlich `-D 'kindle="pw2"'` angeben.

## Hochkant stehen mit 90°-Winkelkabel
Der Winkelstecker (nach hinten gewinkelt) steht hinten 13 mm unter die Kindle-Rückseite und läge hochkant im Tisch.
Dafür gibt es den **Sockel**: Rahmen hochkant, USB-Seite unten, von oben in den schrägen Schlitz stellen.
- Neigung 16°, kein Aufsteller nötig. Sockel 140 × 78 × 30 mm.
- In der Mitte ist der Sockel bis auf die Bodenplatte offen: Stecker ca. 1,4 mm über der Platte, Kabel geht hinten raus.
- Die früheren Steckfüße sind entfallen (Zapfen zu schwach, beim Test abgebrochen).
- Anpassen: `cr_tilt` (Neigung), `cr_c` (Luft im Schlitz), `cr_floor` (Höhe der Auflage).
- Abwandlungen (`cr_style`): `voll` (eine Leiste), `schuhe` (zwei kurze Teile an den Enden), `flach` (20 mm hoch, 62 mm tief).

**Stellbrett + Aufsteller:** Wer hochkant den Aufsteller benutzen will: Rahmen und Aufsteller beide auf das
T-förmige Stellbrett stellen (Neigung bleibt 16°). Mulde unter dem Stecker, Kabelrinne neben der Aufsteller-Spitze.

## Geschenkbox (Paperwhite 2)

`part="box"` (Unterteil), `part="boxins"` (Einsatz) und `part="boxlid"` (Stülpdeckel), Dateien `geschenkbox_*_paperwhite2.stl`,
Alle drei ohne Stützen. Teststück der Rinne: `part="rinne_test"`.

- Spar-Version: Wand 2,8 mm, Boden 1,2 mm, Deckelplatte 1,6 mm. Unterteil ca. 70 cm³, Einsatz ca. 44 cm³, Deckel ca. 64 cm³,
  zusammen ca. 178 cm³ (ca. 200–220 g). Außen 201 × 140 × 36 mm.
- Unten liegt ein herausnehmbarer Einsatz (`bx_ins="einsatz"`, 12 mm hoch): 2-mm-Rand, auf dem der Rahmen liegt, 0,8-mm-Boden
  (unter dem Aufsteller und in der Ringmitte offen, dort greift man ihn zum Herausheben).
  Darin der Aufsteller hochkant am linken Rand in einer Mulde aus Stegen und das Kabel in einer runden Rinne
  (außen Ø 106, 9,4 mm breit) mit Klemmnasen und zwei gegenüberliegenden Durchlässen. Die Stecker liegen in der Ringmitte.
- Ohne Einsatz ist die Box innen glatt (33 mm tief) und lässt sich weiterverwenden.
- Darüber der Rahmen mit Kindle, Zierrahmen nach oben. Zwei Griffmulden an den langen Seiten zum Herausheben (`bx_notch`).
  Ohne Griffmulden (`bx_notch=false`) ein Stoffband (ca. 2 cm breit) quer unter den Rahmen legen und daran herausheben.
- Andere Varianten: `bx_ins="fest"` (alles im Boden, Absatz `bx_ledge`),
  `"platte"` (Einlegeboden), `"stecken"` (Rinne und Mulde als zwei Steckteile auf Nocken). Alternative zur Rinne: `bx_cable="kern"` (nur bei `fest`).
- Unterseite: auf Wunsch ein Zeichen 0,6 mm tief eingeprägt, unten rechts, wenn man die Box nach vorn umdreht (`bx_sig`),
  Schrift Literata SemiBold wie in der App des Rahmens (`fonts/Literata-SemiBold.ttf`, OFL).
- Deckel: Zierlinie, auf Wunsch ein Bild unten rechts (`bx_img`, `deckel_bild.scad`, aus einer eigenen SVG mit `logo_trace.py`; das Bild des Originals ist nicht Teil dieses Repositorys).
  Optional Text (`bx_text`, Schrift in `fonts/`) oder Sichtfenster (`bx_window`).
- Druck: Unterteil und Einsatz Boden aufs Bett, Deckel Oberseite aufs Bett.
