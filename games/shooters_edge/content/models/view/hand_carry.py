# What the free hand brings in a reload, and its fingers' joints: the left hand lets go of its hold,
# closes on the shell, the grenade or the magazine it brings, pushes it home, and takes its hold
# again.
#
# - THE GRASP (`_Grasp`): how the hand holds that part is found as its hold on the weapon is: moved
#   and turned a little round the place the builder names until the fingers close on it with the
#   thumb against them, clear of the weapon it goes into.
# - THE JOINTS (`_rig`): the hand's mesh hangs on fifteen bones, each finger's three and the thumb's,
#   and bends from the hold it was sculpted in to the grasp.
# - THE WAY (`Reload.place`): the part goes with the hand and is in its place in the weapon when the
#   hand is; a spare waits inside the forearm, where nobody sees it, and no part is ever swapped or
#   shrunk in sight.
#
# ge:summary A reload's free hand: the grasp on what it brings, finger bones, the part carried
# ge:keywords hand glove reload grasp fingers bones skin armature carry magazine shell spare builder
# ge:skill held-weapons assets

import math

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import hand_pose as hp

CM = 100.0
FLIP = np.diag((-1.0, 1.0, 1.0))  # the left hand's own frame to the one hand_pose stands bones in
BOX = np.array(((-13.0, -5.0, -17.0), (13.0, 23.0, 8.0)))  # round the hand, where it may close, cm
CELL = 0.35  # cm
CLEAR = 0.7  # how dear it is to touch the weapon with the hand that loads it: it does push
FAR = 4.0  # further off than this is all the same, cm
SLIP = 0.09  # how long a thing pushed in takes to go out of sight, s
SLEEVE = (0.022, 0.15)  # how thick and how long a thing the forearm hides, m
FINGERS = ("index", "middle", "ring", "little", "thumb")


class _Near:
    """How far a point is from a surface (cm; less than 0 inside it), read off a grid round the
    hand."""

    def __init__(self, tree):
        lo, hi = BOX
        self.n = np.ceil((hi - lo) / CELL).astype(int) + 1
        axes = [lo[k] + np.arange(self.n[k]) * CELL for k in range(3)]
        out = np.full(self.n, FAR)
        find = tree.find_nearest
        for i, x in enumerate(axes[0]):
            for j, y in enumerate(axes[1]):
                row = out[i, j]
                for k, z in enumerate(axes[2]):
                    p = Vector((x, y, z))
                    at, way, _, d = find(p, FAR)
                    if at is not None:
                        row[k] = d if (p - at).dot(way) >= 0 else -d
        self.d = out

    def __call__(self, p):
        q = np.clip((np.asarray(p) - BOX[0]) / CELL, 0, self.n - 1.001)
        i = q.astype(int)
        f = q - i
        out = 0.0
        for c in range(8):
            o = np.array(((c >> 2) & 1, (c >> 1) & 1, c & 1))
            w = np.prod(np.where(o, f, 1 - f), axis=-1)
            j = i + o
            out = out + w * self.d[j[..., 0], j[..., 1], j[..., 2]]
        return out

    def way(self, p):
        """The way off the surface at `p`."""
        e = np.eye(3) * 0.4
        g = np.array([self(p + e[k]) - self(p - e[k]) for k in range(3)])
        return g / (np.linalg.norm(g) + 1e-9)


def _tree(nodes, worlds, to):
    """The meshes of `nodes` {name: object} at `worlds`, taken by the 4 x 4 `to` (to cm, and to
    the right hand's side: the mirror turns every face over)."""
    vs, fs = [], []
    for g, o in nodes.items():
        n = len(vs)
        m = to @ worlds[g]
        vs += [m @ v.co for v in o.data.vertices]
        fs += [[n + i for i in reversed(p.vertices)] for p in o.data.polygons]
    return BVHTree.FromPolygons(vs, fs)


