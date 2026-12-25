# A hand put on a weapon: where it may hold (the settling's candidates), the bones closed onto the
# weapon's surface (hand_pose.py), the glove sculpted round them (hand_sculpt.py) and made the mesh
# the game draws. Used by weapon_kit.py alone. The left hand is the right one made on the weapon's
# mirror image and mirrored back.
#
# ge:summary Puts the shared gloved hand on a held weapon: candidates, contact, sculpt, game mesh
# ge:keywords hand glove hold grip cradle pistol trigger settle mesh weapon-kit builder blender
# ge:skill held-weapons assets

import functools
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import arm_sculpt as arms
import charts
import hand_pose as hp
import hand_sculpt as hs
import mesh
import sdf

CM = 100.0
# How obliquely a handle crosses the palm, deg off square to the fingers: a POWER grip little, a
# PISTOL grip a little more (the forefinger is free of it), a CRADLE (a fore-end lying in the open
# hand) much. The kit tries each and keeps the one whose arm is most natural.
OBLIQUE = {"power": (10, 18, 26, 34), "pistol": (18, 24, 30, 36), "cradle": (22, 30, 38, 46, 54)}
HIGH = {"power": -0.8, "pistol": 0.6, "cradle": 0.0}  # cm along the grip from its `centre`
CELL = 0.065  # cm, the sculpt's own points: finer than a texel of the picture
TRIANGLES = 1900  # what the game draws of a hand
FORE = (24, 0.075)  # a forearm's sides, and its sculpt's points
UPPER = (16, 0.17)  # an upper arm's
REACH, ARM_REACH = 0.0016, 0.007  # how far a hand's and an arm's game mesh may lie under its sculpt, m



def turns(arm):
    """The turns round its grip the settling tries, deg. On a pistol grip the fork of the thumb stays
    behind it, or the forefinger does not reach the trigger as a forefinger does."""
    lo, hi = (-18, 33) if arm["grip"] == "pistol" else (-arm["turn_range"], arm["turn_range"])
    return range(lo, hi + 1, 3)


def _flip(side, a):
    a = np.array(a, float)
    if side == "l":
        a[..., 0] *= -1
    return a


def _axes(arm, turned, oblique):
    """The hand's axes (columns) for a hold `turned` round the grip and `oblique` across it, in the
    right hand's (mirrored for a left) built frame, and the grip's own."""
    c, a, k = (_flip(arm["side"], arm[n]) for n in ("centre", "axis", "knuckles"))
    e1 = k - a * (k @ a)
    e1 /= np.linalg.norm(e1)
    e2 = np.cross(a, e1)
    phi = math.radians(-40.0 + turned)  # the back of the hand's way, round the grip
    if arm["side"] == "l":
        phi = math.radians(-40.0 - turned)
    back = e1 * math.cos(phi) + e2 * math.sin(phi)
    along = -e1 * math.sin(phi) + e2 * math.cos(phi)
    b = math.radians(oblique)
    y = along * math.cos(b) + a * math.sin(b)
    x = np.cross(y, back)
    return np.stack((x, y, back), 1), c, a


def _placed(arm, turned, oblique, slide=None):
    r, c, a = _axes(arm, turned, oblique)
    at = np.zeros((3, 4))
    at[:, :3] = r
    # The handle crosses under the knuckles; its middle lies between the second and third fingers.
    where = np.array((0.62, 7.3, -1.15 - arm["grip_r"] * CM))
    if slide is None:
        slide = HIGH[arm["grip"]]
    at[:, 3] = c * CM + a * slide - r @ where
    return at


def stand(arm, turned, oblique):
    """The wrist, a point toward the knuckles and the way across to the thumb (m, built frame)."""
    at = _placed(arm, turned, oblique)
    w = at[:, 3] / CM
    return (Vector(_flip(arm["side"], w)), Vector(_flip(arm["side"], w + at[:, 1] * 0.09)),
            Vector(_flip(arm["side"], -at[:, 0])))


