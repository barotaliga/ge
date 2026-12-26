# The warden, a player figure of our own for the first-person games (../SPEC.md): sculpted
# (body.py), rigged (rig.py), painted (paint.py) and animated (moves.py) by these scripts, made
# from nothing but them. Built by `ge asset build warden`: one skinned mesh of the body, one of its
# gun and one of its axe, one texture whose alpha says what dyes it, and a clip a family of frames.
#
# THE TEXTURE'S ALPHA: 255 plain, 254 glows, 64 + a step 0..15 the shirt's colour, 128 + a step the
# trousers' (step 0 the ramp's darkest).
#
# ge:summary Builds the warden player figure: meshes cut down, unwrapped, painted, skinned, exported
# ge:keywords player-figure warden blender builder ge-asset decimate unwrap bake glb clips dye-alpha
# ge:skill assets

import os
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "../../kit"), os.path.join(HERE, "../../models/view")]

import bpy  # noqa: E402
import numpy as np  # noqa: E402

import body  # noqa: E402
import ge_asset  # noqa: E402
import moves  # noqa: E402
import paint  # noqa: E402
import rig  # noqa: E402
import sdf  # noqa: E402
from light import Solid, openness, srgb  # noqa: E402
from mesh import cut_down, normals, texels, unwrap  # noqa: E402

SIZE = 1024
ALL = body.PARTS + [body.GUN, body.AXE]
FPS = 10  # the game's frames a second

# The parts that never move apart: what one hides of another stays hidden, so it is not kept.
TRUNK_GROUP = ("gambeson", "cuirass", "belt", "trousers", "mail")
SOLID = {}
OVER = {"pauldron_l": ("gambeson",), "pauldron_r": ("gambeson",), "pelt": ("cuirass", "gambeson"), "greave_l": ("trousers",), "greave_r": ("trousers",),
        "boot_l": ("greave_l",), "boot_r": ("greave_r",), "arm_left": ("fist_l",), "arm_right": ("fist_r",)}


def fine_mesh(i):
    """A part's surface, closed: (points, quads, the share of it that can be seen)."""
    part = ALL[i]
    sdf.Clay.fine = False
    p, q = sdf.surface(lambda x: part.f(x)[0], part.lo, part.hi, part.cell)
    some = p[:: max(1, len(p) // 4000)]
    return p, q, 1 - hidden(part, some, sdf.slope(lambda x: part.f(x)[0], some, 0.1)).mean()


def hidden(part, p, n):
    names = TRUNK_GROUP if part.name in TRUNK_GROUP else (part.name,) + OVER.get(part.name, ())
    if part.name not in SOLID:
        SOLID[part.name] = Solid([a for a in ALL if a.name in names], 0.7)
    return openness(SOLID[part.name], p, n, 40, 22.0) < 0.035


def seen(job):
    """Which triangles of a cut-down part show at any of four points of theirs."""
    i, p, t = job
    sdf.Clay.fine = False
    c = p[t]
    n = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0])
    n = (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)).astype(np.float32)
    mid = c.mean(1)
    show = ~hidden(ALL[i], mid, n)
    for k in range(3):
        show |= ~hidden(ALL[i], mid + (c[:, k] - mid) * 0.8, n)
    return show


def painted(job):
    i, p, n = job
    part = ALL[i]
    sdf.Clay.fine = True
    key = "whole " + (part.name if part.name in ("gun", "axe") else "body")
    if key not in SOLID:
        SOLID[key] = Solid([part] if part.name in ("gun", "axe") else body.PARTS)
    return paint.look(part, p, n, SOLID[key])


# The dyes an onlooker sees where nothing dyes them (a model viewer): oxblood and dun.
PLAIN_DYE = {paint.SHIRT: (0.46, 0.085, 0.050), paint.PANTS: (0.34, 0.265, 0.165)}