class _Grasp:
    """The hand closed on a part: `move` (4 x 4, cm, the hand's frame as the builder named it to
    where it holds best), the fingers and the thumb."""

    def __init__(self, part, weapon, strain, wide=False):
        """`strain(r, d)`: how hard the arm finds the hand moved so. `wide`: any side of the part
        will do, not only the one the builder turned the hand to."""
        self.part, self.weapon, self.strain, self.stay = part, weapon, strain, 0.15 if wide else 1.0
        rng = np.random.default_rng(5)
        self.thumbs = [hp.thumb(*x) for x in
                       np.array((34, 48, 55, 18, 26)) + rng.normal(size=(90, 5)) * (16, 18, 16, 14, 16)]
        beads = [[c.beads(j, 4) for j in range(3)] for c in self.thumbs]
        self.thumb_p = np.array([np.concatenate([b[0] for b in c]) for c in beads])
        self.thumb_r = np.array([np.concatenate([b[1] for b in c]) for c in beads])
        # Looked for from where the builder names it, and from the part's middle in the fingers' pads,
        # at the fingers' roots and in the palm, the hand as it was turned and rolled either way.
        at = np.argwhere(part.d < 0)
        mid = BOX[0] + (at.mean(0) if len(at) else part.n / 2) * CELL
        starts = [np.zeros(6)]
        for pocket in ((-0.9, 11.0, -3.6), (0.0, 9.0, -3.2), (0.4, 7.6, -2.6)):
            for tip, roll in [(a, b) for a in ((-50.0, 0.0, 50.0) if wide else (0.0,))
                              for b in ((-90.0, -45.0, 0.0, 45.0, 90.0) if wide else (-30.0, 0.0, 30.0))]:
                x = np.array((0, 0, 0, tip, roll, 0), float)
                r, d = self._move(x)
                x[:3] = np.clip(mid - r @ np.array(pocket) - d, -5, 5) if not wide else mid - r @ np.array(pocket) - d
                starts.append(x)
        tried = [hp.search(self._cost, x, (1.2, 1.2, 1.2, 10, 10, 10), rng, 2, 10) for x in starts]
        tried.sort(key=lambda t: t[1])
        x, cost = min((hp.search(self._cost, t[0], (0.9, 0.9, 0.9, 8, 8, 8), rng, 8, 26)
                       for t in tried[:4]), key=lambda t: t[1])
        fingers, best = self._close(x)
        r, d = self._move(x)
        gap = self._gap(r, d)
        self.fingers = fingers
        self.thumb, _ = hp.place_thumb(np.eye(4)[:3], gap, fingers, self._like(best))
        self.move = Matrix.Translation(d) @ Matrix(r.tolist()).to_4x4()
        self.cost, self.x = cost, x

    @staticmethod
    def _like(c):
        """A thumb's five angles, read back from its chain."""
        way = c.axes[0][:, 1]
        drop = math.degrees(math.asin(max(-1.0, min(1.0, -way[2]))))
        out = math.degrees(math.atan2(-way[0], way[1]))
        lies = hp.turn((0, 0, 1), out) @ hp.turn((1, 0, 0), -drop)
        r = lies.T @ c.axes[0]
        return out, drop, math.degrees(math.atan2(r[0, 2], r[0, 0])), c.bends[1], c.bends[2]

    @staticmethod
    def _move(x):
        r = hp.turn((1, 0, 0), x[3]) @ hp.turn((0, 1, 0), x[4]) @ hp.turn((0, 0, 1), x[5])
        about = np.array((0.0, 7.5, -2.5))
        return r, about - r @ about + x[:3]

    def _gap(self, r, d, of=None):
        of = of or self.part
        return lambda p: of(np.asarray(p) @ r.T + d)

    def _close(self, x):
        r, d = self._move(x)
        gap = self._gap(r, d)
        # A finger with nothing under it closes about as far as the one beside it.
        fingers, most = [], 0.8
        for i in range(4):
            fingers.append(hp.close(i, np.eye(4)[:3], gap, 0.0, until=(most,) * 3))
            most = min(0.8, sum(fingers[-1].bends) / 272 + 0.14)
        off = gap(self.thumb_p) - self.thumb_r
        free = self._gap(r, d, self.weapon)(self.thumb_p) - self.thumb_r
        cost = 9.0 * (np.minimum(off + 0.15, 0) ** 2).sum(1) + 2.0 * np.minimum(np.abs(off[:, 10] + 0.08), 2) ** 2
        cost += CLEAR * (np.minimum(free + 0.15, 0) ** 2).sum(1)
        return fingers, self.thumbs[int(np.argmin(cost))]

    def _cost(self, x):
        r, d = self._move(x)
        gap, free = self._gap(r, d), self._gap(r, d, self.weapon)
        fingers, th = self._close(x)
        cost = self.stay * (0.012 * (x[:3] ** 2).sum() + 0.0006 * (x[3:] ** 2).sum()) + 0.12 * self.strain(r, d)
        cost += 9.0 * (np.minimum(gap(hp.PALM) - hp.PALM_R + hp.PRESS, 0) ** 2).sum()
        cost += CLEAR * (np.minimum(free(hp.PALM) - hp.PALM_R + 0.2, 0) ** 2).sum()
        ways = []
        for c, much in zip(fingers + [th], (1.0, 1.0, 0.5, 0.2, 2.0)):
            pad = c.joints[2] * 0.4 + c.joints[3] * 0.6
            cost += much * min(abs(gap(pad) - c.thick[3] + 0.08), 1.6) ** 2
            for j in range(3):
                p, thick = c.beads(j, 4)
                cost += 9.0 * (np.minimum(gap(p) - thick + 0.18, 0) ** 2).sum()
                cost += CLEAR * (np.minimum(free(p) - thick + 0.15, 0) ** 2).sum()
            ways.append(self.part.way(pad @ r.T + d))
        # The thumb across from the fingers, the thing between them.
        return cost + 1.4 * (1.0 + (ways[0] + ways[1]) @ ways[4] / 2)


