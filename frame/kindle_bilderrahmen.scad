// Bilderrahmen für Kindle Touch (4. Gen, 2011, B011) oder Paperwhite 2 (kindle = "pw2") – Querformat
//
// Zwei Teile:
//   part = "front"    -> Zierrahmen mit Bilderrahmen-Profil (Gehrungsecken)
//   part = "back"     -> Rückteil: Wanne für den Kindle, USB-Durchgang, 2 Schraublöcher für die Wand
//   part = "assembly" -> Vorschau zusammengebaut (nicht drucken)
//
// Montage: Kindle in die Wanne legen (Display nach oben), USB-Kabel (normaler
// gerader Stecker) durch den seitlichen Durchgang einstecken, Zierrahmen von oben
// auf die Schiebeschienen schieben. Ohne Werkzeug wieder nach oben abziehbar.
//   part = "test"     -> Teststück für die Schiebe-Passung (zuerst drucken)
//
// Aufsteller: stand = "A" -> Rückteil mit Bajonett-Nabe, part = "standA" -> Steckfuß.
//   Kopf schräg (45°) in den Schlitz der Rückwand stecken und eine Achteldrehung drehen:
//   nach unten = quer, zur Kabelseite = hochkant. Zum Aufhängen abziehen.
//
// Druck: beide Teile so, wie sie exportiert werden (flache Seite aufs Bett),
// keine Stützen nötig.

use <fonts/Literata-SemiBold.ttf>
use <deckel_bild.scad>

part = "assembly"; // [front, back, mat, test, standA, cradle, stellbrett, box, boxlid, rinne_test, boxins, assembly]

/* [Ständer] */
// none = nur zum Aufhängen. A = mit Nabe für den abnehmbaren Steckfuß
stand = "A"; // [none, A]
// Lage der Ständerteile: print = Drucklage, sonst eingebaut im Koordinatensystem des Rückteils (Vorschau / Viewer)
pose = "print"; // [print, landscape, portrait]

/* [Kindle] */
// touch = Kindle Touch (4. Gen, 2011), pw2 = Kindle Paperwhite 2 (6. Gen, 2013)
kindle = "touch"; // [touch, pw2]
PW = kindle == "pw2";
k_w = PW ? 169.0 : 172.0;   // lange Kante (im Querformat horizontal)
k_h = PW ? 117.0 : 120.0;   // kurze Kante
k_d = PW ? 9.1 : 10.1;      // Dicke
// Ränder ums Display, im Querformat. Touch: praktisch mittig.
// Paperwhite 2 (gemessen, hochkant): unten 27,6 / oben 18,9 / Seiten 13,3.
// Die breite Unterkante (USB) liegt im Querformat links. Der Rahmen bleibt außen
// symmetrisch zum Display: dafür ist die rechte Wand um den Unterschied dicker.
bez_l = PW ? 27.6 : 24.5;   // links (Seite mit USB)
bez_r = PW ? 18.9 : 24.0;   // rechts
bez_tb = PW ? 13.3 : 14.5;  // oben/unten
x_extra = PW ? bez_l - bez_r : 0;   // zusätzliche Wand rechts

/* [Spiel] */
gap_xy = 0.4;  // Luft je Seite (Kindle liegt unten auf, die Tasche ist so versetzt, dass er dann mittig sitzt)
gap_z  = 0.4;  // Luft in der Tiefe
slide_gap = 0.12; // Spiel der Schiebeschiene je Flanke (größer = leichtgängiger)

/* [Zierrahmen] */
// Rahmen sitzt eng um den Kindle. Die Leiste deckt den schmalen Rand (14,5 mm)
// direkt ab, das Passepartout nur den breiten Rand (24 mm) links und rechts.
cover  = PW ? 12.3 : 13;   // so weit greift die Leiste oben/unten über die Kindle-Kante (Touch: 1,5 mm, PW2: 1 mm Luft zum Display)
wall   = 7.5;  // Wand im Rückteil neben dem Kindle (trägt die Schiebeschienen)
prof_h = 6.5;  // Höhe der Profilleiste

/* [Passepartout] */
mat_t      = 1.2;    // Dicke. Eigenes Teil: Platte in Kindle-Größe, liegt lose auf dem Kindle
                     // in der Tasche und wird von deren Wänden ausgerichtet. Kein Kleber nötig.
                     // Sichtseite = Druckbett-Seite (Struktur der Druckplatte)
// gemessen: Rand seitlich 14,5 / oben 24 / unten (Home) 24,5 -> Display 91 x 123,5
mat_open_w = k_w - bez_l - bez_r + 2;  // Öffnung, lange Seite (Display + 2 x 1 mm): Touch 125,5, PW2 124,5
// kurze Seite: kein Passepartout, dort begrenzt die Leiste selbst
screen_off = 0;      // Öffnung mittig (gemessen: Display nur 0,25 mm außermittig) -> links = rechts
home_side  = "left"; // wo im Querformat die Home-Taste liegt: "left" oder "right"
home_hole  = false;  // Loch für die Home-Taste
home_from_edge = 16; // Mitte Home-Taste ab Kindle-Kante (geschätzt)

/* [Rückteil] */
back_t = 3.0;  // Rückwand
// Befestigung: Rückteil wird mit Senkkopfschrauben direkt an die Wand geschraubt.
// 4 Löcher, eins in jeder Ecke der Kindle-Tasche: quer oder hochkant, 2 oder 4 Schrauben.
// Die Köpfe liegen versenkt in der Tasche, der Kindle deckt sie ab.
screw_d    = 4.4;   // Loch (für 3,5- oder 4-mm-Schrauben)
screw_head = 8.6;   // Senkung (Kopfdurchmesser bis ca. 8 mm)
screw_in   = 6;     // Lochmitte ab Taschenecke
win_in     = 12;    // Rückfenster: Rand um das Fenster (trägt die Schraubenköpfe)