def make(pool):
    """The figure as arrays: points, triangles, corners' texture coordinates, the part a point is of,
    and the picture (SIZE x SIZE x 4 bytes, row 0 at the bottom)."""
    fine = list(pool.map(fine_mesh, range(len(ALL))))
    p, t, part_p, part_t = [], [], [], []
    base = 0
    cut = [cut_down(v, q, ALL[i].keep / max(show, 0.3)) for i, (v, q, show) in enumerate(fine)]
    for i, ((v, tr), show) in enumerate(zip(cut, pool.map(seen, [(i, *c) for i, c in enumerate(cut)]))):
        used, back = np.unique(tr[show], return_inverse=True)
        v, tr = v[used], back.reshape(-1, 3)
        p.append(v)
        t.append(tr + base)
        part_p.append(np.full(len(v), i))
        part_t.append(np.full(len(tr), i))
        base += len(v)
    p, t, part_p, part_t = (np.concatenate(x) for x in (p, t, part_p, part_t))
    # The face is looked at most, the soles least.
    share = np.ones(len(t), dtype=np.float32)
    for i, part in enumerate(ALL):
        k = {"helm": 1.5, "cuirass": 1.1, "gun": 1.0, "trousers": 0.85, "boot_l": 0.9, "boot_r": 0.9, "axe": 0.9,
             "fist_l": 1.35, "fist_r": 1.35, "arm_left": 1.2, "arm_right": 1.2}.get(part.name, 1.0)
        share[part_t == i] = k
    uv = unwrap(p, t, share, SIZE)
    n = normals(p, t)
    r, c, k, pt, nn = texels(p, n, t, uv, 3.0, SIZE)
    jobs, spots = [], []
    for i in range(len(ALL)):
        s = np.flatnonzero(part_t[k] == i)
        for piece in np.array_split(s, max(1, len(s) // 30000)):
            jobs.append((i, pt[piece], nn[piece]))
            spots.append(piece)
    picture = np.zeros((SIZE, SIZE, 4), dtype=np.uint8)
    picture[:, :] = (28, 24, 22, 0)  # read by no triangle
    for s, (rgb, kind, step) in zip(spots, pool.map(painted, jobs)):
        out = np.empty((len(s), 4), dtype=np.uint8)
        out[:, :3] = np.rint(np.clip(rgb, 0, 1) * 255)
        out[:, 3] = 255
        out[kind == paint.GLOW, 3] = 254
        for dye, mark in ((paint.SHIRT, 64), (paint.PANTS, 128)):
            on = kind == dye
            out[on, 3] = mark + step[on]
            x = step[on].astype(np.float32) / 15
            ramp = np.asarray(PLAIN_DYE[dye])[None] * (0.05 + 1.35 * x**1.6)[:, None]
            out[on, :3] = np.rint(srgb(ramp) * 255)
        picture[r[s], c[s]] = out
    return p, t, uv, part_p, part_t, picture


def kept_up(m, points, grip):
    """A weapon still in a falling hand, turned about its grip until no point of it is below the
    floor, then raised by what is left."""
    at = (m @ grip)[:3]
    for _ in range(40):
        world = points @ m.T
        low = world[np.argmin(world[:, 2]), :3]
        away = low - at
        level = np.hypot(away[0], away[1])
        if low[2] >= 0.3 or level < 5:
            break
        # Up about the level line square to the way its lowest point lies.
        axis = np.array([away[1], -away[0], 0]) / level
        m = rig.about(rig.axis_turn(axis, 0.05), at) @ m
    return rig.mat(np.eye(3), (0, 0, max(0.3 - (points @ m.T)[:, 2].min(), 0))) @ m


def solved_frames(p, part_p, w):
    """A matrix a bone for every frame, the falls set down on the floor: [(name, {bone: 4 x 4})]."""
    out = []
    bones = list(rig.BONES)
    h = np.concatenate([p, np.ones((len(p), 1))], 1)
    carried = {len(ALL) - 2: "gun", len(ALL) - 1: "axe"}
    figure = part_p < len(ALL) - 2
    for name, q in moves.frames():
        m = rig.solve(q)
        if "deat" in name or "axdet" in name:
            z = np.einsum("vb,bj,vj->v", w, np.stack([m[b][2] for b in bones]), h, optimize=True)
            low = z[figure].min()
            # Lying, it rests on the floor; falling, it only never sinks through.
            lift = -low if low < 0 or q["limp"][0] > 0.95 else 0.0
            clutched = q["holds"] if q["clutch"][0] > 0 else None
            for b in bones:
                if b not in ("gun", "axe") or b == clutched or q[b + "in"][2] < 0.5:
                    m[b] = rig.mat(np.eye(3), (0, 0, lift)) @ m[b]
            for i, b in carried.items():
                if b == clutched:
                    m[b] = kept_up(m[b], h[part_p == i], np.append(q["gr_" + b][:3], 1))
                elif q[b + "in"][2] >= 0.5:
                    low = z[part_p == i].min()
                    m[b] = rig.mat(np.eye(3), (0, 0, max(0.3 - low, 0))) @ m[b]
        out.append((name, m))
    return out


def all_weights(p, part_p):
    w = np.zeros((len(p), len(rig.BONES)))
    names = list(rig.BONES)
    for i, part in enumerate(ALL):
        s = np.flatnonzero(part_p == i)
        for b, a in rig.weights(part, p[s]).items():
            w[s, names.index(b)] = a
    # Four bones a point at the most.
    cut = np.sort(w, 1)[:, -4][:, None]
    w = np.where(w >= np.maximum(cut, 0.02), w, 0)
    return w / w.sum(1, keepdims=True)


# The sculpt's frame (x ahead, y left, z up, cm) in Blender's (front -y, z up, m).
TO_BLENDER = np.array([[0, 0.01, 0, 0], [-0.01, 0, 0, 0], [0, 0, 0.01, 0], [0, 0, 0, 1.0]])


def export(out, p, t, uv, part_p, part_t, picture):
    from mathutils import Matrix

    q = np.concatenate([p, np.ones((len(p), 1))], 1) @ TO_BLENDER.T
    arm = bpy.data.armatures.new("warden")
    ob = bpy.data.objects.new("warden", arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, at) in rig.BONES.items():
        e = arm.edit_bones.new(name)
        head = (TO_BLENDER @ np.append(at, 1))[:3]
        e.head, e.tail = head, head + np.array([0, 0, 0.08])
        if parent:
            e.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    image = bpy.data.images.new("warden", SIZE, SIZE, alpha=True)
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set((picture.astype(np.float32) / 255).ravel())
    image.pack()
    mat = bpy.data.materials.new("warden")
    mat.use_nodes = True
    nodes = mat.node_tree
    shader = nodes.nodes["Principled BSDF"]
    shader.inputs["Roughness"].default_value = 0.8
    tex = nodes.nodes.new("ShaderNodeTexImage")
    tex.image = image
    nodes.links.new(tex.outputs["Color"], shader.inputs["Base Color"])
    w = all_weights(p, part_p)
    names = list(rig.BONES)
    last = len(ALL) - 1
    for name, pick in (("body", part_t < last - 1), ("gun", part_t == last - 1), ("axe", part_t == last)):
        used, back = np.unique(t[pick], return_inverse=True)
        me = bpy.data.meshes.new(name)
        me.from_pydata(q[used, :3].tolist(), [], back.reshape(-1, 3).tolist())
        me.uv_layers.new(name="uv").data.foreach_set("uv", uv[pick].ravel())
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        me.materials.append(mat)
        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        o.parent = ob
        for b in range(len(names)):
            on = np.flatnonzero(w[used, b] > 0)
            if len(on):
                g = o.vertex_groups.new(name=names[b])
                for i in on:
                    g.add([int(i)], float(w[used[i], b]), "REPLACE")
        o.modifiers.new("rig", "ARMATURE").object = ob
    # The clips: a family of frames each, a key a frame.
    scene = bpy.context.scene
    step = scene.render.fps // FPS
    made = solved_frames(p, part_p, w)
    rest = {b: np.array(arm.bones[b].matrix_local) for b in names}
    un = np.linalg.inv(TO_BLENDER)
    ob.animation_data_create()
    for pb in ob.pose.bones:
        pb.rotation_mode = "QUATERNION"
    families = {}
    for name, m in made:
        families.setdefault(name.rstrip("0123456789"), []).append(m)
    for fam, ms in families.items():
        act = bpy.data.actions.new(fam)
        ob.animation_data.action = act
        turned = {}
        for i, m in enumerate(ms):
            d = {b: TO_BLENDER @ m[b] @ un for b in names}
            for b in names:
                parent = rig.BONES[b][0]
                up = np.linalg.inv(d[parent]) if parent else np.eye(4)
                basis = np.linalg.inv(rest[b]) @ up @ d[b] @ rest[b]
                loc, rot, _ = Matrix(basis.tolist()).decompose()
                if b in turned and turned[b].dot(rot) < 0:
                    rot.negate()
                turned[b] = rot.copy()
                pb = ob.pose.bones[b]
                pb.location, pb.rotation_quaternion = loc, rot
                pb.keyframe_insert("location", frame=i * step)
                pb.keyframe_insert("rotation_quaternion", frame=i * step)
        track = ob.animation_data.nla_tracks.new()
        track.name = fam
        strip = track.strips.new(fam, 0, act)
        strip.name = fam
        ob.animation_data.action = None
        track.mute = True
    for track in ob.animation_data.nla_tracks:
        track.mute = False
    ge_asset.export(out, textures=True, animations=True)


def main():
    _, out = ge_asset.start()
    with ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        made = make(pool)
    p, t = made[0], made[1]
    print(f"warden: {len(p)} points, {len(t)} triangles")
    if os.environ.get("WARDEN_KEEP"):  # the arrays kept beside, to look at without Blender
        np.savez(os.environ["WARDEN_KEEP"], *made)
    export(out, *made)


if __name__ == "__main__":
    main()
