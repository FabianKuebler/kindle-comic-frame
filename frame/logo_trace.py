import sys, re, numpy as np, cairosvg, io
from lxml import etree
from PIL import Image
from skimage import measure, morphology
from shapely.geometry import Polygon
from shapely.ops import unary_union
src, out_scad, out_png = sys.argv[1:4]
W_MM = float(sys.argv[4]); THICK = float(sys.argv[5])   # Zielbreite, Verdickung je Seite (mm)
svg = etree.tostring(etree.parse(src))
png = cairosvg.svg2png(bytestring=svg, output_width=2400, output_height=2400, background_color='white')
im = np.array(Image.open(io.BytesIO(png)).convert('L'))
ink = im < 128
ys, xs = np.where(ink); ink = ink[ys.min():ys.max()+1, xs.min():xs.max()+1]
h, w = ink.shape; mmpx = W_MM / w
r = max(0, int(round(THICK / mmpx)))
if r: ink = morphology.binary_dilation(ink, morphology.disk(r))
ink = morphology.remove_small_objects(ink, int(0.15 / mmpx**2))
ink = morphology.remove_small_holes(ink, int(0.15 / mmpx**2))
Image.fromarray((~ink*255).astype(np.uint8)).save(out_png)
pad = np.pad(ink, 1)
cs = measure.find_contours(pad.astype(float), 0.5)
polys=[]
for c in cs:
    if len(c) < 4: continue
    p = Polygon([((x-1)*mmpx, (h-(y-1))*mmpx) for y,x in c]).simplify(0.03)
    if p.is_valid and p.area > 0.02: polys.append(p)
# Even-odd: Konturen nach Fläche absteigend, abwechselnd addieren/abziehen über Verschachtelung
polys.sort(key=lambda p: -p.area)
geom = Polygon()
for p in polys:
    geom = geom.symmetric_difference(p)
geom = geom.buffer(0)
pts=[]; paths=[]
def ring(coords):
    idx=list(range(len(pts), len(pts)+len(coords)-1)); pts.extend(coords[:-1]); paths.append(idx)
gs = getattr(geom, 'geoms', [geom])
with open(out_scad,'w') as f:
    f.write('// aus der vom Nutzer bereitgestellten SVG erzeugt (logo_trace.py)\nmodule deckel_bild2d() {\n')
    for g in gs:
        pts=[]; paths=[]
        ring(list(g.exterior.coords))
        for i in g.interiors: ring(list(i.coords))
        f.write(' polygon(points=[%s], paths=%s);\n' % (','.join('[%.3f,%.3f]'%q for q in pts), str(paths)))
    f.write('}\n')
print('size mm', round(w*mmpx,1), round(h*mmpx,1), 'parts', len(gs), 'area', round(geom.area,1), 'dilate px', r)
