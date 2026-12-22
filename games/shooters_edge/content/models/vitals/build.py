# The health and armour items (SPEC.md): sculpted (sculpt.py) and surfaced (coat.py) by these
# scripts, made from nothing but them and content/kit. Built by `ge asset build vitals`: one model
# holding a mesh an item, the health items under one set of pictures and the armours under another
# (colour, normal, occlusion with roughness and metal, and the ember's light).
#
# ge:summary Builds the health and armour items: meshes cut down, unwrapped, their pictures baked
# ge:keywords item pickup health armour vitals blender builder ge-asset bake normal-map orm emissive glb
# ge:skill original-assets assets

import os
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "../../kit")]

import bpy  # noqa: E402
import numpy as np  # noqa: E402

import coat  # noqa: E402
import ge_asset  # noqa: E402
import sculpt  # noqa: E402
import sdf  # noqa: E402
from light import Solid, openness, srgb  # noqa: E402
from mesh import cut_down, normals, texels, unwrap  # noqa: E402
from png import picture  # noqa: E402

SIZE = int(os.environ.get("VITALS_SIZE", 1024))
CELL = float(os.environ.get("VITALS_CELL", 1.0))  # coarser for a quick look
ITEMS = sculpt.ITEMS
SETS = {"health": [i for i, a in enumerate(ITEMS) if not a.name.startswith("armour")],
        "armour": [i for i, a in enumerate(ITEMS) if a.name.startswith("armour")]}
# Texels go to what is small and looked at from as near as the rest.
SHARE = {"health_shard": 1.5, "stim": 1.4, "health_small": 1.15, "health_large": 0.9, "health_mega": 0.95, "armour_shard": 1.3}
WIDEST = 88.0  # cm: the 36 units a side of SPEC.md, and a hair
EMBER = 1.7  # how much brighter than white paint the ember burns
SOLID = {}


def solid(i):
    if i not in SOLID:
        SOLID[i] = Solid([ITEMS[i]], 0.8)
    return SOLID[i]


def hidden(i, p, n):
    return openness(solid(i), p, n, 40, 22.0) < 0.03


def fine_mesh(i):
    """An item's surface, closed: (points, quads, the share of it that can be seen)."""
    part = ITEMS[i]
    sdf.Clay.fine = False
    p, q = sdf.surface(lambda x: part.f(x)[0], part.lo, part.hi, part.cell * CELL)
    some = p[:: max(1, len(p) // 4000)]
    return p, q, 1 - hidden(i, some, sdf.slope(lambda x: part.f(x)[0], some, 0.1)).mean()


def seen(job):
    """Which triangles of a cut-down item show at any of four points of theirs."""
    i, p, t = job
    sdf.Clay.fine = False
    c = p[t]
    n = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0])
    n = (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)).astype(np.float32)
    mid = c.mean(1)
    show = ~hidden(i, mid, n)
    for k in range(3):
        show |= ~hidden(i, mid + (c[:, k] - mid) * 0.8, n)
    # Nor what faces the ground it stands on.
    return show & ~((n[:, 2] < -0.9) & (mid[:, 2] < 0.8))


def surfaced(job):
    i, p, n = job
    sdf.Clay.fine = True
    c, fine, sky = coat.look(ITEMS[i], p, n, solid(i))
    return c.rgb, c.rough, c.metal, c.high, c.glow, fine, sky


def relief(high, tri, chart, cm):
    """How the height climbs to the right and upward in the picture, within a chart: (SIZE, SIZE, 2),
    in centimetres a centimetre."""
    out = np.zeros(high.shape + (2,), dtype=np.float32)
    of = np.where(tri >= 0, chart[np.maximum(tri, 0)], -1)
    for axis, k in ((1, 0), (0, 1)):
        up, down = np.roll(high, -1, axis), np.roll(high, 1, axis)
        ok_up, ok_down = np.roll(of, -1, axis) == of, np.roll(of, 1, axis) == of
        rise = np.where(ok_up, up - high, 0) + np.where(ok_down, high - down, 0)
        out[..., k] = rise / np.maximum(ok_up.astype(int) + ok_down, 1) / cm
    return out