def solid(parts):
    """What a hand can touch: every part of the weapon as it stands."""
    dg = bpy.context.evaluated_depsgraph_get()
    vs, fs = [], []
    for o in parts:
        if o.get("ge_group", "body").startswith("hand_"):
            continue
        me = o.evaluated_get(dg).to_mesh()
        n = len(vs)
        vs += [o.matrix_world @ v.co for v in me.vertices]
        fs += [[n + i for i in p.vertices] for p in me.polygons]
    return BVHTree.FromPolygons(vs, fs)


def _gap(tree, side):
    def gap(p):
        q = _flip(side, p) / CM
        return np.array([tree.find_nearest(Vector(x))[3] for x in q]) * CM
    return gap


def close_on(arm, tree):
    """The hand of `arm` closed on the weapon."""
    kind = arm["grip"]
    gap = _gap(tree, arm["side"])
    square = -0.55 * arm["oblique"]
    # A handle is held as high as the hand has room: down it goes until the forefinger closes too,
    # and under a trigger's guard until the middle finger does.
    lead = {"power": 0, "pistol": 1}.get(kind)
    for slide in ((0.0,) if lead is None else np.arange(0.4 * (1 - lead), -2.9, -0.4)):
        at = hp.press_palm(_placed(arm, arm["turned"], arm["oblique"], slide), gap)
        fingers = [hp.close(i, at, gap, square) for i in range(4)]
        if lead is None or sum(fingers[lead].bends) > 0.8 * sum(fingers[lead + 1].bends):
            break
    if kind == "pistol":
        c = _flip(arm["side"], arm["centre"]) * CM
        fingers[0], _ = hp.on_trigger(at, gap, c + np.array(TRIGGER), np.array((-0.96, 0.10, 0.10)),
                                      square + 6)
    like, aim = {"pistol": ((30, 38, 60, 14, 22), np.array((0.15, 0.93, -0.32))),
                 "power": ((26, 46, 70, 26, 34), None),
                 "cradle": ((48, 34, 45, 10, 14), None)}[kind]
    th, _ = hp.place_thumb(at, gap, fingers, like, aim)
    return hp.Hold(at, fingers, th)


# The trigger's front from a pistol grip's `centre` (forge.grip hangs both), and half a finger, cm.
TRIGGER = (0.25, 7.85, 5.35)