def _between(a, b, e):
    """A finger `e` of the way from chain `a` to `b`."""
    q = Matrix(a.first.tolist()).to_quaternion().slerp(Matrix(b.first.tolist()).to_quaternion(), e)
    bends = [x + (y - x) * e for x, y in zip(a.bends, b.bends)]
    return hp.Chain(a.at, np.array(q.to_matrix()), a.long, bends, a.thick)


def _weights(p, chains):
    """How far each point (cm, the hand's frame) goes with each finger bone: (points, 15); the rest
    of each stays with the palm."""
    out = np.zeros((len(p), 15))
    near = np.stack([_along(p, c)[1] for c in chains])
    mine = np.argmin(near, 0)
    for i, c in enumerate(chains):
        at, d = _along(p, c)
        w = np.zeros((len(p), 3))
        # Past each joint by its own thickness either way the skin has gone over to the next bone.
        past = [np.clip(at[:, k] / (c.thick[k] * 1.5) + (0.35 if k == 0 else 0.5), 0, 1)
                for k in range(3)]
        past = [x * x * (3 - 2 * x) for x in past]
        w[:, 0] = past[0] * (1 - past[1])
        w[:, 1] = past[1] * (1 - past[2])
        w[:, 2] = past[2] * past[1]
        w[:, 1] += past[0] * past[1] - w[:, 1] - w[:, 2]
        w = np.clip(w, 0, 1) * np.clip((2.3 - d) / 0.8, 0, 1)[:, None]
        out[:, i * 3:i * 3 + 3] = np.where((mine == i)[:, None], w, 0)
    return out


def _eased(w, p, web, mesh):
    """The weights shared out along the skin, so that it bends over a joint and does not fold; most of
    all in the `web` between the thumb and the first finger."""
    e = np.empty(len(mesh.edges) * 2, int)
    mesh.edges.foreach_get("vertices", e)
    a, b = e.reshape(-1, 2).T
    count = np.maximum(np.bincount(e, minlength=len(p)), 1)[:, None]
    much = np.exp(-((np.linalg.norm(p - web, axis=1) / 2.6) ** 4))[:, None]
    for i in range(24):
        total = np.zeros_like(w)
        np.add.at(total, a, w[b])
        np.add.at(total, b, w[a])
        w = w + (0.5 if i < 2 else 0.5 * much) * (total / count - w)
    return w


