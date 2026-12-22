# The warden's texture charts: triangles merged into charts that lie flat enough to be projected
# along one direction, as large as they can be. Few large charts keep the texture for the figure
# instead of for the gaps between crumbs, and hide their seams better.
#
# ge:summary Groups the warden's triangles into flat texture charts and projects each on its plane
# ge:keywords player-figure warden texture-charts uv unwrap islands merge projection overlap
# ge:skill assets

import heapq

import numpy as np

FLAT = 0.42  # the cosine a triangle may lean from its chart's direction at the most
CRUMB = 9.0  # a chart under this many square centimetres may lean further to join another
LEAN = 0.16
SLIVER = 0.8  # a chart too small to see joins whatever it touches


def grown(p, t, only, flat, lean):
    """A chart number for each of the triangles `only`, merged pair by pair, the flattest first."""
    c = p[t]
    cross = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]).astype(np.float64) / 2
    area = np.linalg.norm(cross, axis=1)
    unit = cross / np.maximum(area, 1e-12)[:, None]
    of = {int(i): int(i) for i in only}
    held = {i: [i] for i in of}
    total = {i: cross[i].copy() for i in of}
    size = {i: float(area[i]) for i in of}
    edges = {}
    near = {i: {} for i in of}
    for i in of:
        for a, b in ((0, 1), (1, 2), (2, 0)):
            e = (min(t[i, a], t[i, b]), max(t[i, a], t[i, b]))
            long = float(np.linalg.norm(p[e[0]] - p[e[1]]))
            for j in edges.setdefault(e, []):
                near[i][j] = near[i].get(j, 0) + long
                near[j][i] = near[j].get(i, 0) + long
            edges[e].append(i)
    alive = dict.fromkeys(of, 0)

    def offer(i, j):
        s = total[i] + total[j]
        whole = size[i] + size[j]
        # What the pair loses by lying in one plane, less for a long seam between them.
        loss = whole - np.linalg.norm(s)
        return (loss / (0.4 + near[i][j]) - 0.02 * near[i][j], i, j, alive[i], alive[j])

    heap = [offer(i, j) for i in of for j in near[i] if i < j]
    heapq.heapify(heap)
    while heap:
        _, i, j, ai, aj = heapq.heappop(heap)
        if alive.get(i) != ai or alive.get(j) != aj:
            continue
        s = total[i] + total[j]
        way = s / max(np.linalg.norm(s), 1e-12)
        small = min(size[i], size[j])
        least = lean if small < CRUMB else flat
        whom = (held[i] if size[i] > size[j] else held[j]) if small < SLIVER else held[i] + held[j]
        if (unit[whom] @ way)[area[whom] > SLIVER / 4].min(initial=1.0) < least:
            continue
        if len(held[i]) < len(held[j]):
            i, j = j, i
        held[i] += held.pop(j)
        total[i], size[i] = s, size[i] + size[j]
        del alive[j]
        alive[i] += 1
        for k, long in near.pop(j).items():
            near[k].pop(j, None)
            if k != i:
                near[i][k] = near[i].get(k, 0) + long
                near[k][i] = near[i][k]
        near[i].pop(j, None)
        for k in near[i]:
            heapq.heappush(heap, offer(min(i, k), max(i, k)))
    return [(h, total[i] / max(np.linalg.norm(total[i]), 1e-12)) for i, h in held.items()]


def flat(p, t, way):
    """The triangles' corners on the plane across `way`."""
    side = np.cross(way, (0, 0, 1.0) if abs(way[2]) < 0.9 else (0, 1.0, 0))
    side /= np.linalg.norm(side)
    return np.stack([p[t] @ -side, p[t] @ -np.cross(side, way)], -1)


def folded(xy, cell=0.25):
    """The share of a flat chart that lies over itself."""
    seen, twice = set(), 0
    for a, b, c in xy / cell:
        lo, hi = np.floor(np.minimum(np.minimum(a, b), c)).astype(int), np.ceil(np.maximum(np.maximum(a, b), c)).astype(int)
        x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
        det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(det) < 1e-9:
            continue
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / det
        w = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / det
        for s in zip(x[(u > 0) & (w > 0) & (u + w < 1)].tolist(), y[(u > 0) & (w > 0) & (u + w < 1)].tolist()):
            twice += s in seen
            seen.add(s)
    return twice / max(len(seen), 1)


def charts(p, t):
    """Every triangle's corners (T x 3 x 2, in cm) on its chart's plane, and its chart's number."""
    uv, of = np.zeros((len(t), 3, 2)), np.zeros(len(t), dtype=int)
    count = 0
    todo = [(range(len(t)), FLAT, LEAN)]
    while todo:
        only, a, b = todo.pop()
        for held, way in grown(p, t, only, a, b):
            xy = flat(p, t[held], way)
            if a < 0.9 and len(held) > 1 and folded(xy) > 0.01:
                todo.append((held, a + 0.2, b + 0.3))
                continue
            uv[held], of[held] = xy, count
            count += 1
    return uv, of, count