// Stromkabel: Durchgang durch die Seite, unten (Wandseite) ebenfalls offen,
// damit auch ein nach hinten gewinkelter Stecker passt.
usb_side  = "left";  // "left", "right" oder "both"
usb_from  = 40;      // freie Bahn ab ... mm von beiden Ecken der kurzen Kindle-Kante
usb_extra = 1;       // zusätzliche Luft je Ende
usb_under = 2;       // hinten: so weit reicht die Aussparung unter den Kindle

$fn = 48;
e = 0.01;

// ---------- abgeleitete Maße ----------
pw = k_w + 2*gap_xy;            // Tasche
ph = k_h + 2*gap_xy;
pd = k_d + mat_t + gap_z;       // Platz für Kindle + Passepartout
mold_w = cover + gap_xy + wall; // Leistenbreite ab Fensterkante
ow = pw + 2*wall + x_extra;     // Außenmaß
oh = ph + 2*wall;
win_w = ow - 2*mold_w;          // Sichtfenster der Leiste (mittig über dem Display)
win_h = oh - 2*mold_w;
border = wall;                  // Wandbreite im Rückteil
back_h = back_t + pd;
cx = ow/2; cy = oh/2;

// ---------- Profil (d = Abstand von Fensterkante, z = Höhe) ----------
function arc(c, r, a0, a1, n=10) = [for (i=[0:n]) let(a=a0+(a1-a0)*i/n) [c[0]+r*cos(a), c[1]+r*sin(a)]];
pr = 3;   // Radius Hohlkehle / Außenrundung
profile = concat(
    [[0, 0], [0, 1.5]],
    [[2, 3.5]],                                   // Fase zum Bild hin
    arc([4, 3.5 + pr], pr, 270, 360),             // Hohlkehle
    arc([mold_w - pr, prof_h - pr], pr, 90, 0),   // Rundung außen
    [[mold_w, 0]]
);

// Profil entlang des Rechtecks mit Gehrungsecken
module molding() {
    n = len(profile);
    sg = [[1,1], [-1,1], [-1,-1], [1,-1]];
    pts = [for (c=[0:3]) for (p=profile)
        [cx + sg[c][0]*(win_w/2 + p[0]), cy + sg[c][1]*(win_h/2 + p[0]), p[1]]];
    fcs = [for (c=[0:3]) for (i=[0:n-1])
        let(c2=(c+1)%4, i2=(i+1)%n)
        [c*n+i, c2*n+i, c2*n+i2, c*n+i2]];
    polyhedron(pts, fcs, convexity=6);
}

// ---------- Schiebeverschluss ----------
// Schiebeverschluss: Schwalbenschwanz-Schienen auf der linken und rechten Wand des
// Rückteils, passende Nuten im Zierrahmen. Zierrahmen wird von oben aufgeschoben,
// bis das geschlossene Nutende oben auf dem Schienenende aufsitzt.
rail_c = wall - 2.75;  // Schienenmitte ab Außenkante
rail_b = 3.0;          // Breite unten (am Rückteil)
rail_t = 5.4;          // Breite oben (Hinterschnitt, ca. 27° Flanke)
rail_h = 2.4;          // Höhe
roof_gap = 0.4;        // Luft über der Schiene (Nutdecke ist eine Brücke und hängt etwas durch)
stop_len = 4;          // so weit vor der Oberkante endet die Nut (Anschlag)
// Rastnase gegen versehentliches Hochschieben (unten, im Zierrahmen eine Mulde)
bump_h = 0.4; bump_d = 4;    // Schiene erlaubt ca. 0,24 mm Abheben -> ca. 0,15 mm Rastweg beim Drüberschieben
bump_pos = [[ow*0.3, wall/2], [ow*0.7, wall/2]];

module rail_profile(g=0) {   // Querschnitt in x (ab Außenkante) / z
    // Nut (g > 0): Flanken parallel zur Schiene, damit das Spiel überall g ist
    rg = g > 0 ? roof_gap : 0;
    tw = rail_t/2 + g + rg*(rail_t - rail_b)/(2*rail_h);
    polygon([[rail_c - rail_b/2 - g, -1], [rail_c + rail_b/2 + g, -1],
             [rail_c + rail_b/2 + g, 0], [rail_c + tw, rail_h + rg],
             [rail_c - tw, rail_h + rg], [rail_c - rail_b/2 - g, 0]]);
}
// Schiene/Nut entlang y von y0 bis y1, links und rechts gespiegelt
module rails(y0, y1, g=0) {
    for (m = [0, 1]) translate([m*ow, 0, 0]) mirror([m, 0, 0])
        translate([0, y1, 0]) rotate([90, 0, 0]) linear_extrude(y1 - y0) rail_profile(g);
}

hs = home_side == "left" ? -1 : 1;   // Richtung zur Home-Taste (Gehäuseunterkante)

// Passepartout als eigenes Teil: Platte in Kindle-Größe mit Ausschnitt.
// Sichtbar sind nur die Streifen links/rechts, der Rest liegt unter der Leiste.
mat_x0 = border + gap_xy + 0.1;   // Lage im Rahmen (liegt wie der Kindle unten auf)
mat_y0 = border + gap_xy;
module mat() {
    difference() {
        translate([mat_x0, mat_y0, 0]) cube([k_w - 0.2, k_h - 0.2, mat_t]);
        // Display liegt von der Home-Seite weg versetzt
        translate([cx - hs*screen_off - mat_open_w/2, cy - 0.1 - (win_h + 0.6)/2, -1])
            cube([mat_open_w, win_h + 0.6, mat_t + 2]);
        if (home_hole) translate([cx + hs*(k_w/2 - home_from_edge), cy, -1])
            cylinder(d = 14, h = mat_t + 2);
    }
}

module front() {
    difference() {
        molding();
        // Nuten: unten offen, oben geschlossen (Anschlag)
        rails(-1, oh - stop_len + 0.2, slide_gap);
        // Einführfase an der Nutmündung (gegen Elefantenfuß)
        for (m = [0, 1]) translate([m*ow, 0, 0]) mirror([m, 0, 0])
            translate([rail_c, -1, -e]) rotate([-90, 0, 0])
                linear_extrude(oh - stop_len + 1.2) polygon([[-rail_b/2 - slide_gap - 0.5, 0], [rail_b/2 + slide_gap + 0.5, 0], [0, -1]]);
        // Mulden für die Rastnasen
        for (p = bump_pos) translate([p[0], p[1], -e]) cylinder(d1 = bump_d + 0.6, d2 = 1, h = bump_h + 0.2);
    }
}

