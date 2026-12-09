"""Builds the BLENDER header art in the style of the Malakite logo:
jagged, slanted, cracked neon-lime letters with dark rocky outline and green glow,
over the logo's own toxic smoke/crystal background (with its text blurred away)."""
import sys, random, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

LOGO, OUT = sys.argv[1], sys.argv[2]
W, H = 2080, 300
rng = random.Random(7)

# ---------- background: logo crop, centre text melted into glowing smoke ----------
logo = Image.open(LOGO).convert("RGB")
lw, lh = logo.size
ch = int(lw * H / W)
cy = 420
crop = logo.crop((0, cy - ch // 2 - 40, lw, cy + ch // 2 - 40)).resize((W, H), Image.LANCZOS)
blurred = crop.filter(ImageFilter.GaussianBlur(38))
blurred = Image.eval(blurred, lambda v: int(v * 0.55))
# keep the outer smoke/crystals sharp, melt the middle
mask = Image.new("L", (W, H), 0)
md = ImageDraw.Draw(mask)
md.rectangle((330, 0, W - 330, H), fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(120))
bg = Image.composite(blurred, crop, mask)
# darken the middle band a bit more so lettering pops
shade = Image.new("L", (W, H), 0)
ImageDraw.Draw(shade).ellipse((260, 40, W - 260, H + 60), fill=150)
shade = shade.filter(ImageFilter.GaussianBlur(90))
bg = Image.composite(Image.new("RGB", (W, H), (0, 0, 0)), bg, shade)

# ---------- base lettering ----------
font = ImageFont.truetype("/usr/share/fonts/opentype/inter/InterDisplay-Black.otf", 250)
text = "BLENDER"
tmp = Image.new("L", (W * 2, H * 2), 0)
td = ImageDraw.Draw(tmp)
# hand-tightened tracking
x = 40
letter_boxes = []
for chh in text:
    bb = td.textbbox((0, 0), chh, font=font)
    td.text((x - bb[0], 120 - bb[1]), chh, font=font, fill=255)
    letter_boxes.append((x, 120, x + bb[2] - bb[0], 120 + bb[3] - bb[1]))
    x += (bb[2] - bb[0]) - 6
bbox = tmp.getbbox()
letters = tmp.crop(bbox)
# slant forward like the logo, and stretch slightly wide
shear = 0.32
lw2, lh2 = letters.size
letters = letters.transform((int(lw2 + lh2 * shear), lh2), Image.AFFINE,
                            (1, shear, -lh2 * shear, 0, 1, 0), resample=Image.BICUBIC)
target_w = 1120
scale = target_w / letters.size[0]
letters = letters.resize((target_w, int(letters.size[1] * scale * 1.05)), Image.LANCZOS)
lw2, lh2 = letters.size

canvas = Image.new("L", (W, H), 0)
ox, oy = (W - lw2) // 2, (H - lh2) // 2 + 6
canvas.paste(letters, (ox, oy))
a = np.array(canvas) > 128

# ---------- spikes: blades off the tops (up-right) and drips off the bottoms ----------
spk = Image.new("L", (W, H), 0)
sd = ImageDraw.Draw(spk)
cols = np.where(a.any(axis=0))[0]
for _ in range(60):
    cx = int(rng.choice(cols))
    ys = np.where(a[:, cx])[0]
    top, bot = int(ys.min()), int(ys.max())
    if rng.random() < 0.55:  # top blade, swept up-right
        L = rng.uniform(20, 70)
        w = rng.uniform(10, 26)
        sd.polygon([(cx - w, top + 8), (cx + w * 0.3, top + 8),
                    (cx + L * 0.8, top - L)], fill=255)
    elif rng.random() < 0.6: # bottom shard, swept down-left
        L = rng.uniform(14, 48)
        w = rng.uniform(8, 18)
        sd.polygon([(cx - w * 0.3, bot - 8), (cx + w, bot - 8),
                    (cx - L * 0.7, bot + L)], fill=255)
# a couple of big side blades like the logo's swept edges
sd.polygon([(ox + 40, oy + lh2 * 0.55), (ox + 90, oy + lh2 * 0.35), (ox - 120, oy + lh2 * 0.62)], fill=255)
sd.polygon([(ox + lw2 - 60, oy + lh2 * 0.25), (ox + lw2 - 120, oy + lh2 * 0.48), (ox + lw2 + 140, oy + lh2 * 0.10)], fill=255)
letters_mask = ImageChops.lighter(canvas, spk)

# ---------- chipped / eroded edges ----------
m = np.array(letters_mask).astype(np.float32) / 255
noise = np.array(Image.effect_noise((W, H), 90).filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32) / 255
edge = np.array(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32) / 255
m = np.clip((edge - 0.5 + (noise - 0.5) * 0.35) * 8 + 0.5, 0, 1)
fill_mask = Image.fromarray((m * 255).astype(np.uint8))

# ---------- cracks ----------
cracks = Image.new("L", (W, H), 0)
cd = ImageDraw.Draw(cracks)
for _ in range(55):
    x0 = rng.uniform(ox, ox + lw2); y0 = rng.uniform(oy, oy + lh2)
    ang = rng.uniform(-1.9, -1.2) if rng.random() < 0.7 else rng.uniform(-0.4, 0.4)
    pts = [(x0, y0)]
    for _ in range(rng.randint(3, 7)):
        ang += rng.uniform(-0.6, 0.6)
        step = rng.uniform(8, 26)
        x0 += math.cos(ang) * step; y0 += math.sin(ang) * step
        pts.append((x0, y0))
    cd.line(pts, fill=255, width=rng.choice([2, 2, 3, 4]))
cracks = ImageChops.multiply(cracks, fill_mask)

# ---------- colour the letters ----------
yy = np.linspace(0, 1, H)[:, None]
xx = np.linspace(0, 1, W)[None, :]
tex = np.array(Image.effect_noise((W, H), 60).filter(ImageFilter.GaussianBlur(3))).astype(np.float32) / 255
t = np.clip((yy - oy / H) / (lh2 / H), 0, 1)
r = 150 + 70 * (1 - t) + 40 * (tex - 0.5)
g = 255 - 20 * t + 0 * xx
b = 30 + 50 * (1 - t) * tex
# darker green streaks (crystal facets)
# crystal facets: Voronoi cells with random brightness, stretched along the slant
pts = np.array([(rng.uniform(ox - 50, ox + lw2 + 50), rng.uniform(oy - 30, oy + lh2 + 30)) for _ in range(90)])
lev = np.array([rng.uniform(0.55, 1.12) for _ in range(len(pts))])
gy, gx = np.mgrid[0:H:2, 0:W:2]
gxs = gx + gy * 0.35   # skew so facets lean with the letters
pxs = pts[:, 0] + pts[:, 1] * 0.35
d = (gxs[..., None] - pxs[None, None, :]) ** 2 * 0.35 + (gy[..., None] - pts[None, None, :, 1]) ** 2
order = np.argsort(d, axis=2)
nearest = order[..., 0]
d1 = np.take_along_axis(d, order[..., :1], 2)[..., 0]
d2 = np.take_along_axis(d, order[..., 1:2], 2)[..., 0]
edge_f = np.clip((np.sqrt(d2) - np.sqrt(d1)) / 6.0, 0, 1)
shade = lev[nearest] * (0.8 + 0.2 * edge_f)
shade = np.array(Image.fromarray((np.clip(shade, 0, 1.3) * 190).astype(np.uint8)).resize((W, H), Image.BILINEAR)).astype(np.float32) / 190
r = r * shade; g = g * np.clip(0.5 + 0.5 * shade, 0, 1.05); b = b * shade
letter_rgb = Image.fromarray(np.dstack([np.clip(r, 0, 255), np.clip(g, 0, 255), np.clip(b, 0, 255)]).astype(np.uint8))

# ---------- dark rocky outline + glow ----------
outline = fill_mask.filter(ImageFilter.MaxFilter(17))
on = np.array(outline).astype(np.float32) / 255
rough = np.array(Image.effect_noise((W, H), 120).filter(ImageFilter.GaussianBlur(1.5))).astype(np.float32) / 255
on = np.clip((np.array(outline.filter(ImageFilter.GaussianBlur(3))) / 255 - 0.45 + (rough - 0.5) * 0.6) * 5 + 0.5, 0, 1)
outline = Image.fromarray((on * 255).astype(np.uint8))

glow = outline.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(28))
out = bg.copy()
# the logo's own crystal cluster rising behind the word
cr = logo.crop((640, 0, 1290, 330))
cs = 0.9
cr = cr.resize((int(cr.size[0] * cs), int(cr.size[1] * cs)), Image.LANCZOS)
cm = Image.new("L", cr.size, 0)
ImageDraw.Draw(cm).ellipse((40, -cr.size[1] * 0.4, cr.size[0] - 40, cr.size[1] * 0.98), fill=255)
cm = cm.filter(ImageFilter.GaussianBlur(40))
out.paste(cr, ((W - cr.size[0]) // 2, -30), cm)
out = Image.composite(Image.new("RGB", (W, H), (90, 255, 40)), out, Image.eval(glow, lambda v: int(v * 0.5)))
out = Image.composite(Image.new("RGB", (W, H), (6, 12, 4)), out, outline)
# rim light just inside the outline
rim = ImageChops.subtract(fill_mask.filter(ImageFilter.MaxFilter(5)), fill_mask.filter(ImageFilter.MinFilter(3)))
out = Image.composite(letter_rgb, out, fill_mask)
out = Image.composite(Image.new("RGB", (W, H), (225, 255, 170)), out, Image.eval(rim, lambda v: int(v * 0.55)))
out = Image.composite(Image.new("RGB", (W, H), (8, 30, 4)), out, cracks)

out.save(OUT, quality=90)
print("wrote", OUT, out.size, "letters", lw2, lh2, "at", ox, oy)