def leather():
    """The glove's material: what `hand_sculpt.dress` painted on the sculpt's points, shaded in its
    hollows, the fine grain of the hide in its relief."""
    import weapon_kit as wk
    mat = bpy.data.materials.get("glove")
    if mat is not None:
        return mat
    mat = bpy.data.materials.new("glove")
    g = wk._Graph(mat)
    hide = g.node("ShaderNodeAttribute", attribute_name="hide").outputs["Color"]
    look = g.node("ShaderNodeSeparateColor")
    g.link(g.node("ShaderNodeAttribute", attribute_name="look").outputs["Color"], look.inputs[0])
    near = g.node("ShaderNodeAmbientOcclusion", samples=12, only_local=True)
    near.inputs["Distance"].default_value = 0.008
    colour = g.mix(1.0, hide, wk._gray(g, g.lerp(near.outputs["AO"], 0.30, 1.04)), "MULTIPLY")
    emit = g.node("ShaderNodeEmission")
    g.link(colour, emit.inputs["Color"])
    none = g.node("ShaderNodeEmission")
    none.inputs["Color"].default_value = (0, 0, 0, 1)
    out = g.node("ShaderNodeOutputMaterial")
    g.link(emit.outputs[0], out.inputs["Surface"])
    open_to = g.node("ShaderNodeAmbientOcclusion", samples=16, only_local=True)
    open_to.inputs["Distance"].default_value = 0.05
    meets = g.node("ShaderNodeCombineColor")
    g.link(open_to.outputs["AO"], meets.inputs[0])
    g.link(look.outputs[0], meets.inputs[1])
    g.link(look.outputs[1], meets.inputs[2])
    meets_emit = g.node("ShaderNodeEmission")
    g.link(meets.outputs[0], meets_emit.inputs["Color"])
    bump = g.node("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 1.0
    g.link(g.math("MULTIPLY", g.noise(g.coords(), 1100.0, 2.0, 0.5), 0.00016), bump.inputs["Height"])
    relief = g.node("ShaderNodeBsdfDiffuse")
    g.link(bump.outputs["Normal"], relief.inputs["Normal"])
    g.node("ShaderNodeTexImage").name = "bake_target"
    mat["ge_colour"], mat["ge_glow"], mat["ge_surface"] = emit.name, none.name, meets_emit.name
    mat["ge_relief"], mat["ge_glows"] = relief.name, False
    return mat


class Piece:
    """One sculpted piece of an arm: its form and leather (cm, its own frame, a right arm's), and
    where it stands in the weapon's frame: turned and moved by `at`, mirrored on the left, `away`
    metres off along X. `detail`: the game mesh's triangles, or the sides of an arm's `tube`."""

    def __init__(self, group, side, form, detail, cell, at=None, away=0.0, tube=None):
        self.group, self.side = group, side
        self.shape, self.dress, self.bounds = form
        self.detail, self.cell, self.away, self.tube = detail, cell, away, tube
        self.reach = ARM_REACH if tube else REACH
        self.at = np.eye(4)[:3] if at is None else at

    def home(self, p, faces):
        p = _flip(self.side, hp.outward(self.at, p)) / CM + (self.away, 0, 0)
        return p, faces[:, ::-1] if self.side == "l" else faces

    def sculpt(self):
        """The fine surface with its leather, in the weapon's frame (m): points, quads, colour,
        look."""
        p, q = sdf.surface(self.shape, *self.bounds, self.cell)
        n = sdf.slope(self.shape, p, 0.06)
        high, rgb, rough, metal = self.dress(p, n)
        p, q = self.home(p + n * high[:, None], q)
        return p, q, rgb, np.stack((rough, metal, np.zeros_like(rough)), 1)


def _charts(p, t):
    """The mesh on flat charts, few and large: a chart that would lie over itself is cut a little
    finer until it does not. (A corner's place, cm; how many.)"""
    uv, count = np.zeros((len(t), 3, 2)), 0
    todo = [(range(len(t)), 0.25, 0.05)]
    while todo:
        only, flat, lean = todo.pop()
        for held, way in charts.grown(p, t, only, flat, lean):
            xy = charts.flat(p, t[held], way)
            if flat < 0.85 and len(held) > 1 and charts.folded(xy) > 0.015:
                todo.append((held, flat + 0.12, lean + 0.07))
                continue
            uv[held] = xy
            count += 1
    return uv, count


def _thinned(piece):
    """The sculpt cut down to the game's mesh, its normals the sculpt's own, on flat charts."""
    p, q = sdf.surface(piece.shape, *piece.bounds, 0.11)  # finer than hs.SLIT
    p, t = mesh.cut_down(p, q, piece.detail)
    uv, count = _charts(p, t)
    print("held-hand: %s: %d triangles, %d points, %d charts" % (piece.group, len(t), len(p), count))
    return p, t, sdf.slope(piece.shape, p, 0.08), uv


def game_mesh(piece):
    """The mesh the game draws, and its flat charts (cm, a corner)."""
    p, t, n, uv = arms.tube(piece.tube, piece.detail) if piece.tube else _thinned(piece)
    p, t = piece.home(p, t)
    if piece.side == "l":
        uv = uv[:, ::-1]
    n = _flip(piece.side, n @ piece.at[:, :3].T)
    me = bpy.data.meshes.new(piece.group)
    me.from_pydata(p.tolist(), [], t.tolist())
    me.materials.append(leather())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), dtype=bool))
    me.normals_split_custom_set_from_vertices(n.tolist())
    return me, uv