// ---------- Wandschraube (Senkkopf, Kopf liegt bündig mit dem Taschenboden) ----------
module screw_hole() {
    translate([0, 0, -e]) cylinder(d = screw_d, h = back_t + 2*e);
    translate([0, 0, back_t - (screw_head - screw_d)/2]) cylinder(d1 = screw_d, d2 = screw_head, h = (screw_head - screw_d)/2 + e);
    translate([0, 0, back_t]) cylinder(d = screw_head, h = 1);
}

// ---------- Rückteil ----------
module back() {
    difference() {
        union() {
            back_base();
            if (stand == "A") standA_back_add();
        }
        if (stand == "A") standA_back_cut();
    }
    if (stand == "A") standA_back_post();
}
module back_base() {
    px = border; py = border;     // Taschenursprung
    difference() {
        union() {
            cube([ow, oh, back_h]);
            translate([0, 0, back_h]) rails(0, oh - stop_len);
            for (p = bump_pos) translate([p[0], p[1], back_h - e]) cylinder(d1 = bump_d, d2 = 1.2, h = bump_h + e, $fn = 24);
        }
        // Kindle-Tasche: unten ohne Luft, damit der aufliegende Kindle mittig sitzt
        translate([px, py + gap_xy, back_t]) cube([pw, ph - gap_xy, pd + 1]);
        // Kabeldurchgang: Seite und Rückwand offen (schneidet auch die Schiene)
        for (sd = [0, 1]) if (usb_side == "both" || (sd == 0 ? usb_side == "left" : usb_side == "right")) {
            ux = sd == 0 ? -1 : px + pw - usb_under;
            translate([ux, py + gap_xy + usb_from - usb_extra, -1])
                cube([wall + 1 + usb_under, k_h - 2*usb_from + 2*usb_extra, back_h + rail_h + 3]);
        }
        // Rückfenster: Lautsprecher, Material sparen
        translate([px + win_in, py + win_in, -e]) cube([pw - 2*win_in, ph - 2*win_in, back_t + 2*e]);
        // 4 Schraublöcher, je eins pro Ecke
        for (x = [px + screw_in, px + pw - screw_in], y = [py + gap_xy + screw_in, py + ph - screw_in])
            translate([x, y, 0]) screw_hole();
    }
}


// =====================================================================
// Ständer
// =====================================================================
// Rückfenster (für die Stege, die Nabe/Drehteller im Fenster tragen)
winx0 = border + win_in; winx1 = border + pw - win_in;
winy0 = border + win_in; winy1 = border + ph - win_in;
module win_bar_x(y, x0, x1, w) translate([x0, y - w/2, 0]) cube([x1 - x0, w, back_t]);
module win_bar_y(x, y0, y1, w) translate([x - w/2, y0, 0]) cube([w, y1 - y0, back_t]);
module sector2d(r, a0, a1, n = 24) polygon(concat([[0, 0]], [for (i = [0:n]) let(a = a0 + (a1 - a0)*i/n) [r*cos(a), r*sin(a)]]));

// ---------- Variante A: Steckfuß mit Bajonett ----------
// Flache Stütze (6 mm, liegend gedruckt) mit Hammerkopf. Die Nabe sitzt gleich weit von der
// Unterkante (quer) wie von der linken Kante (hoch): gleiche Neigung in beiden Lagen.
// Kopf schräg (45°) durch den Schlitz, Achteldrehung: nach oben/unten = quer, waagrecht = hoch.
// Der Kopf ist unsymmetrisch (langer Flügel zeigt nach oben), verkehrt herum passt er nicht.
a_tilt  = 16;       // Neigung nach hinten (Grad)
a_c     = oh/2;     // Nabe bei (a_c, a_c)
a_t     = 6;        // Dicke der Stütze
a_neck  = 8;        // Halsbreite
a_wl    = 12;       // langer Flügel ab Achse
a_ws    = 9;        // kurzer Flügel ab Achse
a_skin  = 1.4;      // Rückwand-Haut vor dem Kopf (7 Schichten à 0,2)
a_wing  = 1.3;      // Flügeldicke (liegt zwischen Haut und Kindle)
a_play  = 0.1;      // axiales Spiel
a_det   = 0.4;      // Höhe der Rastnoppen (0 = ohne)
a_hub_r = 17; a_bar = 14;
a_sh_up = 32; a_sh_dn = 20;      // Anlagekante an der Rückwand, ober-/unterhalb der Nabe
a_foot0 = 52; a_foot1 = 68;      // Fuß: Abstand hinter der Rückwand
a_rib   = 7;                     // Stegbreite der Stütze
a_hole_r = sqrt(a_neck*a_neck + a_t*a_t)/2 + 0.3;
function a_tp(r) = r*tan(a_tilt) - a_c;   // Tischlinie in Stützen-Koordinaten (p nach oben, r nach hinten)

module standA_body2d() polygon([[a_sh_up, 0], [-a_sh_dn, 0], [a_tp(a_foot0), a_foot0], [a_tp(a_foot1), a_foot1], [a_sh_up, a_rib]]);
module standA_2d() {
    difference() {
        offset(r = 1.5) offset(delta = -1.5) standA_body2d();
        offset(r = 3) offset(delta = -a_rib - 3) standA_body2d();
    }
    translate([-a_neck/2, -(a_skin + a_play)]) square([a_neck, a_skin + a_play + 2]);
    translate([-a_ws, -(a_skin + a_play + a_wing)]) square([a_ws + a_wl, a_wing]);
}
module standA_print() linear_extrude(a_t) standA_2d();   // Drucklage: flach liegend
// eingebaut (quer): p -> +y, r -> -z, Dicke -> x
module standA_placed(po) translate([a_c, a_c, 0]) rotate(po == "portrait" ? -90 : 0)
    multmatrix([[0, 0, -1, 0], [1, 0, 0, 0], [0, -1, 0, 0]]) translate([0, 0, -a_t/2]) standA_print();

