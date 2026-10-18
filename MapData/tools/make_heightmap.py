"""
Build an Unreal landscape heightmap (16-bit PNG) that matches a road-graph JSON.

Elevation source: public AWS "terrarium" tiles (Mapzen/Tilezen, free, no key).
Horizontal scale matches the road graph (1:SCALE); heights are divided by VERT
so hills stay drivable.

Prints the exact Landscape import settings to use in Unreal.
Usage: python make_heightmap.py graph.json tiles_dir out.png
"""
import io, json, math, os, sys, urllib.request
import numpy as np
from PIL import Image

RES = 2017          # landscape vertices per side (a valid Unreal size)
ZOOM = 10           # ~150 m per source pixel at this latitude
VERT = 10.0         # real metres per game metre (vertical)
MARGIN_M = 6000.0   # real metres of terrain around the outermost road
Z_SCALE = 100.0     # Landscape Z scale we will tell the user to use


def tile_xy(lat, lon, z):
    n = 2 ** z
    x = (lon + 180) / 360 * n
    y = (1 - math.log(math.tan(math.radians(lat)) + 1 / math.cos(math.radians(lat))) / math.pi) / 2 * n
    return x, y


def fetch(z, x, y, cache):
    path = os.path.join(cache, f"{z}_{x}_{y}.png")
    if not os.path.exists(path):
        url = f"https://s3.amazonaws.com/elevation-tiles-prod/terrarium/{z}/{x}/{y}.png"
        req = urllib.request.Request(url, headers={"User-Agent": "truck-sim-mapgen/1.0"})
        open(path, "wb").write(urllib.request.urlopen(req, timeout=60).read())
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float64)
    return a[..., 0] * 256 + a[..., 1] + a[..., 2] / 256 - 32768


def main(graph_path, cache, out_png):
    g = json.load(open(graph_path))
    S = g["scale"]; lat0 = g["origin"]["lat"]; lon0 = g["origin"]["lon"]
    xs = [p[0] for r in g["roads"] for p in r["points"]]
    ys = [p[1] for r in g["roads"] for p in r["points"]]
    # game cm -> real m
    real = lambda v: v / 100.0 * S
    cx = real((min(xs) + max(xs)) / 2); cy = real((min(ys) + max(ys)) / 2)
    half = max(real(max(xs) - min(xs)), real(max(ys) - min(ys))) / 2 + MARGIN_M

    # real metres (local) -> lat/lon (inverse of osm_to_sim.project)
    def to_latlon(x, y):
        return lat0 - y / 110540.0, lon0 + x / (math.cos(math.radians(lat0)) * 111320.0)

    la_n, lo_w = to_latlon(cx - half, cy - half)
    la_s, lo_e = to_latlon(cx + half, cy + half)
    tx0, ty0 = tile_xy(la_n, lo_w, ZOOM); tx1, ty1 = tile_xy(la_s, lo_e, ZOOM)
    txs = range(int(tx0), int(tx1) + 1); tys = range(int(ty0), int(ty1) + 1)
    os.makedirs(cache, exist_ok=True)
    print(f"downloading {len(txs) * len(tys)} elevation tiles...")
    mosaic = np.vstack([np.hstack([fetch(ZOOM, x, y, cache) for x in txs]) for y in tys])

    # sample the mosaic for every landscape vertex (bilinear)
    u = np.linspace(cx - half, cx + half, RES)
    v = np.linspace(cy - half, cy + half, RES)
    U, V = np.meshgrid(u, v)
    lat = lat0 - V / 110540.0
    lon = lon0 + U / (math.cos(math.radians(lat0)) * 111320.0)
    n = 2 ** ZOOM
    px = ((lon + 180) / 360 * n - txs[0]) * 256
    py = ((1 - np.log(np.tan(np.radians(lat)) + 1 / np.cos(np.radians(lat))) / np.pi) / 2 * n - tys[0]) * 256
    x0 = np.clip(np.floor(px).astype(int), 0, mosaic.shape[1] - 2); y0 = np.clip(np.floor(py).astype(int), 0, mosaic.shape[0] - 2)
    fx = np.clip(px - x0, 0, 1); fy = np.clip(py - y0, 0, 1)
    elev = (mosaic[y0, x0] * (1 - fx) * (1 - fy) + mosaic[y0, x0 + 1] * fx * (1 - fy)
            + mosaic[y0 + 1, x0] * (1 - fx) * fy + mosaic[y0 + 1, x0 + 1] * fx * fy)

    base = float(np.percentile(elev, 1))
    game_cm = (elev - base) * 100.0 / VERT
    # Unreal: height_cm = (value - 32768) * ZScale / 128
    val = np.clip(32768 + game_cm * 128.0 / Z_SCALE, 0, 65535).astype(np.uint16)
    Image.fromarray(val, mode="I;16").save(out_png)

    size_cm = half * 2 * 100.0 / S
    scale_xy = size_cm / (RES - 1)
    # landscape origin = its top-left corner; centre it on the road network
    loc_x = (cx - half) * 100.0 / S; loc_y = (cy - half) * 100.0 / S
    print(f"real relief {elev.min():.0f}-{elev.max():.0f} m, base {base:.0f} m -> game max {game_cm.max() / 100:.0f} m")
    print("UNREAL LANDSCAPE IMPORT SETTINGS")
    print(f"  heightmap : {out_png}  ({RES}x{RES})")
    print(f"  location  : X={loc_x:.0f}  Y={loc_y:.0f}  Z=0")
    print(f"  scale     : X={scale_xy:.2f}  Y={scale_xy:.2f}  Z={Z_SCALE:.0f}")
    print(f"  size      : {size_cm / 100000:.2f} km per side")
    json.dump({"res": RES, "location": [loc_x, loc_y, 0], "scale": [scale_xy, scale_xy, Z_SCALE]},
              open(out_png.replace(".png", "_import.json"), "w"))


if __name__ == "__main__":
    main(*sys.argv[1:4])
