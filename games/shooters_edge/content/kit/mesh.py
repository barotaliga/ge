# From a sculpt's fine surface to a mesh a game draws: cut down to a count of triangles, unwrapped on
# flat charts (charts.py) packed into one picture, and every texel of that picture as a point of the
# mesh, ready to be painted. Runs inside Blender.
#
# ge:summary A sculpt's surface made a game mesh: decimated, unwrapped, its texels as points
# ge:keywords decimate unwrap uv pack texels bake normals blender builder mesh
# ge:skill assets

import bpy  # noqa: I001
import numpy as np

import charts


def cut_down(p, q, keep):
    """A closed mesh of quads at about `keep` triangles: (points, triangles)."""
    me = bpy.data.meshes.new("fine")
    me.from_pydata(p.tolist(), [], q.tolist())
    ob = bpy.data.objects.new("fine", me)
    bpy.context.scene.collection.objects.link(ob)
    mod = ob.modifiers.new("d", "DECIMATE")
    mod.ratio = min(1.0, keep / (2 * len(q)))
    mod.use_collapse_triangulate = True
    got = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    got.calc_loop_triangles()
    v = np.empty(len(got.vertices) * 3, dtype=np.float32)
    got.vertices.foreach_get("co", v)
    t = np.empty(len(got.loop_triangles) * 3, dtype=np.int32)
    got.loop_triangles.foreach_get("vertices", t)
    bpy.data.objects.remove(ob)
    return v.reshape(-1, 3), t.reshape(-1, 3)


def unwrap(p, t, size, side):
    """Texture coordinates a triangle corner (T x 3 x 2), the charts packed by their size. `size`: a
    share a triangle's chart is scaled by; `side`: the picture's, in texels."""
    uv, of, count = charts.charts(p, t)
    scale = np.bincount(of, size) / np.bincount(of)
    uv = uv * scale[of][:, None, None] / 1000
    # A point apart for each chart it is in, so the charts are the mesh's loose parts.
    corner, tri = np.unique(t.astype(np.int64) + of[:, None] * len(p), return_inverse=True)
    me = bpy.data.meshes.new("all")
    me.from_pydata(p[corner % len(p)].tolist(), [], tri.reshape(-1, 3).tolist())
    ob = bpy.data.objects.new("all", me)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    me.uv_layers.new(name="uv").data.foreach_set("uv", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=2.5 / side, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    got = np.empty(len(me.loops) * 2, dtype=np.float32)
    me.uv_layers.active.data.foreach_get("uv", got)
    bpy.data.objects.remove(ob)
    print(f"{count} charts")
    return got.reshape(-1, 3, 2)


def normals(p, t):
    """A smooth normal a point."""
    n = np.zeros_like(p, dtype=np.float64)
    c = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    for k in range(3):
        np.add.at(n, t[:, k], c)
    return (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)).astype(np.float32)


def texels(p, n, t, uv, over, side):
    """Every texel a chart covers, `over` texels past its edge: (row, column, triangle, point, normal)."""
    tri = np.full((side, side), -1, dtype=np.int32)
    near = np.full((side, side), 1e9, dtype=np.float32)
    bary = np.zeros((side, side, 3), dtype=np.float32)
    xy = uv * side - 0.5
    for i in range(len(t)):
        a, b, c = xy[i]
        x0, y0 = np.maximum(np.floor(xy[i].min(0) - over).astype(int), 0)
        x1, y1 = np.minimum(np.ceil(xy[i].max(0) + over).astype(int) + 1, side)
        if x1 <= x0 or y1 <= y0:
            continue
        x, y = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1))
        det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(det) < 1e-9:
            continue
        w1 = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / det
        w2 = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / det
        w = np.stack([1 - w1 - w2, w1, w2], -1)
        w = np.clip(w, 0, 1)
        w /= w.sum(-1, keepdims=True)
        off = np.hypot((w @ xy[i][:, 0]) - x, (w @ xy[i][:, 1]) - y)
        box = (slice(y0, y1), slice(x0, x1))
        take = (off < near[box]) & (off <= over)
        near[box][take] = off[take]
        tri[box][take] = i
        bary[box][take] = w[take]
    r, c = np.nonzero(tri >= 0)
    k = tri[r, c]
    w = bary[r, c][:, :, None]
    pt = (p[t[k]] * w).sum(1)
    nn = (n[t[k]] * w).sum(1)
    return r, c, k, pt.astype(np.float32), (nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)).astype(np.float32)