def mesh_of(name, p, q, rgb, look):
    me = bpy.data.meshes.new(name)
    me.from_pydata(p.tolist(), [], q.tolist())
    for attr, c in (("hide", rgb), ("look", look)):
        a = me.attributes.new(attr, "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.concatenate((c, np.ones((len(c), 1))), 1).astype(np.float32).ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), dtype=bool))
    me.materials.append(leather())
    return me


def _add(kit, piece):
    me, piece.charts = game_mesh(piece)
    o = bpy.data.objects.new(piece.group, me)
    bpy.context.scene.collection.objects.link(o)
    o["ge_group"] = kit.current
    kit.parts.append(o)
    kit.sculpts.append(piece)


def build_arm(kit, group, side, away):
    """The upper arm or the forearm (`group` "hand_<side>_upper" or "_fore") added to `kit`, along +Y
    from its joint, `away` m off along X."""
    fore = group.endswith("fore")
    form = (arms.Fore if fore else arms.Upper)(kit.view["forearm" if fore else "upper_arm"] * CM)
    _add(kit, Piece(group, side, (form.shape, form.dress, form.bounds()), *(FORE if fore else UPPER),
                    away=away, tube=form))


def build(kit, arm, tree):
    """The hand made and added to `kit`; the wrist, a point toward the knuckles, the way across."""
    hold = arm["held"] = close_on(arm, tree)
    s = arm["side"]
    form = (hs.shape(hold), functools.partial(hs.dress, hold), hs.bounds(hold))
    _add(kit, Piece("hand_" + s, s, form, TRIANGLES, CELL, hold.at))
    w = hold.at[:, 3] / CM
    return Vector(_flip(s, w)), Vector(_flip(s, w + hold.at[:, 1] * 0.09)), Vector(_flip(s, -hold.at[:, 0]))


def lay_charts(obj, piece, first):
    """A piece's own charts put in place of the unwrap's, at the scale the unwrap gave the rest."""
    me = obj.data
    uv = np.empty(len(me.loops) * 2, dtype=np.float32)
    layer = me.uv_layers.active.data
    layer.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    at = me.polygons[first].loop_start
    mine = slice(at, at + piece.charts.size // 2)
    was = uv[mine].reshape(-1, 3, 2)
    flat = piece.charts

    def area(x):
        a, b = x[:, 1] - x[:, 0], x[:, 2] - x[:, 0]
        return np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum()

    # Each chart keeps a place of its own (they are packed after): spread far apart.
    uv[mine] = (flat * math.sqrt(area(was) / area(flat))).reshape(-1, 2)
    layer.foreach_set("uv", uv.ravel())


class FineBake:
    """The sculpts stood in for the arms' game meshes: `obj` in two, the arms (`low`, what is baked
    onto) and the rest of the weapon (standing by for its shade), and the fine sculpts over them.
    `groups`: the pieces' numbers in the mesh; `moved`: how far a group stands off for the bake (m
    along X)."""

    def __init__(self, obj, pieces, groups, moved):
        scene = bpy.context.scene
        self.whole, self.made, self.fine, self.on = obj, [], [], None
        for piece in pieces:
            me = mesh_of("fine_" + piece.group, *piece.sculpt())
            me.transform(Matrix.Translation((moved.get(piece.group, 0.0), 0, 0)))
            self.fine.append(bpy.data.objects.new("fine_" + piece.group, me))
        self.low, rest = _only(obj, groups, True), _only(obj, groups, False)
        cage = self._cage(dict(zip(groups, (piece.reach for piece in pieces))))
        self.how = {"use_selected_to_active": True, "use_cage": True, "cage_object": cage.name,
                    "max_ray_distance": 2 * max(piece.reach for piece in pieces)}
        self.made = self.fine + [self.low, rest, cage]
        for o in self.made:
            scene.collection.objects.link(o)
        obj.hide_render = cage.hide_render = True
        _choose(self.fine + [self.low], self.low)

    def _cage(self, reach):
        """The game's mesh grown to stand over the sculpts, where the bake looks down from; `reach`:
        a group's number to how far."""
        cage = self.low.copy()
        me = cage.data = self.low.data.copy()
        at, way = (np.empty(len(me.vertices) * 3, dtype=np.float32) for _ in range(2))
        me.vertices.foreach_get("co", at)
        me.vertices.foreach_get("normal", way)
        far = np.zeros(len(me.vertices), dtype=np.float32)
        of = me.attributes["ge_group"].data
        for face in me.polygons:
            far[list(face.vertices)] = reach[of[face.index].value]
        me.vertices.foreach_set("co", at + way * np.repeat(far, 3))
        cage.name = self.low.name + "_cage"
        return cage

    def lay_over(self, picture, over):
        """The baked arms' texels put into `picture`; `over`, which holds them alone, is let go."""
        if self.on is None:
            self.on = _covered(self.low.data, picture.size, 2)
        a, b = (np.empty(len(i.pixels), dtype=np.float32) for i in (picture, over))
        picture.pixels.foreach_get(a)
        over.pixels.foreach_get(b)
        a.reshape(-1, 4)[self.on] = b.reshape(-1, 4)[self.on]
        picture.pixels.foreach_set(a)
        picture.update()
        bpy.data.images.remove(over)

    def done(self):
        for o in self.made:
            bpy.data.objects.remove(o)
        self.whole.hide_render = False
        _choose([self.whole], self.whole)


def _covered(me, size, over):
    """The texels of a picture of `size` (wide, high) that the faces of `me` lie on, and `over` past
    their edges."""
    w, h = size
    uv = np.empty(len(me.loops) * 2, dtype=np.float32)
    me.uv_layers.active.data.foreach_get("uv", uv)
    corner = uv.reshape(-1, 3, 2) * (w, h) - 0.5
    on = np.zeros((h, w), dtype=bool)
    for t in corner:
        lo = np.maximum(np.floor(t.min(0)).astype(int) - over, 0)
        hi = np.minimum(np.ceil(t.max(0)).astype(int) + over, (w - 1, h - 1))
        x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
        a, b, c = t
        way = np.sign((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) or 1.0
        inside = np.ones(x.shape, dtype=bool)
        for p, q in ((a, b), (b, c), (c, a)):
            e = q - p
            inside &= way * (e[0] * (y - p[1]) - e[1] * (x - p[0])) >= -over * np.hypot(*e)
        on[lo[1]:hi[1] + 1, lo[0]:hi[0] + 1] |= inside
    return on.ravel()


def _choose(objects, active):
    for o in bpy.context.scene.objects:
        o.select_set(o in objects)
    bpy.context.view_layer.objects.active = active


def _only(obj, groups, keep):
    """A copy of `obj` with only the faces of `groups` (or, `keep` off, without them), its normals as
    they were."""
    me = obj.data
    of = np.empty(len(me.polygons), dtype=np.int32)
    me.attributes["ge_group"].data.foreach_get("value", of)
    stay = np.isin(of, groups) == keep
    normals = np.empty(len(me.loops) * 3, dtype=np.float32)
    me.corner_normals.foreach_get("vector", normals)
    sizes = np.empty(len(me.polygons), dtype=np.int32)
    me.polygons.foreach_get("loop_total", sizes)
    normals = normals.reshape(-1, 3)[np.repeat(stay, sizes)]
    out = obj.copy()
    out.data = me.copy()
    bm = bmesh.new()
    bm.from_mesh(out.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.flatnonzero(~stay)], context="FACES")
    bm.to_mesh(out.data)
    bm.free()
    out.data.normals_split_custom_set(normals.tolist())
    return out
