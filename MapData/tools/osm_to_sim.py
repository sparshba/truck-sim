"""
Convert OpenStreetMap highways + places into the truck sim's road-graph JSON.

Pipeline (robust against dual carriageways and messy interchanges):
  1. project lat/lon to local metres
  2. rasterise all roads, dilate so twin carriageways merge
  3. skeletonise (Zhang-Suen) -> 1-px centre lines
  4. trace skeleton into a graph (junction nodes + polyline edges)
  5. prune short spurs, merge pass-through nodes, keep the largest network
  6. simplify polylines, snap major cities to nodes
  7. scale to game units (1:SCALE) and write JSON

Usage: python osm_to_sim.py roads.json places.json out.json
"""
import json, math, sys
from collections import defaultdict, deque
import numpy as np

SCALE = 19.0          # real metres per game metre (horizontal)
PIXEL = 100.0         # raster resolution, real metres
SPUR_MIN = 2500.0     # dead-end edges shorter than this (real m) are interchange noise
SIMPLIFY = 120.0      # Douglas-Peucker tolerance, real metres
CITY_SNAP = 12000.0   # max real distance from a city to the road network
CITY_MIN_GAP = 20000.0
BACKBONE_NEIGHBOURS = 3  # 0 = keep the full network
# city pairs whose fastest route is always kept (the Golden Triangle)
FORCED_PAIRS = [("Delhi", "Jaipur"), ("Delhi", "Agra"), ("Jaipur", "Agra")]
ROUTE_SPEED = {2: 100.0, 1: 70.0}  # km/h used to pick routes: expressways win

# road class -> (rank, lanes per direction, truck speed limit km/h)
CLASSES = {"motorway": (2, 3, 80), "trunk": (1, 2, 70)}


def project(lat, lon, lat0, lon0):
    x = (lon - lon0) * math.cos(math.radians(lat0)) * 111320.0
    y = -(lat - lat0) * 110540.0  # Unreal Y points "down" on a north-up map
    return x, y


def draw_line(img, x0, y0, x1, y1, val):
    # Bresenham, keeping the max class value
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    h, w = img.shape
    while True:
        if 0 <= x0 < w and 0 <= y0 < h and img[y0, x0] < val:
            img[y0, x0] = val
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy; x0 += sx
        if e2 <= dx:
            err += dx; y0 += sy


def dilate(mask, cls):
    m = mask.copy(); c = cls.copy()
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            sh = np.roll(np.roll(mask, dy, 0), dx, 1)
            shc = np.roll(np.roll(cls, dy, 0), dx, 1)
            m |= sh
            c = np.maximum(c, shc)
    return m, c


def zhang_suen(img):
    img = img.astype(np.uint8).copy()
    changed = True
    while changed:
        changed = False
        for step in (0, 1):
            P = np.pad(img, 1)
            p2, p3, p4 = P[:-2, 1:-1], P[:-2, 2:], P[1:-1, 2:]
            p5, p6, p7 = P[2:, 2:], P[2:, 1:-1], P[2:, :-2]
            p8, p9 = P[1:-1, :-2], P[:-2, :-2]
            nb = [p2, p3, p4, p5, p6, p7, p8, p9]
            B = sum(n.astype(np.int32) for n in nb)
            seq = nb + [p2]
            A = sum(((seq[i] == 0) & (seq[i + 1] == 1)).astype(np.int32) for i in range(8))
            if step == 0:
                c1, c2 = p2 * p4 * p6, p4 * p6 * p8
            else:
                c1, c2 = p2 * p4 * p8, p2 * p6 * p8
            rm = (img == 1) & (B >= 2) & (B <= 6) & (A == 1) & (c1 == 0) & (c2 == 0)
            if rm.any():
                img[rm] = 0
                changed = True
    return img


NB8 = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)]