module a_head2d(g) translate([-a_ws - g, -a_t/2 - g]) square([a_ws + a_wl + 2*g, a_t + 2*g]);
module standA_back_add() {
    translate([a_c, a_c, 0]) cylinder(r = a_hub_r, h = back_t);
    win_bar_y(a_c, winy0 - 1, winy1 + 1, a_bar);
    win_bar_x(a_c, winx0 - 1, a_c + a_sh_up + 8, a_bar);
}
module standA_back_cut() translate([a_c, a_c, 0]) {
    // Einsteckschlitz durch die Haut
    translate([0, 0, -e]) linear_extrude(a_skin + 2*e) { circle(r = a_hole_r); rotate(45) a_head2d(0.25); }
    // Drehraum für den Kopf: 0° (hoch) bis 90° (quer), die Enden sind die Anschläge
    translate([0, 0, a_skin]) linear_extrude(back_t) { circle(r = a_hole_r); for (a = [0:5:90]) rotate(a) a_head2d(0.3); }
}
module standA_back_post() if (a_det > 0) translate([a_c, a_c, a_skin - e])
    for (p = [[a_t/2 + 1.3, a_wl - 1], [a_wl - 1, a_t/2 + 1.3]]) translate([p[0], p[1], 0]) cylinder(d1 = 2, d2 = 0.8, h = a_det + e, $fn = 16);

// ---------- Sockel für hochkant (USB-Seite unten, 90°-Winkelstecker nach hinten) ----------
// Standleiste, in die der Rahmen hochkant gestellt wird. Ein schräger Schlitz hält ihn
// mit cr_tilt nach hinten geneigt, ein Aufsteller ist nicht nötig. In der Mitte ist der
// Sockel bis auf die Bodenplatte offen: dort sitzen Winkelstecker und Kabel, das Kabel
// läuft hinten heraus. Druck: so wie exportiert, Bodenplatte aufs Bett, keine Stützen.
cr_style = "voll";  // [voll, schuhe, flach] voll = eine Leiste, schuhe = zwei kurze Teile, flach = niedriger und kürzer
cr_tilt  = 16;      // Neigung
cr_c     = 0.5;     // Luft im Schlitz je Seite
cr_floor = 7;       // Höhe der Auflage (hintere untere Rahmenkante)
cr_base  = 2.4;     // Bodenplatte
cr_lip   = cr_style == "flach" ? 6 : 9;     // vordere Lippe: Höhe über der Auflage
cr_rear  = cr_style == "flach" ? 20 : 30;   // hintere Stütze: Höhe über dem Tisch
cr_back  = cr_style == "flach" ? 54 : 70;   // Tiefe hinter der Rahmenvorderkante (Kippsicherheit)
cr_front = 8;       // Lippe vor dem Rahmen
cr_end   = 3;       // Endwände links/rechts
cr_chan  = 44;      // Breite der Kabelöffnung in der Mitte
fr_d     = back_h + prof_h;          // Rahmentiefe
cr_len   = oh + 2*cr_c + 2*cr_end;   // Länge (hochkant steht die Kante mit Länge oh unten)
// Rahmenquerschnitt im Sockel: u = Tiefe ab Vorderseite, v = Höhe ab Unterkante
function cr_pt(u, v) = let(t = cr_tilt, zr = cr_floor + (fr_d + cr_c)*sin(t))
    [u*cos(t) + v*sin(t), -u*sin(t) + v*cos(t) + zr];
module cr_slot2d() polygon([cr_pt(-cr_c, 0), cr_pt(fr_d + cr_c, 0), cr_pt(fr_d + cr_c, 400), cr_pt(-cr_c, 400)]);
module cr_body2d() {
    t = cr_tilt; zr = cr_floor + (fr_d + cr_c)*sin(t);
    vr = (cr_rear - zr + (fr_d + cr_c)*sin(t))/cos(t);      // Höhe auf der Rückseite, wo die Stütze endet
    yr = (fr_d + cr_c)*cos(t) + vr*sin(t);
    vl = cr_lip/cos(t);
    yl = -cr_c*cos(t) + vl*sin(t);
    polygon([[-cr_front, 0], [cr_back, 0], [cr_back, cr_base], [yr + 14, cr_rear], [yr - 1, cr_rear],
             [yl + 1, cr_floor + cr_lip], [-cr_front, cr_floor + cr_lip]]);
}
// Sockel-Koordinaten: x entlang der Kante, y Tiefe (Rahmenvorderseite bei y≈0, hinten +y), z hoch
module cradle() {
    difference() {
        rotate([90, 0, 90]) linear_extrude(cr_len) cr_body2d();
        translate([cr_end, 0, 0]) rotate([90, 0, 90]) linear_extrude(cr_len - 2*cr_end) cr_slot2d();
        // Kabelöffnung in der Mitte: ab knapp hinter der Vorderlippe bis hinten offen
        translate([cr_len/2 - cr_chan/2, cr_pt(-cr_c, 0)[0] + 4, cr_base]) cube([cr_chan, cr_back + 10, 100]);
        // Schuhe: nur die beiden Enden bleiben stehen
        if (cr_style == "schuhe") translate([cr_end + cr_shoe, -50, -1]) cube([cr_len - 2*cr_end - 2*cr_shoe, 200, 100]);
    }
}
cr_shoe = 30;   // Länge eines Schuhs (ohne Endwand)