def _along(p, c):
    """How far past each joint of `c` the points lie along the bone from it (cm), and how far off
    the finger in its own thicknesses."""
    past, off = [], []
    for k in range(3):
        a, b = c.joints[k], c.joints[k + 1]
        way = (b - a) / np.linalg.norm(b - a)
        t = (p - a) @ way
        past.append(t if k == 0 else (p - a) @ _half(c, k))
        on = a + np.clip(t, 0, np.linalg.norm(b - a))[:, None] * way
        off.append(np.linalg.norm(p - on, axis=1) / c.thick[k])
    return np.stack(past, 1), np.min(off, 0)


def _half(c, k):
    """The way through joint `k`: between the bone before it and the one after."""
    h = c.axes[k - 1][:, 1] + c.axes[k][:, 1]
    return h / np.linalg.norm(h)


def _local(r, at):
    """A turn and a place in the hand's frame (cm) as the node's own (m)."""
    m = Matrix((FLIP @ r @ FLIP).tolist()).to_4x4()
    m.translation = Vector(FLIP @ at / CM)
    return m


def _rig(kit, nodes, hold):
    """The left hand's node made an armature of its finger bones with the mesh hung on it."""
    mesh = nodes["hand_l"]
    chains = hold.fingers + [hold.thumb]
    data = bpy.data.armatures.new(mesh.name + "_bones")
    rig = bpy.data.objects.new(mesh.name + "_bones", data)
    bpy.context.scene.collection.objects.link(rig)
    rig.parent, rig.rotation_mode = mesh.parent, "QUATERNION"
    rig.matrix_parent_inverse = Matrix.Identity(4)
    rig.matrix_basis = mesh.matrix_basis.copy()
    for o in bpy.context.scene.objects:
        o.select_set(o == rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    palm = data.edit_bones.new("l_palm")
    palm.head, palm.tail = (0, 0, 0), (0, 0.08, 0)
    names = []
    for name, c in zip(FINGERS, chains):
        before = palm
        for k in range(3):
            b = data.edit_bones.new("l_%s%d" % (name, k))
            b.head, b.tail = (Vector(FLIP @ c.joints[k + e] / CM) for e in (0, 1))
            b.parent, before = before, b
            names.append(b.name)
    bpy.ops.object.mode_set(mode="OBJECT")
    p = np.empty(len(mesh.data.vertices) * 3)
    mesh.data.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3) * CM @ FLIP
    w = _eased(_weights(p, chains), p, (chains[4].joints[1] + chains[0].joints[0]) / 2, mesh.data)
    for name, col in zip(["l_palm"] + names, np.concatenate((1 - w.sum(1, keepdims=True), w), 1).T):
        group = mesh.vertex_groups.new(name=name)
        for i in np.nonzero(col > 0.004)[0]:
            group.add([int(i)], float(col[i]), "REPLACE")
    mesh.parent, mesh.matrix_basis = rig, Matrix.Identity(4)
    mesh.modifiers.new("bones", "ARMATURE").object = rig
    nodes["hand_l"] = rig
    for b in rig.pose.bones:
        b.rotation_mode = "QUATERNION"
    return names


def _smooth(t, a, b):
    u = min(max((t - a) / (b - a), 0.0), 1.0) if b > a else float(t >= b)
    return u * u * (3 - 2 * u)


def _mix(a, b, e):
    m = a.to_quaternion().slerp(b.to_quaternion(), e).to_matrix().to_4x4()
    m.translation = a.translation.lerp(b.translation, e)
    return m


