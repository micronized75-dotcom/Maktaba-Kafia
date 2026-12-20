import math
from PIL import Image, ImageDraw

W, H = 1280, 720
themes = [
    ("release_xex/bg0.bmp", (14, 72, 58), (6, 30, 24), (212, 175, 55), (28, 115, 92)),
    ("release_xex/bg1.bmp", (58, 44, 22), (24, 18, 9), (240, 198, 72), (96, 74, 36)),
    ("release_xex/bg2.bmp", (16, 34, 68), (7, 15, 34), (218, 182, 68), (34, 64, 118))
]

def draw_khatam(draw, cx, cy, r, col1, col2):
    for rot in (0, math.pi / 4):
        draw.polygon([(cx + r * math.cos(rot + i * math.pi / 2), cy + r * math.sin(rot + i * math.pi / 2)) for i in range(4)], outline=col1)
    r2 = r * 0.68
    for rot in (0, math.pi / 4):
        draw.polygon([(cx + r2 * math.cos(rot + i * math.pi / 2), cy + r2 * math.sin(rot + i * math.pi / 2)) for i in range(4)], outline=col2)
    draw.ellipse([cx - r * 0.25, cy - r * 0.25, cx + r * 0.25, cy + r * 0.25], outline=col1)

for fname, c_in, c_out, gold, soft in themes:
    im = Image.new("RGB", (W, H), c_out)
    px = im.load()
    for y in range(H):
        dy = (y - H / 2) / (H / 2)
        for x in range(W):
            dx = (x - W / 2) / (W / 2)
            d = min(1.0, math.sqrt(dx * dx + dy * dy) * 0.85)
            px[x, y] = (int(c_in[0]*(1-d)+c_out[0]*d), int(c_in[1]*(1-d)+c_out[1]*d), int(c_in[2]*(1-d)+c_out[2]*d))
    draw = ImageDraw.Draw(im)
    for gy in range(0, H + 120, 120):
        for gx in range(0, W + 120, 120):
            draw_khatam(draw, gx, gy, 54, gold, soft)
            draw_khatam(draw, gx + 60, gy + 60, 26, soft, soft)
    draw.rectangle([12, 8, W - 13, H - 9], outline=gold, width=2)
    draw.rectangle([18, 14, W - 19, H - 15], outline=soft, width=1)
    im.save(fname, format="BMP")
    print(f"OK: {fname} (1280x720 BMP)")