// ---------- Stellbrett: hochkant mit Aufsteller und 90°-Winkelstecker ----------
// Rahmen und Aufsteller stehen beide auf dem Brett, die Neigung bleibt 16°. Unter dem Stecker
// ist eine Mulde, von dort führt eine Kabelrinne neben der Aufsteller-Spitze nach hinten.
// T-Form: Leiste unter der Rahmenkante, Steg nach hinten unter die Aufsteller-Spitze.
sb_t     = 6.5;              // Brettdicke
sb_len   = oh + 8;           // Länge der Leiste
sb_strip = 28;               // Tiefe der Leiste (Rahmen-Auflage liegt bei y = 14)
sb_spine = 36;               // Breite des Stegs
sb_depth = 90;               // Gesamttiefe (Aufsteller-Spitze bei y = 68..84)
module stellbrett() {
    m = sb_len/2;
    difference() {
        union() {
            cube([sb_len, sb_strip, sb_t]);
            translate([m - sb_spine/2, 0, 0]) cube([sb_spine, sb_depth, sb_t]);
            // kleine Rippen vorne gegen Wegrutschen (nur an den Enden, nicht vor dem Stecker)
            for (x = [2, sb_len - 40]) translate([x, 2, sb_t - e]) cube([38, 3, 2]);
        }
        // Mulde unter dem Stecker
        translate([m - 10, 3, 1.5]) cube([20, 26, sb_t]);
        // Kabelrinne neben der Aufsteller-Spitze nach hinten
        translate([m + 7, 20, sb_t - 3.5]) cube([6, sb_depth, 4]);
    }
}

// Rahmen-Koordinaten (Rückteil) -> Sockel: hochkant, USB-Seite (x=0) unten
module frame_in_cradle() {
    t = cr_tilt; zr = cr_floor + (fr_d + cr_c)*sin(t);
    translate([0, 0, zr]) rotate([-cr_tilt, 0, 0])           // Neigung nach hinten (+y)
        multmatrix([[0, -1, 0, oh + cr_end + cr_c], [0, 0, -1, fr_d], [1, 0, 0, 0], [0, 0, 0, 1]]) children();
}

module stand_parts(po) {
    if (stand == "A") standA_placed(po);
}

// ---------- Geschenkbox: Rahmen (mit Kindle) + Aufsteller ----------
// Unten liegt der Aufsteller in einer Mulde aus Stegen, daneben ist Platz fürs Kabel.
// Darüber liegt der Rahmen mit der Zierleiste nach oben auf einem umlaufenden Absatz
// (und auf den Stegen). Stülpdeckel über den inneren Rand. Zwei Griffmulden an den
// langen Seiten, damit man den Rahmen herausheben kann; der Deckel verdeckt sie.
// Druck: Unterteil mit dem Boden aufs Bett, Deckel mit der Oberseite aufs Bett. Keine Stützen.
bx_c     = 0.8;    // Luft um den Rahmen je Seite
bx_floor = 1.2;    // Boden
bx_low   = 12;     // unteres Fach (Aufsteller 6 mm, Kabel bis 12 mm)
bx_ledge = 2.5;    // Breite des umlaufenden Absatzes, auf dem der Rahmen liegt (Rahmen liegt ca. 1,7 mm auf)
bx_top   = 0.8;    // Luft über dem Rahmen bis zum Deckel
bx_lip   = 1.2;    // innerer Rand (über ihn wird der Deckel gestülpt)
bx_wall  = 2.8;    // Außenwand des Unterteils
bx_step  = 12;     // Höhe der Außenwand (Deckel sitzt darauf)
bx_lc    = 0.3;    // Luft Deckel / Rand je Seite
bx_lidt  = 1.6;    // Deckelplatte (Bild 0,8 tief, darüber bleiben 0,8 mm)
bx_text  = "";     // Text im Deckel (vertieft)
bx_font  = "Liberation Sans:style=Bold";   // Schrift für den Text im Deckel
bx_tsize = 0;      // Schriftgröße, 0 = automatisch (Mitte: 16, mit Fenster: im oberen Rand)
bx_tdepth = 0.8;   // Tiefe der Schrift (und des Bilds)
bx_img   = false;  // Bild im Deckel (deckel_bild.scad, aus einer eigenen SVG erzeugt mit logo_trace.py), unten rechts
bx_img_w = 60;     // Bildbreite (mm), so wurde es erzeugt
bx_r     = 4;      // Eckenradius außen
bx_pads  = false;  // true: statt umlaufendem Absatz nur Auflage-Klötze (Ecken + Mitte der Seiten, 4 mm breit)
bx_ins   = "einsatz"; // [fest, platte, stecken, einsatz] Innenleben (Aufsteller-Mulde + Rinne): fest im Boden,
                     // auf herausnehmbarer Platte, als zwei Steckteile, oder als kompletter Einsatz (Box innen dann glatt)
bx_notch = true;   // Griffmulden an den langen Seiten (zum Herausheben des Rahmens). false: Rand ringsum glatt (Rahmen dann an einem Band herausheben)
ins_t    = 0.8;    // Boden der herausnehmbaren Teile
ins_c    = 0.4;    // Luft herausnehmbare Teile / Box je Seite
ins_w    = 2.0;    // Wand des kompletten Einsatzes (oben drauf liegt der Rahmen)
bx_cr    = [7.3 - 1.4, 25.94 - 3, 81.86 + 3, 114.1 + 3];   // Steckteil Aufsteller-Mulde: Bodenplatte x0, y0, x1, y1
bx_sig   = "";     // Zeichen unten in den Boden geprägt, unten rechts wenn man die Box nach vorn umdreht. "" = ohne
bx_sig_font = "Literata";   // fonts/Literata-SemiBold.ttf (wie die Nachrichten in der App des Rahmens, OFL)
bx_sig_size = 10;  // Schriftgröße (mm)
bx_sig_depth = 0.6;
bx_window = 0;     // >0: Sichtfenster im Deckel, Rand so breit (mm). 0 = geschlossener Deckel
bx_cable = "rinne";  // [kern, rinne] Kabel um einen Wickelkern oder in eine runde Rinne mit Klemmnasen
bx_cd    = 3.0;    // Kabeldurchmesser (Klemmschlitze = 0,4 mm enger)
bx_core  = [146, 86];  // Wickelkern: Mitte (Box-Koordinaten)
bx_core_d = 48;        // Wickelkern: Durchmesser (Kabelrolle wird ca. 80 mm)
bx_usba  = [110, 7.6, 46, 19];   // Fach für den USB-A-Stecker: x, y, Breite, Tiefe (innen)
bx_micro = [162, 7.6, 30, 16];   // Fach für den Winkel-Micro-USB-Stecker
bx_bay_h = 6;      // Höhe der Fachwände
bx_iw = ow + 2*bx_c;  bx_ih = oh + 2*bx_c;                // Innenraum
bx_ow = bx_iw + 2*bx_wall;  bx_oh = bx_ih + 2*bx_wall;    // außen
bx_zl = bx_floor + bx_low;                                // Auflage des Rahmens
bx_h  = bx_zl + fr_d + bx_top;                            // Oberkante innerer Rand
// Lage des Aufstellers (Druck-Koordinaten), um bx_st_rot gedreht. 90 = hochkant am linken Rand (mehr Platz für die Rinne)
bx_st_rot = 90;
bx_st = bx_st_rot == 90 ? [bx_wall + 4.5 + 2.4 + 66.96, bx_wall + bx_ih/2 + 9.7]
                        : [bx_wall + 4 + 3 + 51.4, bx_wall + 4 + 3 + 2.8];