class Reload:
    """The trips of a `reload` clip (forge.py's `reload` says what a trip is), each with the times
    (s) its hand is at each place: `grab` it closes on the spent part, `pull` it is off with it,
    `out` clear of the weapon, `far` and `back` out of sight, `near` before the weapon, `home`, `go`
    it lets go; `end` the clip's."""

    def __init__(self, rest, trips, tilt, opens, far, end):
        self.tilt = tilt
        self.rest, self.trips, self.opens, self.far, self.end = Vector(rest), trips, opens, Vector(far), end

    def settle(self, kit, nodes):
        """The grasps found and the hand hung on its bones."""
        arm = self.arm = next(a for a in kit.arms if a["side"] == "l")
        self.hold, held = kit.hold["l"], arm["held"]
        seat = {t["part"]: Vector(t.get("seat", (0, 0, 0))) for t in self.trips}
        open_ = {}
        for g in kit.ordered():
            p = kit.parent[g]
            local = (kit.world[p].inverted() @ kit.world[g]) if p is not None else kit.world[g]
            d, r = self.opens.get(g, ((0, 0, 0), (0, 0, 0)))
            open_[g] = (open_[p] if p is not None else Matrix.Identity(4)) @ kit.moved(local, Vector(d) + seat.get(g, Vector()), r)
        self.body = kit.world["body"]
        tilt = kit.moved(self.body, *self.tilt) @ self.body.inverted()
        solids = {g: o for g, o in nodes.items() if g in kit.world and o.type == "MESH"}
        brought = {t["part"] for t in self.trips}
        self.hand_rest = kit.world[arm["holds"]] @ self.hold
        self.where, done = {}, {}
        for trip in self.trips:
            g = trip["part"]
            home = open_[g]
            hand = kit.moved(kit.world[arm["holds"]], Vector(trip["at"]) - self.rest,
                             trip.get("turn", (0, 0, 0))) @ self.hold
            like = trip.get("like")
            if like in done:  # the same thing again is held the same way
                grasp = done[like]
                was = next(t for t in self.trips if t["part"] == like)
                hand = Matrix.Translation(Vector(trip["at"]) - Vector(was["at"])) @ self.where[like]["hand"]
            else:
                to = Matrix(np.diag((-CM, CM, CM, 1)).tolist()) @ hand.inverted()
                part = _Near(_tree({g: nodes[g]}, {g: home}, to))
                rest = _Near(_tree({k: o for k, o in solids.items() if k not in brought}, open_, to))
                back = Matrix(np.diag((-1 / CM, 1 / CM, 1 / CM, 1)).tolist())

                def moved(r, d, hand=hand, back=back):
                    return hand @ back @ (Matrix.Translation(d) @ Matrix(r.tolist()).to_4x4()) @ back.inverted()

                def strain(r, d, moved=moved, way=Matrix.Translation(trip["way"])):
                    h = moved(r, d)
                    return kit.strain(arm, tilt @ h) + kit.strain(arm, tilt @ way @ h)

                grasp = done[g] = _Grasp(part, rest, strain, trip.get("wide", False))
                hand = hand @ back @ grasp.move @ back.inverted()
                print("held-hand: the left hand closes on %s: moved (%.1f, %.1f, %.1f) cm, turned "
                      "(%.0f, %.0f, %.0f) deg, off by %.2f" % (g, *grasp.x, grasp.cost))
            box = np.array([v.co for v in nodes[g].data.vertices])
            lo, hi = box.min(0), box.max(0)
            size = np.sort(hi - lo)
            fit = min(1.0, 2 * SLEEVE[0] / math.hypot(*size[:2]), SLEEVE[1] / size[2])
            long = Vector([float(k == int(np.argmax(hi - lo))) for k in range(3)])
            self.where[g] = {"hand": hand, "part": home, "grasp": grasp, "small": fit,
                             "mid": Vector((lo + hi) / 2), "long": long, "on": kit.parent[g],
                             "seat": open_[kit.parent[g]].inverted() @ home}
        self.held = held
        self.bones = _rig(kit, nodes, held)
        self.rig = nodes["hand_l"]
        self.spares = [t["part"] for t in self.trips if not t.get("takes")]
        self._keys()

    def _keys(self):
        """The hand's places through the clip, in the resting body's axes."""
        keys = [(0.0, self.hand_rest), (0.12, self.hand_rest)]
        for trip in self.trips:
            home = self.where[trip["part"]]["hand"]
            near = Matrix.Translation(trip["way"]) @ home
            far = Matrix.Translation(self.far - Vector(trip["at"])) @ home
            if trip.get("takes"):
                keys += [(trip["grab"], home), (trip["pull"], home), (trip["out"], near)]
            keys += [(trip["far"], far), (trip["back"], far), (trip["near"], near),
                     (trip["home"], home), (trip["go"], home)]
        keys += [(self.trips[-1]["go"] + 0.18, self.hand_rest), (self.end, self.hand_rest)]
        self.keys = keys

    def path(self, t):
        """The hand at `t`, in the resting body's axes."""
        for (t0, a), (t1, b) in zip(self.keys, self.keys[1:]):
            if t <= t1:
                return _mix(a, b, _smooth(t, t0, t1))
        return self.keys[-1][1]

    def anchor(self, t, body):
        """The support anchor's world at `t` with the body at `body`."""
        return body @ self.body.inverted() @ self.path(t) @ self.hold.inverted()

    def place(self, t, worlds, size):
        """The parts brought put in the hand, the weapon or the sleeve at `t`."""
        hand = worlds["hand_l"]
        before = 0.0  # when the hand is free to reach for it
        for trip in self.trips:
            g, w = trip["part"], self.where[trip["part"]]
            inside = worlds[w["on"]] @ w["seat"]
            if "slips" in trip:
                deeper = Vector(trip["slips"]) * _smooth(t, trip["home"], trip["home"] + SLIP)
                inside = worlds[w["on"]] @ Matrix.Translation(deeper) @ w["seat"]
            # The hand may be turned a little off its path for its arm's ease; what it holds goes with
            # it out in the open and straight by the path at the weapon.
            by = worlds["body"] @ self.body.inverted() @ self.path(t) @ w["hand"].inverted() @ w["part"]
            along = hand @ w["hand"].inverted() @ w["part"]
            if trip.get("takes"):
                if "slips" in trip:  # it stands out of its place once the weapon is open, to be held
                    rise = _smooth(t, 0.16, trip["grab"]) - _smooth(t, trip["home"], trip["home"] + SLIP)
                    worlds[g] = worlds[w["on"]] @ Matrix.Translation(Vector(trip["slips"]) * (1 - rise)) @ w["seat"]
                if trip["grab"] <= t <= (trip["home"] if "slips" in trip else trip["go"]):
                    off = _smooth(t, trip["pull"], trip["out"]) * (1 - _smooth(t, trip["near"], trip["home"]))
                    worlds[g] = _mix(by, along, off)
            elif t >= trip["back"]:
                worlds[g] = inside if t >= trip["home"] else \
                    _mix(along, by, _smooth(t, trip["near"], trip["home"]))
                size[g] = 1.0
            else:
                fore = worlds["hand_l_fore"]
                stow = fore.to_quaternion().to_matrix() @ Vector((0, 1, 0)).rotation_difference(
                    w["long"]).to_matrix().transposed()
                stow = stow.to_4x4()
                stow.translation = fore @ Vector((0, 0.17, 0)) - stow.to_3x3() @ w["mid"]
                e = _smooth(t, before, trip["far"])
                size[g] = w["small"] + (1 - w["small"]) * e
                # Mixed by its middle: that is what must stay inside the sleeve.
                m = _mix(stow, along, e)
                mid = (stow @ w["mid"]).lerp(along @ w["mid"], e)
                m.translation = mid - m.to_3x3() @ w["mid"] * size[g]
                worlds[g] = m
            before = trip["go"]

    def bend(self, t, frame):
        """The fingers' bones keyed at `t`."""
        e, grasp = 0.0, self.where[self.trips[0]["part"]]["grasp"]
        for trip in self.trips:
            e = max(e, _smooth(t, 0.12, trip.get("grab", trip["far"])))
        e *= 1 - _smooth(t, self.trips[-1]["go"], self.trips[-1]["go"] + 0.18)
        bones, rest = self.rig.pose.bones, self.rig.data.bones
        posed = {"l_palm": rest["l_palm"].matrix_local}
        i = 0
        for a, b in zip(self.held.fingers + [self.held.thumb], grasp.fingers + [grasp.thumb]):
            c = _between(a, b, e)
            for k in range(3):
                name = self.bones[i]
                i += 1
                turned = c.axes[k] @ a.axes[k].T
                d = _local(turned, c.joints[k] - turned @ a.joints[k])
                own, up = rest[name].matrix_local, rest[name].parent
                posed[name] = d @ own
                basis = (up.matrix_local.inverted() @ own).inverted() @ posed[up.name].inverted() @ posed[name]
                bones[name].rotation_quaternion = basis.to_quaternion()
                bones[name].keyframe_insert(data_path="rotation_quaternion", frame=frame)