def trace_graph(sk):
    h, w = sk.shape
    pts = set(zip(*np.nonzero(sk)))
    deg = {p: sum((p[0] + dy, p[1] + dx) in pts for dy, dx in NB8) for p in pts}
    nodepx = {p for p, d in deg.items() if d != 2}

    # group touching node pixels into a single junction
    node_of = {}
    nodes = []
    for p in nodepx:
        if p in node_of:
            continue
        nid = len(nodes); comp = []
        q = deque([p]); node_of[p] = nid
        while q:
            c = q.popleft(); comp.append(c)
            for dy, dx in NB8:
                n = (c[0] + dy, c[1] + dx)
                if n in nodepx and n not in node_of:
                    node_of[n] = nid; q.append(n)
        cy = sum(c[0] for c in comp) / len(comp); cx = sum(c[1] for c in comp) / len(comp)
        nodes.append([cx, cy])

    edges = []
    used = set()
    for p in nodepx:
        for dy, dx in NB8:
            n = (p[0] + dy, p[1] + dx)
            if n not in pts or n in nodepx or (p, n) in used:
                continue
            path = [p, n]; prev, cur = p, n
            while cur not in nodepx:
                nxt = None
                for ddy, ddx in NB8:
                    m = (cur[0] + ddy, cur[1] + ddx)
                    if m in pts and m != prev and m not in path[-3:]:
                        nxt = m
                        if m in nodepx:
                            break
                if nxt is None:
                    break
                prev, cur = cur, nxt
                path.append(cur)
            if cur not in nodepx:
                continue
            used.add((path[-1], path[-2])); used.add((p, n))
            a, b = node_of[p], node_of[cur]
            if a == b and len(path) < 6:
                continue
            edges.append([a, b, [(c[1], c[0]) for c in path]])
    return nodes, edges


def plen(poly):
    return sum(math.dist(poly[i], poly[i + 1]) for i in range(len(poly) - 1))


def dp(poly, tol):
    if len(poly) < 3:
        return poly
    (x0, y0), (x1, y1) = poly[0], poly[-1]
    dx, dy = x1 - x0, y1 - y0
    L = math.hypot(dx, dy) or 1e-9
    best, idx = -1, 0
    for i in range(1, len(poly) - 1):
        d = abs(dy * poly[i][0] - dx * poly[i][1] + x1 * y0 - y1 * x0) / L
        if d > best:
            best, idx = d, i
    if best <= tol:
        return [poly[0], poly[-1]]
    return dp(poly[:idx + 1], tol)[:-1] + dp(poly[idx:], tol)


def smooth(poly, iterations=3):
    # Chaikin corner cutting: removes the raster staircase, keeps the end points
    for _ in range(iterations):
        if len(poly) < 3:
            return poly
        out = [poly[0]]
        for i in range(len(poly) - 1):
            (x0, y0), (x1, y1) = poly[i], poly[i + 1]
            out.append((0.75 * x0 + 0.25 * x1, 0.75 * y0 + 0.25 * y1))
            out.append((0.25 * x0 + 0.75 * x1, 0.25 * y0 + 0.75 * y1))
        out.append(poly[-1])
        poly = out
    return poly


