"""Draw a road-graph JSON to a PNG for a quick visual check."""
import json, sys
from PIL import Image, ImageDraw

data = json.load(open(sys.argv[1]))
xs = [p[0] for r in data["roads"] for p in r["points"]]
ys = [p[1] for r in data["roads"] for p in r["points"]]
minx, maxx, miny, maxy = min(xs), max(xs), min(ys), max(ys)
S = 1000 / max(maxx - minx, maxy - miny)
img = Image.new("RGB", (1040, 1040), (245, 243, 238))
d = ImageDraw.Draw(img)
tx = lambda x, y: (20 + (x - minx) * S, 20 + (y - miny) * S)
for r in data["roads"]:
    col = (200, 80, 30) if r["lanes"] >= 3 else (90, 90, 90)
    d.line([tx(*p) for p in r["points"]], fill=col, width=3 if r["lanes"] >= 3 else 2)
for n in data["nodes"]:
    x, y = tx(n["x"], n["y"])
    if n["city"]:
        d.ellipse([x - 6, y - 6, x + 6, y + 6], fill=(20, 90, 200))
        d.text((x + 8, y - 6), n["city"], fill=(0, 0, 0))
    else:
        d.ellipse([x - 1.5, y - 1.5, x + 1.5, y + 1.5], fill=(0, 0, 0))
img.save(sys.argv[2])
print("saved", sys.argv[2])