module rrect(w, h, r) translate([r, r]) offset(r = r) square([w - 2*r, h - 2*r]);
module standA_outline2d() {
    offset(r = 1.5) offset(delta = -1.5) standA_body2d();
    translate([-a_neck/2, -(a_skin + a_play)]) square([a_neck, a_skin + a_play + 2]);
    translate([-a_ws, -(a_skin + a_play + a_wing)]) square([a_ws + a_wl, a_wing]);
}
bx_nd = min(2, bx_wall - 1.2);   // Griffmulde: so tief in die Außenwand (mind. 1,2 mm bleiben)
module box_pads() {   // Auflage-Klötze, bis zur Auflagehöhe
    L = 18; bx_ledge = 4;
    for (x = [bx_wall - 1, bx_wall + bx_iw - L + 1, bx_wall + (bx_iw - L)/2], y = [bx_wall - 1, bx_wall + bx_ih - bx_ledge])
        translate([x, y, 0]) cube([L, bx_ledge + 1, bx_zl]);
    for (x = [bx_wall - 1, bx_wall + bx_iw - bx_ledge], y = [bx_wall - 1, bx_wall + bx_ih - L + 1, bx_wall + (bx_ih - L)/2])
        translate([x, y, 0]) cube([bx_ledge + 1, L, bx_zl]);
}
// Mulde für den Aufsteller: Stege bis zur Auflagehöhe (tragen auch den Rahmen). zb: Unterkante
module box_cradle2d() translate([bx_st[0], bx_st[1]]) rotate(bx_st_rot) difference() {
    offset(r = 0.8 + 1.6) standA_outline2d();
    offset(r = 0.8) standA_outline2d();
    translate([-60, 20]) square([20, 22]);   // Lücke zum Herausnehmen (am kurzen Flügel)
}
module box_cradle(zb = bx_floor) translate([0, 0, zb - e]) linear_extrude(bx_zl - zb + e) box_cradle2d();
// ---- herausnehmbares Innenleben ----
module box_nubs() {   // Steckteile: kleine Nocken im Boden halten Rinne und Mulde an ihrem Platz (2 mm hoch)
    for (a = [45, 135, 225, 315]) translate([bx_rn[0], bx_rn[1], bx_floor - e]) rotate(a)
        translate([ins_rr + ins_c + 2, 0, 0]) cylinder(d = 4, h = 2 + e, $fn = 24);
    for (x = [bx_cr[0] - ins_c - 2, bx_cr[2] + ins_c + 2], y = [bx_cr[1] + 8, bx_cr[3] - 8])
        translate([x, y, bx_floor - e]) cylinder(d = 4, h = 2 + e, $fn = 24);
    for (y = [bx_cr[1] - ins_c - 2, bx_cr[3] + ins_c + 2]) translate([(bx_cr[0] + bx_cr[2])/2, y, bx_floor - e]) cylinder(d = 4, h = 2 + e, $fn = 24);
}
module ins_rinne_part() {   // Steckteil Rinne: Ring-Boden + Rinne
    translate([bx_rn[0], bx_rn[1], bx_floor]) linear_extrude(ins_t) difference() { circle(r = ins_rr, $fn = 128); circle(r = ins_ri, $fn = 128); }
    box_rinne(bx_low - ins_t, bx_floor + ins_t);
}
module ins_cradle_part() {   // Steckteil Aufsteller-Mulde: Bodenplatte (innen offen) + Stege
    translate([0, 0, bx_floor]) linear_extrude(ins_t) difference() {
        translate([bx_cr[0], bx_cr[1]]) rrect(bx_cr[2] - bx_cr[0], bx_cr[3] - bx_cr[1], 3);
        translate([bx_st[0], bx_st[1]]) rotate(bx_st_rot) offset(r = -4) standA_outline2d();
    }
    box_cradle(bx_floor + ins_t);
}
module ins_open2d() {   // Aussparungen im Boden von Platte/Einsatz (spart Material, Griff durch die Ringmitte)
    translate([bx_rn[0], bx_rn[1]]) circle(r = ins_ri - 2, $fn = 96);
    translate([bx_st[0], bx_st[1]]) rotate(bx_st_rot) offset(r = -4) standA_outline2d();
}
module box_insert() {
    if (bx_ins == "platte") {   // Einlegeboden, passt zwischen den Absätzen durch
        x0 = bx_wall + bx_ledge + ins_c;  y0 = bx_wall + bx_ledge + ins_c;
        translate([0, 0, bx_floor]) linear_extrude(ins_t) difference() {
            translate([x0, y0]) rrect(bx_iw - 2*(bx_ledge + ins_c), bx_ih - 2*(bx_ledge + ins_c), 3);
            ins_open2d();
        }
        box_cradle(bx_floor + ins_t);
        box_rinne(bx_low - ins_t, bx_floor + ins_t);
    } else if (bx_ins == "stecken") {
        ins_cradle_part();
        ins_rinne_part();
    } else if (bx_ins == "einsatz") {   // kompletter Einsatz: Rand + Boden + Mulde + Rinne, der Rand trägt den Rahmen
        x0 = bx_wall + ins_c;  y0 = bx_wall + ins_c;  w = bx_iw - 2*ins_c;  h = bx_ih - 2*ins_c;
        translate([0, 0, bx_floor]) {
            linear_extrude(bx_low) difference() { translate([x0, y0]) rrect(w, h, 2); translate([x0 + ins_w, y0 + ins_w]) square([w - 2*ins_w, h - 2*ins_w]); }
            linear_extrude(ins_t) difference() { translate([x0, y0]) rrect(w, h, 2); ins_open2d(); }
        }
        box_cradle(bx_floor + ins_t);
        box_rinne(bx_low - ins_t, bx_floor + ins_t);
    }
}
module box_base() {
    lo = bx_wall - bx_lip;   // Außenkante des inneren Rands
    difference() {
        union() {
            linear_extrude(bx_step) rrect(bx_ow, bx_oh, bx_r);
            translate([lo, lo, 0]) linear_extrude(bx_h) rrect(bx_iw + 2*bx_lip, bx_ih + 2*bx_lip, bx_r - lo);
        }
        // Innenraum oben (Rahmen)
        translate([bx_wall, bx_wall, bx_zl]) cube([bx_iw, bx_ih, bx_h]);
        // unteres Fach innerhalb des Absatzes (oder bis zur Wand, nur die Klötze bleiben stehen)
        if (bx_ins == "einsatz") translate([bx_wall, bx_wall, bx_floor]) cube([bx_iw, bx_ih, bx_h]);   // innen glatt, der Einsatz trägt den Rahmen
        else if (bx_pads) difference() {
            translate([bx_wall, bx_wall, bx_floor]) cube([bx_iw, bx_ih, bx_h]);
            box_pads();
        }
        else {   // schmaler umlaufender Absatz als Konsole: oben 1 mm gerade, darunter 45° zur Wand (stützenfrei)
            z0 = bx_zl - 1 - bx_ledge;
            translate([bx_wall, bx_wall, bx_floor]) cube([bx_iw, bx_ih, z0 - bx_floor]);
            hull() {
                translate([bx_wall, bx_wall, z0 - e]) cube([bx_iw, bx_ih, e]);
                translate([bx_wall + bx_ledge, bx_wall + bx_ledge, z0 + bx_ledge]) cube([bx_iw - 2*bx_ledge, bx_ih - 2*bx_ledge, e]);
            }
            translate([bx_wall + bx_ledge, bx_wall + bx_ledge, z0 + bx_ledge]) cube([bx_iw - 2*bx_ledge, bx_ih - 2*bx_ledge, bx_h]);
        }
        // Griffmulden: Rand ganz durch, darunter 2 mm in die Wand, bis 4 mm unter die Auflage
        if (bx_notch) for (sy = [0, 1]) let(y = sy == 0 ? bx_wall : bx_wall + bx_ih) intersection() {
            translate([bx_ow/2, y, bx_zl - 4]) cylinder(r = 13, h = bx_h);
            translate([0, sy == 0 ? bx_wall - bx_nd : 0, 0]) cube([bx_ow, sy == 0 ? bx_oh : bx_wall + bx_ih + bx_nd, bx_h + 1]);
        }
        if (bx_notch) for (y = [bx_wall, bx_wall + bx_ih]) translate([bx_ow/2, y, bx_step]) cylinder(r = 13, h = bx_h);
        // Zeichen in der Unterseite. Gespiegelt in y: nach dem Umdrehen (nach vorn, über die lange Kante) richtig lesbar, unten rechts.
        if (bx_sig != "") translate([bx_ow - 12, bx_oh - 12, -e]) mirror([0, 1, 0]) linear_extrude(bx_sig_depth + e)
            text(bx_sig, size = bx_sig_size, halign = "right", valign = "baseline", font = bx_sig_font);
    }
    if (bx_ins == "fest") box_cradle();
    if (bx_ins == "stecken") box_nubs();
    // Kabel: Wickelkern (trägt auch den Rahmen) mit zwei Klemmschlitzen
    sl = bx_cd - 0.4;
    if (bx_cable == "rinne") { if (bx_ins == "fest") box_rinne(); }
    else translate([bx_core[0], bx_core[1], bx_floor - e]) difference() {
        cylinder(d = bx_core_d, h = bx_low + e, $fn = 96);
        translate([0, 0, -1]) cylinder(d = bx_core_d - 4, h = bx_low + 3, $fn = 96);
        for (a = [-90, 90]) rotate(a) translate([bx_core_d/2 - 4, -sl/2, bx_low - 9]) cube([6, sl, 10]);
    }
    // Steckerfächer: Wände, oben mit Klemmschlitz zum Wickelkern hin
    if (bx_cable == "kern") for (b = [bx_usba, bx_micro]) translate([b[0], b[1], bx_floor - e]) difference() {
        translate([-1.6, -e, 0]) cube([b[2] + 3.2, b[3] + 1.6 + e, bx_bay_h + e]);
        translate([0, -1, -1]) cube([b[2], b[3] + 1, bx_bay_h + 2]);
        translate([b[2]/2 - sl/2, b[3] - 1, 1]) cube([sl, 4, bx_bay_h]);
    }
}
// Rinne: runde Bahn zwischen zwei Wänden, oben Klemmnasen. Unten ein Durchlass in die Mitte:
// dort liegen die beiden Stecker. Zweiter Durchlass gegenüber. Platz für 2 Lagen nebeneinander x 3 übereinander (ca. 1,5 m Kabel).
bx_rn = [140.5, bx_wall + bx_ih/2, 106];   // Mitte x, y, Außendurchmesser (Kabelmitte R ca. 46,7)
rt_h  = 7;    // Teststück: Wandhöhe (Platz für 2 Lagen Kabel unter den Nasen)
ins_rr = bx_rn[2]/2;                          // Rinne außen
ins_ri = bx_rn[2]/2 - 3.2 - 2*bx_cd - 3.4;    // Rinne innen (Innenwand innen)
module box_rinne(hw = bx_low, zb = bx_floor) {   // hw: Wandhöhe, in der Box bis zur Auflage (tragen den Rahmen)
    ch = 2*bx_cd + 3.4;           // Rinnenbreite
    R = bx_rn[2]/2;
    translate([bx_rn[0], bx_rn[1], zb - e]) {
        linear_extrude(hw + e) difference() {
            circle(r = R, $fn = 128);
            circle(r = R - 1.6, $fn = 128);
            circle(r = R - 1.6 - ch, $fn = 128);
            // Durchlässe unten und oben
            for (sy = [-1, 1]) translate([-6, sy < 0 ? -R - 1 : R + 1 - (3.2 + ch + 2)]) square([12, 3.2 + ch + 2]);
        }
        linear_extrude(hw + e) difference() {
            circle(r = R - 1.6 - ch, $fn = 128);
            circle(r = R - 3.2 - ch, $fn = 128);
            for (sy = [-1, 1]) translate([-6, sy < 0 ? -R - 1 : R + 1 - (3.2 + ch + 2)]) square([12, 3.2 + ch + 2]);
        }
        // Klemmnasen (unten 45° angeschrägt, druckbar), abwechselnd außen und innen
        for (i = [0:7]) rotate(-90 + 22.5 + i*45) {
            translate([R - 1.6, 0, 0]) nose(-1, hw);
            if (i != 3 && i != 7) rotate(22.5) translate([R - 1.6 - ch, 0, 0]) nose(1, hw);   // nicht in den Durchlässen
        }
    }
}
module nose(dir, hw) {   // ragt in Richtung dir (x) 1,2 mm in die Rinne, oben bündig
    p = 1.2; L = 6;
    hull() {
        translate([dir > 0 ? -0.3 : -p, -L/2, hw - 1]) cube([p + 0.3, L, 1]);
        translate([-0.3 + (dir > 0 ? 0 : 0.3) - 0.0, -L/2, hw - 1 - p]) cube([0.3, L, e]);
    }
}
module box_lid() {
    lo = bx_wall - bx_lip - bx_lc;
    ld = bx_h - bx_step;     // Tiefe = Höhe des Rands über der Außenwand
    difference() {
        linear_extrude(bx_lidt + ld) rrect(bx_ow, bx_oh, bx_r);
        translate([lo, lo, bx_lidt]) linear_extrude(ld + 1) rrect(bx_ow - 2*lo, bx_oh - 2*lo, max(0.5, bx_r - lo));
        if (bx_window > 0) translate([bx_window, bx_window, -1]) linear_extrude(bx_lidt + 2) rrect(bx_ow - 2*bx_window, bx_oh - 2*bx_window, 3);
        // Zierlinie (Bilderrahmen-Motiv) und Text, auf der Sichtseite (= Bettseite).
        // Gespiegelt in y: nach dem Umdrehen steht der Text richtig, Oberkante zur Rückseite der Box.
        li = bx_window > 0 ? 5 : 10;
        translate([0, 0, -e]) linear_extrude(0.6)
            translate([li, li]) difference() { square([bx_ow - 2*li, bx_oh - 2*li]); offset(delta = -1) square([bx_ow - 2*li, bx_oh - 2*li]); }
        if (bx_text != "") {
            ts = bx_tsize > 0 ? bx_tsize : bx_window > 0 ? (bx_window - li - 1)*0.55 : bx_img ? 14 : 16;
            yf = bx_window > 0 ? bx_oh - (li + 1 + bx_window)/2 : bx_img ? bx_oh - 30 : bx_oh/2;   // in der Lage auf der Box
            translate([bx_ow/2, bx_oh - yf, -e]) mirror([0, 1, 0]) linear_extrude(bx_tdepth + e)
                text(bx_text, size = ts, halign = "center", valign = "center", font = bx_font);
        }
        // Bild unten rechts (in der Lage auf der Box), gespiegelt wie der Text
        if (bx_img && bx_window == 0) {
            m = 10 + 1 + 5;   // Abstand zur Zierlinie
            translate([bx_ow - m, bx_oh - m, -e]) mirror([0, 1, 0]) linear_extrude(bx_tdepth + e)
                translate([-bx_img_w, 0]) deckel_bild2d();
        }
    }
}