def main(roads_path, places_path, out_path):
    roads = json.load(open(roads_path))["elements"]
    places = json.load(open(places_path))["elements"]

    lats = [g["lat"] for w in roads for g in w.get("geometry", [])]
    lons = [g["lon"] for w in roads for g in w.get("geometry", [])]
    lat0 = (min(lats) + max(lats)) / 2; lon0 = (min(lons) + max(lons)) / 2
    xs, ys = [], []
    lines = []
    for w in roads:
        hw = w.get("tags", {}).get("highway")
        if hw not in CLASSES or "geometry" not in w:
            continue
        pts = [project(g["lat"], g["lon"], lat0, lon0) for g in w["geometry"]]
        lines.append((CLASSES[hw][0], pts, w.get("tags", {})))
        xs += [p[0] for p in pts]; ys += [p[1] for p in pts]
    minx, miny = min(xs) - 2000, min(ys) - 2000
    W = int((max(xs) + 2000 - minx) / PIXEL) + 1
    H = int((max(ys) + 2000 - miny) / PIXEL) + 1
    print(f"raster {W}x{H}, {len(lines)} ways")

    cls = np.zeros((H, W), np.uint8)
    for rank, pts, _ in lines:
        px = [(int((x - minx) / PIXEL), int((y - miny) / PIXEL)) for x, y in pts]
        for i in range(len(px) - 1):
            draw_line(cls, *px[i], *px[i + 1], rank)
    mask = cls > 0
    mask, cls = dilate(mask, cls)
    sk = zhang_suen(mask)
    print("skeleton px", int(sk.sum()))

    nodes, edges = trace_graph(sk)
    to_m = lambda p: (p[0] * PIXEL + minx, p[1] * PIXEL + miny)
    nodes = [list(to_m(n)) for n in nodes]
    edges = [[a, b, [to_m(p) for p in poly]] for a, b, poly in edges]
    # road class per edge = most common raster class along it
    for e in edges:
        vals = [cls[min(H - 1, max(0, int((y - miny) / PIXEL))), min(W - 1, max(0, int((x - minx) / PIXEL)))] for x, y in e[2]]
        e.append(max(set(vals), key=vals.count) or 1)
    print("raw graph", len(nodes), "nodes", len(edges), "edges")

    # ---- prune spurs ----
    for _ in range(4):
        deg = defaultdict(int)
        for a, b, *_ in edges:
            deg[a] += 1; deg[b] += 1
        keep = [e for e in edges if not ((deg[e[0]] == 1 or deg[e[1]] == 1) and plen(e[2]) < SPUR_MIN)]
        if len(keep) == len(edges):
            break
        edges = keep

    # ---- largest connected component ----
    adj = defaultdict(set)
    for a, b, *_ in edges:
        adj[a].add(b); adj[b].add(a)
    seen, best = set(), set()
    for s in list(adj):
        if s in seen:
            continue
        comp = set(); q = deque([s]); seen.add(s)
        while q:
            c = q.popleft(); comp.add(c)
            for n in adj[c]:
                if n not in seen:
                    seen.add(n); q.append(n)
        if len(comp) > len(best):
            best = comp
    edges = [e for e in edges if e[0] in best]

    # ---- cities: split edges at the closest vertex so each city is a node ----
    cities = []
    for p in places:
        t = p.get("tags", {})
        name = t.get("name:en") or t.get("name")
        pop = int("".join(ch for ch in t.get("population", "0") if ch.isdigit()) or 0)
        if not name or not (t.get("place") == "city" or pop >= 150000):
            continue
        cities.append((pop if pop else 200000, name, project(p["lat"], p["lon"], lat0, lon0)))
    cities.sort(reverse=True)
    city_nodes = {}
    for pop, name, (cx, cy) in cities:
        bd, bi, bj = 1e18, -1, -1
        for i, e in enumerate(edges):
            for j, q in enumerate(e[2]):
                d = math.dist(q, (cx, cy))
                if d < bd:
                    bd, bi, bj = d, i, j
        if bd > CITY_SNAP:
            continue
        a, b, poly, c = edges[bi]
        if bj == 0:
            nid = a
        elif bj == len(poly) - 1:
            nid = b
        else:
            nid = len(nodes); nodes.append(list(poly[bj]))
            edges[bi] = [a, nid, poly[:bj + 1], c]
            edges.append([nid, b, poly[bj:], c])
        if any(math.dist(nodes[nid], nodes[o]) < CITY_MIN_GAP for o in city_nodes):
            continue
        city_nodes[nid] = name
    print("cities:", ", ".join(city_nodes.values()))

    # ---- backbone: keep only edges on shortest paths between neighbouring cities ----
    if BACKBONE_NEIGHBOURS > 0:
        import heapq
        adj = defaultdict(list)
        for i, (a, b, poly, c) in enumerate(edges):
            L = plen(poly) / ROUTE_SPEED.get(c, 60.0)  # travel time, not distance
            adj[a].append((b, L, i)); adj[b].append((a, L, i))

        def dijkstra(src):
            dist = {src: 0.0}; via = {}
            pq = [(0.0, src)]
            while pq:
                d, u = heapq.heappop(pq)
                if d > dist.get(u, 1e18):
                    continue
                for v, L, ei in adj[u]:
                    nd = d + L
                    if nd < dist.get(v, 1e18):
                        dist[v] = nd; via[v] = (u, ei); heapq.heappush(pq, (nd, v))
            return dist, via

        keep_edges = set()
        cn = list(city_nodes)
        trees = {c: dijkstra(c) for c in cn}

        def keep_path(c, o):
            via = trees[c][1]; n = o
            while n != c:
                u, ei = via[n]
                keep_edges.add(ei); n = u

        for c in cn:
            dist = trees[c][0]
            for _, o in sorted((dist[o], o) for o in cn if o != c and o in dist)[:BACKBONE_NEIGHBOURS]:
                keep_path(c, o)

        # minimum spanning tree over cities so the network is one piece
        inside = {cn[0]}
        while len(inside) < len(cn):
            best = min(((trees[a][0].get(b, 1e18), a, b) for a in inside for b in cn if b not in inside))
            if best[0] >= 1e18:
                break
            keep_path(best[1], best[2]); inside.add(best[2])

        by_name = {v: k for k, v in city_nodes.items()}
        for x, y in FORCED_PAIRS:
            if x in by_name and y in by_name:
                keep_path(by_name[x], by_name[y])
        edges = [e for i, e in enumerate(edges) if i in keep_edges]

    # ---- merge pass-through (degree-2, non-city) nodes ----
    changed = True
    while changed:
        changed = False
        inc = defaultdict(list)
        for i, e in enumerate(edges):
            inc[e[0]].append(i); inc[e[1]].append(i)
        for n, es in inc.items():
            if len(es) != 2 or n in city_nodes or es[0] == es[1]:
                continue
            e1, e2 = edges[es[0]], edges[es[1]]
            p1 = e1[2] if e1[1] == n else e1[2][::-1]
            p2 = e2[2] if e2[0] == n else e2[2][::-1]
            s = e1[0] if e1[1] == n else e1[1]
            t = e2[1] if e2[0] == n else e2[0]
            merged = [s, t, p1 + p2[1:], max(e1[3], e2[3])]
            edges = [e for k, e in enumerate(edges) if k not in es] + [merged]
            changed = True
            break

    # ---- simplify, rescale, write ----
    used = sorted({e[0] for e in edges} | {e[1] for e in edges})
    remap = {n: i for i, n in enumerate(used)}
    g = lambda v: round(v * 100.0 / SCALE, 1)  # real m -> game cm
    out_nodes = [{"id": remap[n], "x": g(nodes[n][0]), "y": g(nodes[n][1]), "city": city_nodes.get(n, "")} for n in used]
    out_roads = []
    rank_info = {r: (lanes, spd) for _, (r, lanes, spd) in CLASSES.items()}
    for a, b, poly, c in edges:
        if a == b:
            continue
        poly = [tuple(nodes[a])] + dp(smooth(dp(poly, PIXEL * 0.75)), SIMPLIFY * 0.25)[1:-1] + [tuple(nodes[b])]
        lanes, spd = rank_info.get(c, (1, 60))
        out_roads.append({"a": remap[a], "b": remap[b], "lanes": lanes, "speed": spd,
                          "points": [[g(x), g(y)] for x, y in poly]})
    total_km = sum(plen(e[2]) for e in edges) / 1000
    json.dump({"scale": SCALE, "origin": {"lat": lat0, "lon": lon0}, "nodes": out_nodes, "roads": out_roads,
               "attribution": "Map data (c) OpenStreetMap contributors, ODbL"}, open(out_path, "w"))
    print(f"final {len(out_nodes)} nodes, {len(out_roads)} roads, {total_km:.0f} real km "
          f"(= {total_km / SCALE:.1f} game km), origin {lat0:.4f},{lon0:.4f}")


if __name__ == "__main__":
    main(*sys.argv[1:4])