def frames(p, t, uv):
    """Each triangle's unit directions to the picture's right and up, and its centimetres a texel."""
    e1, e2 = p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]
    a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    det = a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]
    det = np.where(np.abs(det) < 1e-12, 1e-12, det)[:, None]
    right = (e1 * b[:, 1:] - e2 * a[:, 1:]) / det
    up = (e2 * a[:, :1] - e1 * b[:, :1]) / det
    return right, up


def across(d, n):
    d = d - n * (d * n).sum(1, keepdims=True)
    return d / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)


def stepped(x, step):
    """0..1 as bytes, in steps: noise below what an eye sees would only make the file larger."""
    return np.clip(np.rint(np.clip(x, 0, 1) * 255 / step) * step, 0, 255).astype(np.uint8)


def pictures(pool, mesh, part_t):
    p, t, uv, n = mesh
    r, c, k, pt, nn = texels(p, n, t, uv, 3.0, SIZE)
    jobs, spots = [], []
    for i in np.unique(part_t):
        s = np.flatnonzero(part_t[k] == i)
        for piece in np.array_split(s, max(1, len(s) // 25000)):
            jobs.append((int(i), pt[piece], nn[piece]))
            spots.append(piece)
    N = len(r)
    rgb, glow, fine = (np.zeros((N, 3), dtype=np.float32) for _ in range(3))
    rough, metal, high, sky = (np.zeros(N, dtype=np.float32) for _ in range(4))
    for s, got in zip(spots, pool.map(surfaced, jobs)):
        rgb[s], rough[s], metal[s], high[s], glow[s], fine[s], sky[s] = got
    tri = np.full((SIZE, SIZE), -1, dtype=np.int32)
    tri[r, c] = k
    h = np.zeros((SIZE, SIZE), dtype=np.float32)
    h[r, c] = high
    right, up = frames(p, t, uv)
    cm = np.sqrt(np.linalg.norm(np.cross(right, up), axis=1))[k] / SIZE
    scale = np.ones((SIZE, SIZE), dtype=np.float32)
    scale[r, c] = cm
    # A chart: triangles whose directions agree and that touch; the direction alone tells them apart
    # well enough for a slope of one texel.
    way = np.rint(np.concatenate([across(right, n[t[:, 0]]), up / np.linalg.norm(up, axis=1, keepdims=True)], 1)[:, 3:] * 20).astype(np.int64)
    chart = way[:, 0] * 10000 + way[:, 1] * 100 + way[:, 2]
    rise = relief(h, tri, chart, scale)[r, c]
    a, b = across(right[k], nn), across(up[k], nn)
    # The sculpt's own normal, tipped by the height's climb, in the mesh's frame at each texel.
    tilt = fine - a * rise[:, :1] - b * rise[:, 1:]
    local = np.stack([(tilt * a).sum(1), (tilt * b).sum(1), np.maximum((tilt * nn).sum(1), 0.05)], 1)
    local /= np.linalg.norm(local, axis=1, keepdims=True)
    out = {}
    for name, ground in (("colour", (30, 26, 23)), ("normal", (128, 128, 255)), ("surface", (255, 200, 0)), ("ember", (0, 0, 0))):
        out[name] = np.full((SIZE, SIZE, 3), ground, dtype=np.uint8)
    out["colour"][r, c] = stepped(srgb(rgb), 2)
    out["normal"][r, c] = stepped(local * 0.5 + 0.5 + 0.5 / 255, 3)
    out["surface"][r, c] = stepped(np.stack([0.15 + 0.85 * sdf.smooth(0.0, 0.8, sky), rough, metal], 1), 8)
    out["ember"][r, c] = stepped(srgb(glow), 4)
    print(f"texels: {N / SIZE / SIZE:.2f} of the picture, {1 / np.median(cm):.1f} a centimetre")
    return out


def make(pool):
    """[(set, points, triangles, texture coordinates, normals, the item a triangle is of, pictures)]"""
    fine = list(pool.map(fine_mesh, range(len(ITEMS))))
    cut = [cut_down(v, q, ITEMS[i].keep / max(show, 0.25)) for i, (v, q, show) in enumerate(fine)]
    shown = list(pool.map(seen, [(i, *c) for i, c in enumerate(cut)]))
    made = []
    for name, items in SETS.items():
        p, t, part_t, base = [], [], [], 0
        for i in items:
            v, tr = cut[i]
            used, back = np.unique(tr[shown[i]], return_inverse=True)
            p.append(v[used])
            t.append(back.reshape(-1, 3) + base)
            part_t.append(np.full(len(t[-1]), i))
            base += len(used)
            print(f"{ITEMS[i].name}: {len(t[-1])} triangles")
        p, t, part_t = (np.concatenate(x) for x in (p, t, part_t))
        share = np.array([SHARE.get(a.name, 1.0) for a in ITEMS], dtype=np.float32)[part_t]
        uv = unwrap(p, t, share, SIZE)
        n = normals(p, t)
        made.append((name, p, t, uv, n, part_t, pictures(pool, (p, t, uv, n), part_t)))
    return made


# The sculpt's frame (x ahead, y left, z up, cm) in Blender's (front -y, z up, m).
TO_BLENDER = np.array([[0, 0.01, 0], [-0.01, 0, 0], [0, 0, 0.01]])


def material(name, pics):
    """One material over the set's pictures, wired as the exporter reads them."""
    mat = bpy.data.materials.new(name)
    mat.use_backface_culling = True
    mat.use_nodes = True
    tree = mat.node_tree
    shader = tree.nodes["Principled BSDF"]

    def wired(kind, colour):
        node = tree.nodes.new("ShaderNodeTexImage")
        node.image = picture(f"{name}_{kind}", pics[kind], colour)
        return node.outputs["Color"]

    tree.links.new(wired("colour", True), shader.inputs["Base Color"])
    split = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(wired("surface", False), split.inputs["Color"])
    tree.links.new(split.outputs["Green"], shader.inputs["Roughness"])
    tree.links.new(split.outputs["Blue"], shader.inputs["Metallic"])
    group = bpy.data.node_groups.get("glTF Material Output")
    if group is None:
        group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    extra = tree.nodes.new("ShaderNodeGroup")
    extra.node_tree = group
    tree.links.new(split.outputs["Red"], extra.inputs["Occlusion"])
    bump = tree.nodes.new("ShaderNodeNormalMap")
    tree.links.new(wired("normal", False), bump.inputs["Color"])
    tree.links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    if pics["ember"].any():
        tree.links.new(wired("ember", True), shader.inputs["Emission Color"])
        shader.inputs["Emission Strength"].default_value = EMBER
    return mat


def stood(p):
    """An item's points set down on the ground, and no wider than WIDEST."""
    span = (p[:, :2].max(0) - p[:, :2].min(0)).max()
    return (p - [0, 0, p[:, 2].min()]) * min(1.0, WIDEST / span)


def export(out, made):
    for name, p, t, uv, n, part_t, pics in made:
        mat = material(name, pics)
        for i in np.unique(part_t):
            pick = part_t == i
            used, back = np.unique(t[pick], return_inverse=True)
            me = bpy.data.meshes.new(ITEMS[i].name)
            me.from_pydata((stood(p[used]) @ TO_BLENDER.T).tolist(), [], back.reshape(-1, 3).tolist())
            me.uv_layers.new(name="uv").data.foreach_set("uv", uv[pick].ravel())
            me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
            me.materials.append(mat)
            # The very normals the pictures were baked against.
            me.normals_split_custom_set_from_vertices((n[used] @ TO_BLENDER.T * 100).tolist())
            bpy.context.scene.collection.objects.link(bpy.data.objects.new(ITEMS[i].name, me))
    ge_asset.export(out, textures=True)


def main():
    _, out = ge_asset.start()
    with ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        made = make(pool)
    export(out, made)


if __name__ == "__main__":
    main()