// Teststück: obere linke Ecke beider Teile (Schiene mit Anschlag), ca. 25 x 30 mm
module test() {
    intersection() { back(); translate([-1, oh - 30, -1]) cube([25, 31, 40]); }
    translate([30, 0, 0]) intersection() { front(); translate([-1, oh - 30, -1]) cube([25, 31, 20]); }
}

if (part == "front") front();
else if (part == "back") back();
else if (part == "mat") mat();
else if (part == "test") test();
else if (part == "cradle") cradle();
else if (part == "stellbrett") stellbrett();
else if (part == "box") box_base();
else if (part == "boxlid") box_lid();
else if (part == "boxins") translate([0, 0, -bx_floor]) box_insert();   // herausnehmbares Innenleben (bx_ins), in Box-Lage

else if (part == "rinne_test") translate([-bx_rn[0], -bx_rn[1], 0]) {   // nur die Kabelrinne, niedriger, Boden nur als Ring
    translate([bx_rn[0], bx_rn[1], 0]) linear_extrude(bx_floor) difference() {
        circle(d = bx_rn[2] + 4, $fn = 128);
        circle(d = bx_rn[2] - 2*(3.2 + 2*bx_cd + 3.4) - 4, $fn = 128);
    }
    box_rinne(rt_h);
}
else if (part == "standA") { if (pose == "print") standA_print(); else standA_placed(pose); }
else {
    color("Goldenrod") stand_parts(pose == "print" ? "landscape" : pose);
    color("SaddleBrown") back();
    color("Peru") translate([0, 0, back_h]) front();
    color("Ivory") translate([0, 0, back_t + k_d]) mat();
    // Kindle-Platzhalter
    color("DimGray", 0.6) translate([border + gap_xy, border + gap_xy, back_t]) cube([k_w, k_h, k_d]);
}
