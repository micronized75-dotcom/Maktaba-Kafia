import urllib.request
from PIL import Image, ImageDraw, ImageFont

url = "https://github.com"
try:
    import zipfile, io
    data = urllib.request.urlopen(url, timeout=15).read()
    zf = zipfile.ZipFile(io.BytesIO(data))
    ttf = [n for n in zf.namelist() if n.endswith("Amiri-Regular.ttf")][0]
    open("Amiri.ttf", "wb").write(zf.read(ttf))
    f_ar = ImageFont.truetype("Amiri.ttf", 18)
except Exception:
    f_ar = ImageFont.truetype("C:/Windows/Fonts/tahoma.ttf", 16)

f_lat = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 15)

glyphs = [
    "\uFE80","\uFE81","\uFE83","\uFE85","\uFE87","\uFE89","\uFE8B","\uFE8D","\uFE8E",
    "\uFE8F","\uFE91","\uFE93","\uFE95","\uFE97","\uFE99","\uFE9B","\uFE9D","\uFE9F",
    "\uFEA1","\uFEA3","\uFEA5","\uFEA7","\uFEA9","\uFEAB","\uFEAD","\uFEAF","\uFEB1",
    "\uFEB3","\uFEB5","\uFEB7","\uFEB9","\uFEBB","\uFEBD","\uFEBF","\uFEC1","\uFEC5",
    "\uFEC9","\uFECB","\uFECC","\uFECD","\uFECF","\uFED0","\uFED1","\uFED3","\uFED5",
    "\uFED7","\uFED9","\uFEDB","\uFEDD","\uFEDF","\uFEE1","\uFEE3","\uFEE2","\uFEE5",
    "\uFEE7","\uFEE9","\uFEEB","\uFEEC","\uFEEA","\uFEED","\uFEEF","\uFEF1","\uFEF3","\uFEFB"
]

def render_char(ch, fnt):
    im = Image.new("L", (20, 20), 0)
    d = ImageDraw.Draw(im)
    bbox = d.textbbox((0, 0), ch, font=fnt)
    w, h = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text(((20 - w) // 2 - bbox[0], (20 - h) // 2 - bbox[1]), ch, fill=255, font=fnt)
    return list(im.getdata())

out = ["#pragma once", "static const unsigned char g_arHD[64][400] = {"]
for g in glyphs:
    out.append("{" + ",".join(str(v) for v in render_char(g, f_ar)) + "},")
out.append("};")
out.append("static const unsigned char g_latHD[62][400] = {")
for c in range(32, 94):
    out.append("{" + ",".join(str(v) for v in render_char(chr(c), f_lat)) + "},")
out.append("};")
open("src/font_hd.h", "w").write("\n".join(out))
