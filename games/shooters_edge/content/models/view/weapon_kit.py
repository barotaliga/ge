# weapon_kit: what every Shooter's Edge held-weapon builder (content/models/view/<name>/build.py)
# is made of, run inside headless Blender by `ge asset build <name>` beside the engine's ge_asset.
# A builder adds parts and materials to a Kit and calls `finish`; the kit joins the parts, unwraps
# them, bakes every material into ONE texture (and a glow map), and exports the .glb with the
# texture in it, which the game keeps whole as the held skin (games/shooters_edge/view/weapons.hpp).
#
# THE FRAME is Blender's, in metres, at the weapon's true size, and it is the VIEW's: +X to the
# right, +Y away from the eye (the muzzle's way), +Z up. The game's mount (weapons.hpp § THE MOUNT)
# keeps it so and scales the weapon to its held length. In first person the player sees the
# weapon's LEFT side (-X) and its top: spend the detail there. The melee weapon stands upright in
# the same frame, its edge toward +Y.
#
# THE PARTS are meshes built with bmesh and given a real bevel on their hard edges (the bevel
# modifier, limited by angle, its normals hardened so flat faces shade flat and the bevels catch
# the light): `box`, `lathe` (a profile turned round an axis: barrels with their bore, rings,
# coils, cones), `prism` (a side profile pushed across X: grips, stocks, guards, blades) and
# `loft` (rounded sections along Y: stocks, handles, fore-ends). Every part names its material.
#
# THE MATERIALS are procedural Cycles node graphs (`surface`): a base colour with large mottling,
# streaks along an axis (brushing, scratches) or a grain (wood), knurling or checkering, the EDGES
# worn to another colour (the bevel shader against the surface's normal, broken up by noise), the
# CAVITIES darkened (ambient occlusion), and optionally GLOWING. `finish` bakes their colour as
# emission into the texture, and beside it the relief (a normal map: grain, brushing, the paint's
# chipped edge, every edge rounded) and how the light meets it (occlusion, roughness, metal), which
# the modern look lights it by; the classic look reads the colour alone. What the engine draws is exactly the graph's colour with its
# wear and dirt in it; the engine's own light (engine/viewmodel/light.hpp) does the shading.
#
# THE HANDS AND ARMS (`hand`) are ONE body for every weapon: the same gloves, cuffs, sleeves, sizes
# and materials, coarse on purpose, the left the right's mirror. An arm is a chain of rigid nodes
# jointed where a body is: the SHOULDER (a `torso` node, still unless a clip moves it, as an axe's
# swing does), the ELBOW and the WRIST. Its shoulder is where the game's view has it for this
# weapon (the `se_view` data set: the shoulders from the eye, the weapon's offset and the one scale
# every built weapon is drawn at); its hand holds the part it is told to (a pump's hand rides the
# pump), and every frame of every clip the elbow is found by two-bone IK between the two, bent
# by searching its circle for the place inside the arm's ranges of motion (the shoulder, the elbow
# pointing down and out, the wrist, the forearm's twist: engine/viewmodel/arm.hpp, fed as data)
# with the wrist nearest neutral (`finish` prints the rest pose's angles and the worst). A part may turn about a shoulder (pivot "shoulder_r"):
# a swing led by the arm, the wrist kept. The nodes are named `<name>.hand_<side>...`, which the game leaves out of the
# box it measures the weapon by. The weapon's origin is the grip hand's hold.
#
# `kit.stance` turns the body at rest (degrees, + the left shoulder forward): a long gun is held
# bladed, the support hand far up the fore-end. The shoulders stay where the stance puts them while
# the weapon is held; the arms' angles are measured in the turned body's frame.
#
# `kit.size` scales the weapon's parts as they are added (a builder drawn at one size made to
# another), never the hands; a hand's grip is given at the size the weapon ends up.
#
# MOVING PARTS AND CLIPS: parts added inside `with kit.group("pump", pivot=...)` are one node
# of their own after the bake (its origin at the pivot, a child of `parent`), so a clip can move
# them; everything else is the `body`, whose pivot a builder may set too (the axe swings whole
# about the hand). `kit.clip("fire", keys)` keys each group's offset from rest and its turn over
# time; the clips export as glTF animations, sampled at 60 a second, which the game bakes into
# held frames and plays (`fire` on every shot: games/shooters_edge/view/hand.hpp). Every clip
# starts and ends at rest.
#
# THE TEXTURE is TEX_W x TEX_H (2:1), kept as JPEGs (jpeg_full.py): the islands are unwrapped by
# angle and packed into it, those the eye is near given more of it (`_near`)
# (`_pack`), each texel square, so a grain or a knurl keeps its shape. Eight weapons of this size
# fit the view-model atlas with its gutters; 2048 x 1024 would not (2048 + 1 + 2048 > 4096).
#
# A builder never reads a clock or a seed of its own: the same script gives the same model.
#
# ge:summary The held weapons' Blender kit: bevelled parts, procedural materials, the bake, export
# ge:keywords shooters-edge weapon-kit blender bpy builder hard-surface bevel lathe prism loft
# ge:keywords procedural-material edge-wear cavity ambient-occlusion bake texture glow export
# ge:skill held-weapons assets render

import contextlib
import math

import bmesh
import bpy
from mathutils import Euler, Matrix, Quaternion, Vector, noise
from mathutils.bvhtree import BVHTree

import ge_asset

# Two of these a row with the atlas's one-texel gutters, four rows: eight weapons fill the view-model
# atlas (render/morph.hpp's kMorphAtlasSize, 4096, packed by pack_morph_atlas).
TEX_W, TEX_H = 2040, 1020
RUST_UNDER = (0.110, 0.046, 0.022)  # what a flake of paint leaves on the iron below it
LIGHT_BEVEL = 0.0036  # the light build's: a bevel narrower than this is a sharp edge, m
BAKE_SAMPLES = 16
EDGE_ROUND = 0.0016  # every edge is this round in the normal map, m
GLOW_STRENGTH = 4.0  # a lamp's light over a white surface's, so it blooms
CLOSE_TEXELS = 2.4  # the most the parts nearest the eye get
SLEEVE_TEXELS = 0.35  # a sleeve's texels a metre against the weapon's
UNSEEN_TEXELS = 0.14  # and those of a face inside others
TURNED_TEXELS = 0.34  # of one in the open, but turned from the eye that holds it
MOVING_TEXELS = 0.45  # and of such a face on a part that moves
# Where the eye is in the built frame when the weapon is held to the right, in the middle, to the
# left, high and low (m; games/shooters_edge/view/weapons.cpp's offsets at the build's scale).
EYES = ((-0.20, -0.62, 0.17), (0.0, -0.62, 0.17), (0.20, -0.62, 0.17), (0.0, -0.62, 0.10),
        (0.0, -0.62, 0.24))


# ── Node helpers ──


def _sock(sockets, ident):
    for s in sockets:
        if s.identifier == ident:
            return s
    return sockets[ident]


class _Graph:
    """A material's node tree with small builders that return output sockets."""

    def __init__(self, mat):
        self.nt = mat.node_tree
        self.nt.nodes.clear()
        self.x = 0

    def node(self, kind, **props):
        n = self.nt.nodes.new(kind)
        n.location = (self.x, 0)
        self.x += 40
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def link(self, out, inp):
        self.nt.links.new(out, inp)

    def val(self, v):
        n = self.node("ShaderNodeValue")
        n.outputs[0].default_value = v
        return n.outputs[0]

    def rgb(self, c):
        n = self.node("ShaderNodeRGB")
        n.outputs[0].default_value = (c[0], c[1], c[2], 1.0)
        return n.outputs[0]

    def _in(self, sock, v):
        if isinstance(v, (int, float)):
            sock.default_value = v
        elif isinstance(v, tuple):
            sock.default_value = v if len(v) == 4 else (v[0], v[1], v[2], 1.0)
        else:
            self.link(v, sock)

    def math(self, op, a, b=0.0, clamp=False):
        n = self.node("ShaderNodeMath", operation=op, use_clamp=clamp)
        self._in(n.inputs[0], a)
        self._in(n.inputs[1], b)
        return n.outputs[0]

    def mix(self, fac, a, b, blend="MIX"):
        n = self.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        self._in(_sock(n.inputs, "Factor_Float"), fac)
        self._in(_sock(n.inputs, "A_Color"), a)
        self._in(_sock(n.inputs, "B_Color"), b)
        return _sock(n.outputs, "Result_Color")

    def lerp(self, fac, a, b):
        """The number `a` at 0 and `b` at 1."""
        return self.math("ADD", self.math("MULTIPLY", a, self.math("SUBTRACT", 1.0, fac)),
                         self.math("MULTIPLY", b, fac))

    def coords(self, scale=(1, 1, 1), rot=(0, 0, 0)):
        tc = self.node("ShaderNodeTexCoord")
        mp = self.node("ShaderNodeMapping", vector_type="POINT")
        self.link(tc.outputs["Object"], mp.inputs["Vector"])
        mp.inputs["Scale"].default_value = scale
        mp.inputs["Rotation"].default_value = rot
        return mp.outputs["Vector"]

    def noise(self, vec, scale, detail=4.0, rough=0.5, distort=0.0):
        n = self.node("ShaderNodeTexNoise", noise_dimensions="3D")
        self.link(vec, n.inputs["Vector"])
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = distort
        return n.outputs["Fac"]

    def ramp(self, fac, lo, hi):
        """`fac` mapped so `lo` is 0 and `hi` is 1, clamped."""
        n = self.node("ShaderNodeMapRange", clamp=True)
        self._in(n.inputs["Value"], fac)
        n.inputs["From Min"].default_value = lo
        n.inputs["From Max"].default_value = hi
        return n.outputs["Result"]


# ── Materials ──


def surface(name, base, *, mottle=0.12, mottle_scale=12.0, streak=0.0, streak_axis="Y",
            streak_scale=300.0, grain=None, pattern=None, wear=None, wear_amount=0.0,
            wear_width=0.0025, chip_scale=60.0, cavity=0.55, glow=False, stripes=None,
            zone=None, rough=0.6, metal=0.0, cast=0.0, cast_scale=900.0, bare=None, skin=0.0,
            rust=None, scratch=0.0, dents=0.0, weave=None, wound=None, flake=None, grime=0.0,
            threads=None):
    """A procedural material whose COLOUR the bake keeps (linear RGB tuples), and with it how the
    light meets it: its ROUGHNESS, its METAL and its RELIEF (the normal map):

    base          the colour of the surface
    mottle        the share large blotches vary it by, at `mottle_scale` a metre
    streak        brushing or scratches: thin noise stretched along `streak_axis`, its share
    grain         wood: (dark colour, rings a metre, along which axis) laid over `base`
    pattern       ("diamond", lines a metre, depth): knurling or checkering cut into it
    wear          the colour its worn edges show (bare metal under paint or bluing)
    wear_amount   how far the wear reaches (0 none .. 1 every edge bare)
    cavity        how dark the occluded creases get (0 none .. 1 black)
    glow          the share of its colour it lights itself with (True: all of it; the glow map)
    threads       (colour, forks a metre, how thick, 1 as in the hand): lightning in it, thin forking
                  threads of that colour in the colour and in the glow map
    stripes       (colour, bands a metre): diagonal hazard stripes over `base`
    zone          (axis, from, to, colour): the colour blended in along an axis of the weapon's
                  frame, none at `from` and all of it at `to` (a blade's polished edge)
    rough, metal  how matt it is (0 a mirror .. 1 chalk) and whether it is bare metal (0 or 1)
    cast          the height of its fine grain, m (a casting's, a rubber's), at `cast_scale` a metre
    bare          (roughness, metal) of what shows where it is worn (none: the same as the rest)
    skin          how thick a paint lies on it, m: worn places lie that much deeper
    rust          (colour, share 0 .. 1): rust in blotches, matt, held back where it is worn
    scratch       how many long scratches cross it, in the `wear` colour (0 none .. 1)
    dents         how deep the hammer's marks lie, m
    weave         (lines a metre, along which axis): cord or cloth, its threads across that axis
    wound         (turns a metre, along which axis, depth m): a strip wound round, each turn lying
                  over the one before
    flake         (colour under it, share 0 .. 1): paint flaked off in patches with a rusty rim, most
                  of all along the edges; what shows is `bare`
    grime         how dark soot lies in blotches and toward the hollows (0 none .. 1)
    """
    mat = bpy.data.materials.get(name)
    if mat is not None:
        return mat
    mat = bpy.data.materials.new(name)
    g = _Graph(mat)
    colour = g.rgb(base)
    height = g.val(0.0)  # m: the relief the normal map holds
    gloss, bare_metal = g.val(rough), g.val(metal)
    if grain is not None:
        # Flat-sawn: rings round an axis along the grain whose centre (the pith) lies well
        # outside the part, so the rings cross its faces as long lines, wavy where the noise
        # bends them, with fine dark pores along them.
        dark, rings, axis = grain
        stretch = {"X": (0.08, 1, 1), "Y": (1, 0.08, 1), "Z": (1, 1, 0.08)}[axis]
        pith = {"X": (0, 0.23, 0.17), "Y": (0.23, 0, 0.17), "Z": (0.23, 0.17, 0)}[axis]
        tc = g.node("ShaderNodeTexCoord")
        mp = g.node("ShaderNodeMapping", vector_type="POINT")
        g.link(tc.outputs["Object"], mp.inputs["Vector"])
        mp.inputs["Location"].default_value = pith
        vec = mp.outputs["Vector"]
        warp = g.noise(g.coords(scale=stretch), 9.0, 3.0, 0.55)
        wave = g.node("ShaderNodeTexWave", wave_type="RINGS", rings_direction=axis)
        g.link(vec, wave.inputs["Vector"])
        wave.inputs["Scale"].default_value = rings / 10.0
        wave.inputs["Distortion"].default_value = 2.0
        wave.inputs["Detail"].default_value = 2.0
        wave.inputs["Detail Scale"].default_value = 1.0
        g.link(g.math("MULTIPLY", warp, 4.0), wave.inputs["Phase Offset"])
        bands = g.math("POWER", wave.outputs["Fac"], 1.6)
        colour = g.mix(bands, colour, g.rgb(dark))
        pores = g.noise(g.coords(scale=stretch), 700.0, 2.0, 0.4)
        colour = g.mix(g.math("MULTIPLY", g.ramp(pores, 0.58, 0.72), 0.35), colour,
                       g.rgb(dark))
    if mottle > 0:
        m = g.noise(g.coords(), mottle_scale, 3.0, 0.55)
        light = g.math("ADD", g.math("MULTIPLY", g.math("SUBTRACT", m, 0.5), 2 * mottle), 1.0)
        colour = g.mix(1.0, colour, _gray(g, light), "MULTIPLY")
        gloss = g.math("ADD", gloss, g.math("MULTIPLY", g.math("SUBTRACT", m, 0.5), 0.5 * rough))
    if streak > 0:
        s = {"X": (1, 40, 40), "Y": (40, 1, 40), "Z": (40, 40, 1)}[streak_axis]
        n = g.noise(g.coords(scale=s), streak_scale / 40.0, 6.0, 0.7)
        light = g.math("ADD", g.math("MULTIPLY", g.math("SUBTRACT", n, 0.5), 2 * streak), 1.0)
        colour = g.mix(1.0, colour, _gray(g, light), "MULTIPLY")
        gloss = g.math("ADD", gloss, g.math("MULTIPLY", g.math("SUBTRACT", n, 0.5), 1.5 * streak))
        height = g.math("ADD", height, g.math("MULTIPLY", n, 0.0006 * streak))
    if stripes is not None:
        other, per_m = stripes
        wave = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="DIAGONAL")
        g.link(g.coords(), wave.inputs["Vector"])
        wave.inputs["Scale"].default_value = per_m / 10.0
        sq = g.math("GREATER_THAN", wave.outputs["Fac"], 0.5)
        colour = g.mix(sq, colour, g.rgb(other))
    if pattern is not None:
        kind, per_m, depth = pattern
        a = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="DIAGONAL")
        b = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="DIAGONAL")
        g.link(g.coords(), a.inputs["Vector"])
        g.link(g.coords(scale=(-1, 1, 1)), b.inputs["Vector"])
        for w in (a, b):
            w.inputs["Scale"].default_value = per_m / 10.0
            w.wave_profile = "TRI"
        groove = g.math("MULTIPLY", g.ramp(a.outputs["Fac"], 0.0, 0.25),
                        g.ramp(b.outputs["Fac"], 0.0, 0.25))
        dark = g.math("ADD", g.math("MULTIPLY", groove, depth), 1.0 - depth)
        colour = g.mix(1.0, colour, _gray(g, dark), "MULTIPLY")
        height = g.math("ADD", height, g.math("MULTIPLY", groove, 0.25 / per_m))
    if weave is not None:
        per_m, axis = weave
        wave = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction=axis)
        g.link(g.coords(), wave.inputs["Vector"])
        wave.inputs["Scale"].default_value = per_m * math.pi / 10.0
        wave.inputs["Distortion"].default_value = 1.2
        wave.inputs["Detail"].default_value = 1.0
        thread = g.ramp(wave.outputs["Fac"], 0.0, 0.7)
        colour = g.mix(1.0, colour, _gray(g, g.lerp(thread, 0.45, 1.05)), "MULTIPLY")
        height = g.math("ADD", height, g.math("MULTIPLY", thread, 0.3 / per_m))
    if wound is not None:
        per_m, axis, deep = wound
        wave = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction=axis, wave_profile="SAW")
        lean = {"X": (0, 0.16, 0.10), "Y": (0.13, 0, 0.10), "Z": (0.20, 0.10, 0)}[axis]
        g.link(g.coords(rot=lean), wave.inputs["Vector"])
        wave.inputs["Scale"].default_value = per_m * math.pi / 10.0
        wave.inputs["Distortion"].default_value = 0.5
        wave.inputs["Detail"].default_value = 1.0
        wave.inputs["Detail Scale"].default_value = 0.4
        lap = wave.outputs["Fac"]
        shade = g.math("MULTIPLY", g.lerp(g.ramp(lap, 0.0, 0.16), 0.30, 1.0),
                       g.lerp(g.ramp(lap, 0.80, 0.97), 1.0, 1.7))
        colour = g.mix(1.0, colour, _gray(g, shade), "MULTIPLY")
        height = g.math("ADD", height, g.math("MULTIPLY", lap, deep))
    if dents > 0:
        cells = g.node("ShaderNodeTexVoronoi", feature="SMOOTH_F1")
        g.link(g.coords(), cells.inputs["Vector"])
        cells.inputs["Scale"].default_value = 55.0
        height = g.math("ADD", height, g.math("MULTIPLY", cells.outputs["Distance"], dents))
    if cast > 0:
        height = g.math("ADD", height, g.math("MULTIPLY", g.noise(g.coords(), cast_scale, 2.0, 0.5),
                                              cast))
    if zone is not None:
        axis, z0, z1, zc = zone
        sep = g.node("ShaderNodeSeparateXYZ")
        g.link(g.coords(), sep.inputs[0])
        k = g.ramp(sep.outputs["XYZ".index(axis)], z0, z1)
        colour = g.mix(k, colour, g.rgb(zc))
    if rust is not None:
        of, share = rust
        blotch = g.math("ADD", g.math("MULTIPLY", g.noise(g.coords(), 14.0, 4.0, 0.6), 0.6),
                        g.math("MULTIPLY", g.noise(g.coords(), 90.0, 5.0, 0.65), 0.4))
        red = g.math("MULTIPLY", g.ramp(blotch, 0.66 - 0.22 * share, 0.80 - 0.22 * share), 0.85)
        fine = g.math("ADD", 0.6, g.math("MULTIPLY", g.noise(g.coords(), 500.0, 2.0, 0.5), 0.8))
        colour = g.mix(red, colour, g.mix(1.0, g.rgb(of), _gray(g, fine), "MULTIPLY"))
        gloss = g.lerp(red, gloss, 0.92)
        bare_metal = g.lerp(red, bare_metal, 0.0)
    if flake is not None:
        under, share = flake
        near = g.node("ShaderNodeBevel", samples=8)
        near.inputs["Radius"].default_value = 0.0085
        flat = g.node("ShaderNodeNewGeometry")
        dot = g.node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        g.link(near.outputs["Normal"], dot.inputs[0])
        g.link(flat.outputs["Normal"], dot.inputs[1])
        rim = g.ramp(g.math("SUBTRACT", 1.0, dot.outputs["Value"]), 0.005, 0.10)
        patch = g.math("ADD", g.math("MULTIPLY", g.noise(g.coords(), 30.0, 8.0, 0.68), 0.75),
                       g.math("MULTIPLY", g.noise(g.coords(), 7.0, 2.0, 0.5), 0.25))
        patch = g.math("ADD", patch, g.math("MULTIPLY", rim, 0.13))
        lo = 0.70 - 0.20 * share
        off = g.ramp(patch, lo, lo + 0.010)
        ring = g.math("MULTIPLY", g.ramp(patch, lo - 0.022, lo), 0.75)
        colour = g.mix(ring, colour, g.rgb((0.052, 0.026, 0.016)))
        shows = g.mix(g.ramp(g.noise(g.coords(), 120.0, 4.0, 0.6), 0.40, 0.72), g.rgb(under),
                      g.rgb(RUST_UNDER))
        colour = g.mix(off, colour, shows)
        if bare is not None:
            gloss = g.lerp(off, gloss, bare[0] + 0.15)
            bare_metal = g.lerp(off, bare_metal, bare[1] * 0.7)
        height = g.math("SUBTRACT", height, g.math("MULTIPLY", off, skin))
    if wear is not None and wear_amount > 0:
        bev = g.node("ShaderNodeBevel", samples=8)
        bev.inputs["Radius"].default_value = wear_width
        geo = g.node("ShaderNodeNewGeometry")
        dot = g.node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        g.link(bev.outputs["Normal"], dot.inputs[0])
        g.link(geo.outputs["Normal"], dot.inputs[1])
        edge = g.ramp(g.math("SUBTRACT", 1.0, dot.outputs["Value"]), 0.02, 0.12)
        chips = g.noise(g.coords(), chip_scale, 6.0, 0.65)
        reach = g.ramp(chips, 0.62 - 0.3 * wear_amount, 0.68 - 0.3 * wear_amount)
        rub = g.math("MULTIPLY", edge, g.math("ADD", reach, 0.25 * wear_amount), clamp=True)
        scuff = g.noise(g.coords(), chip_scale * 2.5, 4.0, 0.6)
        speck = g.math("MULTIPLY", g.ramp(scuff, 0.74 - 0.08 * wear_amount, 0.80), 0.7 * wear_amount)
        worn = g.math("MAXIMUM", rub, speck, clamp=True)
        if scratch > 0:
            for i, way in enumerate(((0.5, 0.9, 0.0), (-0.7, 0.35, 0.4), (0.2, -0.5, 1.0))):
                line = g.noise(g.coords(scale=(210, 14, 210), rot=way), 1.0, 1.0, 0.4)
                there = g.noise(g.coords(rot=(i, 2.0 * i, 0.0)), 30.0, 2.0, 0.5)
                cut = g.math("MULTIPLY",
                             g.ramp(g.math("ABSOLUTE", g.math("SUBTRACT", line, 0.5)), 0.010, 0.002),
                             g.ramp(there, 0.66 - 0.16 * scratch, 0.74 - 0.16 * scratch))
                worn = g.math("MAXIMUM", worn, g.math("MULTIPLY", cut, 0.8), clamp=True)
        colour = g.mix(worn, colour, g.rgb(wear))
        if bare is not None:
            gloss = g.lerp(worn, gloss, bare[0])
            bare_metal = g.lerp(worn, bare_metal, bare[1])
        height = g.math("SUBTRACT", height, g.math("MULTIPLY", worn, skin))
    if grime > 0:
        deep = g.node("ShaderNodeAmbientOcclusion", samples=8, only_local=True)
        deep.inputs["Distance"].default_value = 0.035
        soot = g.math("ADD", g.math("MULTIPLY", g.math("SUBTRACT", 1.0, deep.outputs["AO"]), 0.9),
                      g.math("MULTIPLY", g.ramp(g.noise(g.coords(), 11.0, 5.0, 0.62), 0.44, 0.72), 0.55),
                      clamp=True)
        soot = g.math("MULTIPLY", soot, grime)
        colour = g.mix(soot, colour, g.rgb((0.014, 0.012, 0.011)))
        gloss = g.lerp(soot, gloss, 0.85)
        bare_metal = g.math("MULTIPLY", bare_metal, g.math("SUBTRACT", 1.0, soot))
    if cavity > 0:
        ao = g.node("ShaderNodeAmbientOcclusion", samples=12, only_local=True)
        ao.inputs["Distance"].default_value = 0.012
        dirt = g.math("ADD", g.math("MULTIPLY", ao.outputs["AO"], cavity), 1.0 - cavity)
        colour = g.mix(1.0, colour, _gray(g, dirt), "MULTIPLY")
        # The dirt that darkens a crease is matt.
        gloss = g.math("ADD", gloss,
                       g.math("MULTIPLY", g.math("SUBTRACT", 1.0, ao.outputs["AO"]), 0.25 * cavity))
    emit = g.node("ShaderNodeEmission")
    g.link(colour, emit.inputs["Color"])
    glow_emit = g.node("ShaderNodeEmission")
    glow_emit.inputs["Color"].default_value = (*(c * float(glow) for c in base), 1)
    if threads is not None:
        # The thin line where a noise crosses its middle wanders and forks; a second, finer one
        # crosses it, and a soft halo lies round both.
        light = g.val(0.0)
        for scale, width, share in ((threads[1], 0.022, 1.0), (threads[1] * 2.3, 0.030, 0.55),
                                    (threads[1], 0.16, 0.30)):
            off = g.math("ABSOLUTE", g.math("SUBTRACT", g.noise(g.coords(), scale, 3.0, 0.55), 0.5))
            near = g.math("MAXIMUM", g.math("SUBTRACT", 1.0, g.math("DIVIDE", off, width * threads[2])), 0.0)
            light = g.math("ADD", light, g.math("MULTIPLY", near, share))
        light = g.math("MINIMUM", light, 1.0)
        lit = g.mix(light, g.rgb(tuple(c * float(glow) for c in base)), g.rgb(threads[0]))
        g.link(lit, glow_emit.inputs["Color"])
        g.link(g.mix(light, colour, g.rgb(threads[0])), emit.inputs["Color"])
    out = g.node("ShaderNodeOutputMaterial")
    g.link(emit.outputs[0], out.inputs["Surface"])
    # How the light meets it: how open it lies to the light round it, its roughness and its metal,
    # red, green and blue (glTF's own order); its relief, on edges rounded finer than the mesh's.
    open_to = g.node("ShaderNodeAmbientOcclusion", samples=16, only_local=True)
    open_to.inputs["Distance"].default_value = 0.05
    meets = g.node("ShaderNodeCombineColor")
    g.link(open_to.outputs["AO"], meets.inputs[0])
    g.link(g.math("MINIMUM", g.math("MAXIMUM", gloss, 0.12), 1.0), meets.inputs[1])
    g.link(bare_metal, meets.inputs[2])
    meets_emit = g.node("ShaderNodeEmission")
    g.link(meets.outputs[0], meets_emit.inputs["Color"])
    round_off = g.node("ShaderNodeBevel", samples=16)
    round_off.inputs["Radius"].default_value = EDGE_ROUND
    bump = g.node("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 1.0
    bump.inputs["Distance"].default_value = 1.0
    g.link(height, bump.inputs["Height"])
    g.link(round_off.outputs["Normal"], bump.inputs["Normal"])
    relief = g.node("ShaderNodeBsdfDiffuse")
    g.link(bump.outputs["Normal"], relief.inputs["Normal"])
    target = g.node("ShaderNodeTexImage")
    target.name = "bake_target"
    mat["ge_colour"] = emit.name
    mat["ge_glow"] = glow_emit.name
    mat["ge_surface"] = meets_emit.name
    mat["ge_relief"] = relief.name
    mat["ge_glows"] = bool(glow)
    return mat


def _gray(g, v):
    n = g.node("ShaderNodeCombineColor")
    for i in range(3):
        g._in(n.inputs[i], v)
    return n.outputs[0]



# ── The hands and arms: one body for every weapon ──

GLOVE = None
SLEEVE = None
CUFF = None
SPLINT = None


def _hand_materials():
    global GLOVE, SLEEVE, CUFF, SPLINT
    if GLOVE is None:
        GLOVE = surface("glove", (0.075, 0.041, 0.022), mottle=0.30, mottle_scale=45, rough=0.66,
                        cast=0.00014, streak=0.10, streak_axis="Z", wear=(0.215, 0.135, 0.080),
                        wear_amount=0.55, wear_width=0.003, chip_scale=140, cavity=0.80)
        SLEEVE = surface("sleeve", (0.215, 0.175, 0.120), mottle=0.38, mottle_scale=22, rough=0.95,
                         weave=(330.0, "Y"), cavity=0.75)
        CUFF = surface("cuff", (0.040, 0.024, 0.015), mottle=0.25, rough=0.7,
                       wear=(0.17, 0.10, 0.06), wear_amount=0.4, cavity=0.7)
        SPLINT = surface("splint", (0.075, 0.072, 0.073), mottle=0.25, mottle_scale=40, rough=0.5,
                         metal=0.6, wear=(0.33, 0.315, 0.295), wear_amount=0.6, wear_width=0.003,
                         scratch=0.5, dents=0.0012, rust=((0.150, 0.050, 0.018), 0.4),
                         bare=(0.32, 1.0), cavity=0.7)
    return GLOVE, SLEEVE, CUFF


# The body's sizes, true metres: the same on every weapon (the arm's lengths and the shoulders come
# from the game, the `se_view` data set).
FINGER_R = (0.0100, 0.0102, 0.0096, 0.0085)  # index, middle, ring, little
FINGER_LEN = (0.085, 0.092, 0.087, 0.070)     # knuckle to tip
FINGER_AT = (0.028, 0.009, -0.010, -0.028)   # along the grip, index first
PALM_HALF = 0.040
PALM_THICK = 0.014
WRIST_R = (0.029, 0.022)
# How obliquely a grip crosses the palm, as the wrist's place along the grip from the knuckles (m;
# further is more oblique): a POWER grip (a handle, a pistol grip) crosses at about 70 deg to the
# forearm, a CRADLE (a fore-end or a pump lying along the palm) anywhere from about 30 to 60. The
# kit tries each and keeps the one whose arm is most natural.
WRIST_ALONG = {"power": (-0.024, -0.034, -0.046),
               "cradle": (-0.060, -0.075, -0.090, -0.105, -0.120, -0.135)}
UPPER_R = (0.050, 0.046, 0.043)  # the upper arm's radius at the shoulder, the middle, the elbow
FORE_R = (0.041, 0.036, 0.030)   # the forearm's at the elbow, the middle, the wrist
ARM_AWAY = 4.0  # the arm's segments are built this far off along X, out of the bake's shadows
DEFAULTS = {"scale": 0.5, "shoulders": {"r": [0.19, -0.24, -0.06], "l": [-0.19, -0.24, -0.06]},
            "upper_arm": 0.30, "forearm": 0.27}


class _Frame:
    """A grip's frame: `a` along it (toward the index's end), `e1` toward the knuckles' side, `e2`
    the way the fingers go first (round the front); a point at angle phi round the grip is
    cos(phi) e1 + sin(phi) e2, so the fingers wrap from phi 15 deg to past 180."""

    def __init__(self, centre, axis, knuckles):
        self.c = Vector(centre)
        self.a = Vector(axis).normalized()
        k = Vector(knuckles)
        self.e1 = (k - self.a * k.dot(self.a)).normalized()
        self.e2 = self.a.cross(self.e1).normalized()

    def at(self, phi_deg, radius, along):
        p = math.radians(phi_deg)
        return self.c + (self.e1 * math.cos(p) + self.e2 * math.sin(p)) * radius + self.a * along


def _sweep(bm, path, sides=8, up=None, cap_start=True, cap_end=True):
    """A tube through `path` [(point, r_across, r_through)], its sections turned by parallel
    transport from `up` (r_across lies along it), closed with a point at each end."""
    pts = [Vector(p[0]) for p in path]
    rows = []
    n_prev = None
    for i, (p, ra, rb) in enumerate(path):
        p = Vector(p)
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if n_prev is None:
            u = Vector(up) if up is not None else Vector((0, 0, 1))
            if abs(u.dot(t)) > 0.95:
                u = Vector((1, 0, 0))
            n = (u - t * u.dot(t)).normalized()
        else:
            n = (n_prev - t * n_prev.dot(t)).normalized()
        n_prev = n
        b = t.cross(n)
        row = []
        for k in range(sides):
            a = 2 * math.pi * k / sides
            row.append(bm.verts.new(p + n * (ra * math.cos(a)) + b * (rb * math.sin(a))))
        rows.append((row, p, t))
    for r in range(len(rows) - 1):
        for k in range(sides):
            n2 = (k + 1) % sides
            bm.faces.new((rows[r][0][k], rows[r][0][n2], rows[r + 1][0][n2], rows[r + 1][0][k]))
    for end, keep in ((0, cap_start), (-1, cap_end)):
        if not keep:
            continue
        row, p, t = rows[end]
        tip = bm.verts.new(p + t * (path[end][2] * 0.7) * (1 if end == -1 else -1))
        for k in range(sides):
            n2 = (k + 1) % sides
            bm.faces.new((row[k], row[n2], tip) if end == -1 else (row[n2], row[k], tip))


def _basis(y, x_hint, at):
    """The matrix whose +Y runs along `y`, its +X as near `x_hint` as it can be, at `at`."""
    y = Vector(y).normalized()
    z = Vector(x_hint).cross(y)
    if z.length < 1e-6:
        z = Vector((0, 0, 1)).cross(y)
    z.normalize()
    x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4()
    m.translation = Vector(at)
    return m


LIMITS = {"shoulder_elevation_max": 25, "shoulder_yaw_min": -45, "shoulder_yaw_max": 135,
          "elbow_flex_max": 145, "elbow_roll_min": -30, "elbow_roll_max": 100,
          "wrist_extension_max": 70, "wrist_flexion_max": 75, "wrist_radial_max": 20,
          "wrist_ulnar_max": 35, "forearm_twist_max": 95}


# The easy band of each joint (deg) and how dear straying from it is: the elbow pointing down and
# a little out, the wrist near straight, the forearm not wrung, the upper arm not raised.
COMFORT = (("elbow_roll", -10.0, 60.0, 1.0), ("wrist_extension", -20.0, 30.0, 1.5),
           ("wrist_radial", -15.0, 10.0, 2.0), ("forearm_twist", -50.0, 50.0, 1.0),
           ("shoulder_elevation", -90.0, 0.0, 1.0), ("shoulder_yaw", -20.0, 90.0, 0.5),
           ("elbow_flex", 10.0, 120.0, 0.5))


def _view(v):
    """A vector in Blender's frame (x right, y away, z up) in the view's (x right, y up, z away),
    the frame engine/viewmodel/arm.hpp measures in."""
    return Vector((v[0], v[2], v[1]))


def _arm_angles(s, e, w, distal, radial, right, up, fwd, side):
    """The arm's angles, degrees, as engine/viewmodel/arm.cpp's arm_angles (the authority the
    labs and tests hold every frame to): every vector in the view's frame."""
    def deg(r):
        return math.degrees(r)

    def clamp(x):
        return max(-1.0, min(1.0, x))

    out = side * right
    u = (e - s).normalized()
    f = (w - e).normalized()
    a = {"shoulder_elevation": deg(math.asin(clamp(u.dot(up))))}
    a["shoulder_yaw"] = deg(math.atan2(u.dot(out), u.dot(fwd))) if a["shoulder_elevation"] > -60 \
        else 0.0
    a["elbow_flex"] = deg(math.acos(clamp(u.dot(f))))
    bent = a["elbow_flex"] >= 10
    a["elbow_roll"] = 0.0
    if bent:
        line = (w - s).normalized()
        perp = (e - s) - line * (e - s).dot(line)
        perp.normalize()
        a["elbow_roll"] = deg(math.atan2(perp.dot(out), -perp.dot(up)))
    rad = (radial - f * radial.dot(f)).normalized()
    back = rad.cross(f) * side
    hand = distal.normalized()
    a["wrist_extension"] = deg(math.atan2(hand.dot(back), hand.dot(f)))
    a["wrist_radial"] = deg(math.atan2(hand.dot(rad), hand.dot(f)))
    a["forearm_twist"] = 0.0
    if bent:
        crease = (-u) - f * (-u).dot(f)
        crease.normalize()
        a["forearm_twist"] = deg(math.atan2(rad.dot(f.cross(crease)), rad.dot(crease)))
    return a


# How far inside the ranges `_spare_arm` brings a free hand's arm, degrees.
SPARE_DEG = 2.0


def _excess(a, lim):
    """Degrees outside the ranges, summed (arm.cpp's arm_excess)."""
    def over(v, lo, hi):
        return lo - v if v < lo else (v - hi if v > hi else 0.0)

    return (over(a["shoulder_elevation"], -90, lim["shoulder_elevation_max"]) +
            over(a["shoulder_yaw"], lim["shoulder_yaw_min"], lim["shoulder_yaw_max"]) +
            over(a["elbow_flex"], 0, lim["elbow_flex_max"]) +
            over(a["elbow_roll"], lim["elbow_roll_min"], lim["elbow_roll_max"]) +
            over(a["wrist_extension"], -lim["wrist_flexion_max"], lim["wrist_extension_max"]) +
            over(a["wrist_radial"], -lim["wrist_ulnar_max"], lim["wrist_radial_max"]) +
            over(a["forearm_twist"], -lim["forearm_twist_max"], lim["forearm_twist_max"]))


def _ik(s, w, l1, l2, judge, prev=None, steps=96):
    """The elbow between shoulder `s` and wrist `w` for arms of `l1` and `l2`: every place on
    its circle tried, `judge(elbow)` scoring each (lower is better), the place nearest `prev`
    (an angle on the circle) winning a near tie so a clip never jumps. Returns the elbow, its
    angle and how far the wrist is past the arm's reach (0: it reaches)."""
    d_vec = w - s
    d = d_vec.length
    u = d_vec / d
    dc = min(max(d, abs(l1 - l2) + 1e-4), l1 + l2 - 1e-4)
    a = (l1 * l1 - l2 * l2 + dc * dc) / (2 * dc)
    h = math.sqrt(max(l1 * l1 - a * a, 0.0))
    ref = Vector((0, 0, -1)) if abs(u.z) < 0.95 else Vector((1, 0, 0))
    p1 = (ref - u * ref.dot(u)).normalized()
    p2 = u.cross(p1)
    best = None
    for k in range(steps):
        t = 2 * math.pi * k / steps
        e = s + u * a + (p1 * math.cos(t) + p2 * math.sin(t)) * h
        cost = judge(e)
        if prev is not None:
            gap = abs((t - prev + math.pi) % (2 * math.pi) - math.pi)
            cost += 2.0 * gap
        if best is None or cost < best[0]:
            best = (cost, e, t)
    return best[1], best[2], max(0.0, d - (l1 + l2)), best[0]


def _hand_points(frame, grip_r, along):
    """The wrist and the knuckles' middle of the right hand on `frame`'s grip (what the hold
    search judges, and where `_hand_mesh` puts them)."""
    wrist = frame.at(-95, grip_r + 0.050, along)
    knuckles = (frame.at(15, grip_r + 0.012, FINGER_AT[0]) +
                frame.at(15, grip_r + 0.012, FINGER_AT[3])) / 2
    return wrist, knuckles


def _hand_mesh(kit, prefix, frame, grip_r, index_curl, along):
    """The glove's parts round `frame`'s grip (the right hand); returns the wrist and the
    knuckles' middle."""
    glove, _, _ = _hand_materials()

    def add(part, path, sides=8, up=None, caps=(True, True), mat=None):
        bm = bmesh.new()
        _sweep(bm, path, sides, up, caps[0], caps[1])
        kit._add(prefix + "_" + part, bm, mat or glove, 0.0)

    for i in range(4):
        r = FINGER_R[i]
        ring = grip_r + r * 0.95
        reach = FINGER_LEN[i] / ring * (index_curl if i == 0 else 1.0)
        path = []
        for k in range(7):
            u = k / 6
            bulge = 1.08 if k in (0, 3, 5) else 1.0
            taper = 1.0 - 0.18 * u
            path.append((frame.at(15 + math.degrees(reach) * u, ring, FINGER_AT[i]),
                         r * bulge * taper, r * 0.9 * bulge * taper))
        add("finger%d" % i, path, sides=6, up=frame.a)
    # The grip crosses the palm obliquely, as in any power grip: from the index's knuckle to the
    # heel of the hand on the little finger's side, about 70 deg to the forearm, so the wrist sits
    # toward the little finger's end of the grip, not straight behind it.
    wrist, knuckles = _hand_points(frame, grip_r, along)
    slab = [(frame.at(12, grip_r + 0.0105, 0.0), PALM_HALF, PALM_THICK),
            (frame.at(-35, grip_r + 0.0125, along * 0.25), PALM_HALF, PALM_THICK * 1.15),
            (frame.at(-72, grip_r + 0.0205, along * 0.6), PALM_HALF * 0.86,
             PALM_THICK * 1.4),
            (wrist, WRIST_R[0], WRIST_R[1])]
    add("palm", slab, sides=8, up=frame.a)
    # Iron over the knuckles, and a plate riveted to the glove's back behind them.
    add("knuckles", [(frame.at(17, grip_r + 0.0170, FINGER_AT[0] + 0.008), 0.0085, 0.0072),
                     (frame.at(16, grip_r + 0.0182, FINGER_AT[3] - 0.006), 0.0080, 0.0070)],
        sides=6, mat=SPLINT)
    add("back", [(frame.at(-4, grip_r + 0.0245, along * 0.08), PALM_HALF * 0.80, 0.0050),
                 (frame.at(-34, grip_r + 0.0275, along * 0.28), PALM_HALF * 0.72, 0.0056),
                 (frame.at(-58, grip_r + 0.0320, along * 0.50), PALM_HALF * 0.50, 0.0050)],
        sides=6, up=frame.a, mat=SPLINT)
    # The thumb grows out of the heel of the hand on the index's side, thick there, and lies round
    # the back of the grip as far as it reaches: a hand seen from behind (carrying a shell in a
    # reload) shows its root.
    thumb = []
    root = along * 0.6 + PALM_HALF * 0.86 * 0.62
    tip = min(FINGER_AT[0] + 0.012, root + 0.062)
    for k in range(8):
        u = k / 7
        e = u * u * (3 - 2 * u)
        r = 0.0118 * (1 - 0.22 * u) * (1 + 0.62 * (1 - u) ** 2.5)
        thumb.append((frame.at(-62 - 133 * u ** 1.15, grip_r + 0.012 + 0.014 * (1 - u) ** 2,
                               root + (tip - root) * e), r, r * 0.9))
    add("thumb", thumb, sides=6, up=frame.a)
    return wrist, knuckles


def _segment(kit, name, length, radii, away, end_cap, cuff=False):
    """An arm's segment along +Y from its joint (0 .. length), built `away` m off along X for the
    bake: the sleeve, rounded where the next joint turns, a glove's cuff at a wrist."""
    _, sleeve, cuff_mat = _hand_materials()
    r0, r1, r2 = radii
    rings = [(-0.012, away, 0, r0 * 0.92, r0 * 0.85), (0.0, away, 0, r0, r0 * 0.94),
             (length * 0.5, away, 0, r1, r1 * 0.94), (length - 0.01, away, 0, r2, r2 * 0.94)]
    if end_cap:
        rings += [(length + 0.012, away, 0, r2 * 0.9, r2 * 0.85),
                  (length + 0.026, away, 0, r2 * 0.55, r2 * 0.5)]
    kit.loft(name, rings, sleeve, sides=10)
    if cuff:
        kit.loft(name + "_cuff", [(length - 0.050, away, 0, r2 * 1.06, r2 * 1.0),
                                  (length - 0.004, away, 0, r2 * 1.12, r2 * 1.06),
                                  (length + 0.004, away, 0, r2 * 0.95, r2 * 0.9)],
                 cuff_mat, sides=10)
        # The bracer: a leather wrap, iron splints along the arm's back, two straps over them.
        at = lambda y: r0 + (r2 - r0) * y / length  # noqa: E731
        y0, y1 = length * 0.40, length - 0.040
        kit.loft(name + "_bracer", [(y0, away, 0, at(y0) * 1.07, at(y0) * 1.02),
                                    (y1, away, 0, at(y1) * 1.12, at(y1) * 1.06)], cuff_mat, sides=12)
        for i in range(5):
            a = math.radians(90 + (i - 2) * 38)
            ra, rb = at(y0) * 1.09, at(y1) * 1.14
            ca, sa = math.cos(a), math.sin(a)
            tilt = math.atan2(rb - ra, y1 - y0)
            kit.box("%s_splint%d" % (name, i), (0.0125, y1 - y0 - 0.014, 0.005),
                    (away + ca * (ra + rb) / 2, (y0 + y1) / 2, sa * (ra + rb) / 2 * 0.95), SPLINT,
                    bevel=0.0012, rot=(tilt * sa, math.pi / 2 - a, 0))
        for i, y in enumerate((y0 + 0.022, y1 - 0.022)):
            kit.loft("%s_strap%d" % (name, i), [(y - 0.007, away, 0, at(y) * 1.22, at(y) * 1.16),
                                                (y + 0.007, away, 0, at(y) * 1.22, at(y) * 1.16)],
                     cuff_mat, sides=12)


def _ease(keys, t, linear=False):
    """A group's (offset, turn, size) at `t` from its keys, smoothstepped between them (or straight,
    for a steady motion such as barrels turning)."""
    def of(k):
        return Vector(k[1]), Vector(k[2]), k[3] if len(k) > 3 else 1.0

    if t <= keys[0][0]:
        return of(keys[0])
    for k0, k1 in zip(keys, keys[1:]):
        if t <= k1[0]:
            u = (t - k0[0]) / (k1[0] - k0[0]) if k1[0] > k0[0] else 1.0
            e = u if linear else u * u * (3 - 2 * u)
            (d0, r0, s0), (d1, r1, s1) = of(k0), of(k1)
            return d0.lerp(d1, e), r0.lerp(r1, e), s0 + (s1 - s0) * e
    return of(keys[-1])


def _as_jpeg(img, quality):
    """The picture as a packed JPEG with every channel whole (jpeg_full.py): what the export writes."""
    import numpy as np

    import jpeg_full
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    rgb = np.rint(np.clip(px.reshape(h, w, 4)[::-1, :, :3], 0, 1) * 255).astype(np.uint8)
    name, space = img.name, img.colorspace_settings.name
    bpy.data.images.remove(img)
    data = jpeg_full.encode(rgb, quality)
    packed = bpy.data.images.new(name, w, h)
    packed.source = "FILE"
    packed.pack(data=data, data_len=len(data))
    packed.name = name
    packed.colorspace_settings.name = space
    print("weapon-kit: %s %d KiB" % (name, packed.packed_file.size // 1024))
    return packed


def _fcurves(action):
    """An action's F-curves: its layers' strips' channel bags (Blender 4.4 and later) or its
    own list."""
    if hasattr(action, "layers") and len(action.layers):
        out = []
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    out.extend(bag.fcurves)
        return out
    return list(action.fcurves)


# ── Parts ──


class Kit:
    def __init__(self, data=None, weapon=None):
        """`data` the `se_view` data set (None: the defaults, for a rig), `weapon` this model's
        name in it (its offset puts the shoulders)."""
        self.parts = []
        self.groups = {"body": {"pivot": (0, 0, 0), "parent": None}}
        self.current = "body"
        self.clips = []
        self.apart = []
        self.anchors = []
        self.arms = []
        self.uneven = 0.0  # how far a hand-made outline strays, m: every part but the hands'
        self.size = 1.0  # the weapon's parts (never the hands) scaled by this as they are added
        self.tex = (TEX_W, TEX_H)
        self.pad_px = 6
        self.grain_quality = 95  # the relief's and the surface's JPEG quality
        self.from_afar = False  # seen from every side and never in the hand (`finish_set`)
        self.least_px = 0  # the narrowest an island is packed (`finish_set`)
        # THE LIGHT BUILD (`lay`): the same parts made for the floor and other players' hands.
        self.light = False
        self.skipping = False
        self.shift = Vector((0, 0, 0))
        self.stance = 0.0  # deg the body stands turned, + the left shoulder forward (a long gun)
        self.view = data if data is not None else DEFAULTS
        offset = (0, 0, 0)
        if data is not None and weapon is not None:
            offset = data["weapons"][weapon]["offset"]
        scale = self.view["scale"]
        # The shoulders in this model's frame (Blender's: x right, y away, z up), true metres:
        # where the view has them, less where the view holds this weapon's origin.
        self.shoulders = {}
        for side, v in self.view["shoulders"].items():
            self.shoulders[side] = Vector((v[0] - offset[0] / scale, v[2] - offset[2] / scale,
                                           v[1] - offset[1] / scale))

    @contextlib.contextmanager
    def lay(self, name, shift):
        """The light build of one model among several in one file: every part added inside belongs
        to the node `name` (a moving part's own group is no node here), made `shift` off, its
        rounds coarser, its small bevels sharp edges instead, its `detail` left out."""
        with self.group(name, pivot=shift, parent=None):
            self.light, self.shift = True, Vector(shift)
            try:
                yield
            finally:
                self.light, self.shift = False, Vector((0, 0, 0))

    @contextlib.contextmanager
    def detail(self):
        """Parts too small to be seen from across a room: the light build leaves them out."""
        before = self.skipping
        self.skipping = self.light
        try:
            yield
        finally:
            self.skipping = before

    @contextlib.contextmanager
    def group(self, name, pivot=(0, 0, 0), parent="body"):
        """Parts added inside are the moving part `name`, turned about `pivot`, a child of
        `parent`. The body's own pivot is set with `kit.groups["body"]["pivot"] = ...`."""
        if self.light:
            yield
            return
        if name not in self.groups:
            self.groups[name] = {"pivot": tuple(pivot), "parent": parent}
        before = self.current
        self.current = name
        try:
            yield
        finally:
            self.current = before

    def anchor(self, name, pivot, parent="body"):
        """A moving place with nothing drawn on it, a child of `parent`: what a hand holds when it
        lets go of the weapon and comes back (a reload)."""
        self.groups[name] = {"pivot": tuple(pivot), "parent": parent}
        self.anchors.append(name)

    def clip(self, name, keys, ease="smooth"):
        """A clip: {group: [(t_s, (dx, dy, dz), (rx, ry, rz)[, size]), ...]}, each group's offset
        from rest (m), its turn (rad, Euler XYZ about its pivot) and its size (1 as built; a part
        out of sight is kept small) at each time, smoothstepped between keys, or `ease="linear"`
        for a steady motion (barrels spinning shot after shot)."""
        self.clips.append((name, keys, ease))

    def carried(self, *groups):
        """`groups` leave their place in a clip and are seen in the open: baked each by itself."""
        self.apart += [g for g in groups if g not in self.apart]

    # Every part goes through here: its material, its bevel, smooth shading with hardened normals.
    def _add(self, name, bm, mat, bevel, segments=2, angle=35.0):
        if self.skipping:
            bm.free()
            return None
        if self.light:
            segments = 1
            if bevel < LIGHT_BEVEL:
                bevel = 0.0
        if self.uneven > 0 and not self.current.startswith("hand_"):
            for v in bm.verts:
                v.co += noise.noise_vector(v.co * 23.0) * self.uneven
        if self.size != 1.0 and not self.current.startswith("hand_"):
            bmesh.ops.scale(bm, vec=(self.size,) * 3, verts=bm.verts)
            bevel *= self.size
        if self.light:
            bmesh.ops.translate(bm, vec=self.shift, verts=bm.verts)
        me = bpy.data.meshes.new(name)
        if not self.light or not any(e.is_boundary for e in bm.edges):  # a lone slot faces out already
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if bevel == 0:
            for e in bm.edges:
                e.smooth = len(e.link_faces) == 2 and e.calc_face_angle(0.0) < math.radians(angle)
        bm.to_mesh(me)
        bm.free()
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        me.materials.append(mat)
        for p in me.polygons:
            p.use_smooth = True
        if bevel > 0:
            mod = obj.modifiers.new("bevel", "BEVEL")
            mod.width = bevel
            mod.segments = segments
            mod.limit_method = "ANGLE"
            mod.angle_limit = math.radians(angle)
            mod.harden_normals = True
            mod.profile = 0.6
            mod.miter_outer = "MITER_ARC"
            mod.use_clamp_overlap = True
        else:
            mod = obj.modifiers.new("normals", "WEIGHTED_NORMAL")
            mod.keep_sharp = True
            mod.weight = 50
        obj["ge_group"] = self.current
        self.parts.append(obj)
        return obj

    def _sides(self, sides):
        """How many sides a round part is made with: about half in the light build."""
        return sides if not self.light else max(6, min(8, sides // 2))

    @staticmethod
    def _place(bm, loc=(0, 0, 0), rot=(0, 0, 0)):
        m = (Matrix.Translation(Vector(loc)) @ Matrix.Rotation(rot[2], 4, "Z") @
             Matrix.Rotation(rot[1], 4, "Y") @ Matrix.Rotation(rot[0], 4, "X"))
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)

    def box(self, name, size, loc, mat, bevel=0.0015, rot=(0, 0, 0), taper=None):
        """A box of `size` (x, y, z) round `loc`. `taper` (sx, sz): the +Y end's x and z scaled."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            v.co.x *= size[0]
            v.co.y *= size[1]
            v.co.z *= size[2]
            if taper and v.co.y > 0:
                v.co.x *= taper[0]
                v.co.z *= taper[1]
        self._place(bm, loc, rot)
        if self.light and bevel == 0 and size[0] <= 0.005 and abs(loc[0]) > 0.01:
            # A slot or a lamp on a side: only its outer face is ever seen.
            bm.normal_update()
            out = math.copysign(1.0, loc[0])
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.normal.x * out < 0.9],
                             context="FACES")
        return self._add(name, bm, mat, bevel)

    def lathe(self, name, profile, loc, mat, axis="Y", sides=32, bevel=0.0008, rot=None,
              closed=True):
        """`profile` [(radius, along)...] turned round `axis` through `loc`: a closed profile
        (the outside forward, the bore back) makes a solid with a hole; radius 0 sits on the axis.
        """
        sides = self._sides(sides)
        bm = bmesh.new()
        verts = [bm.verts.new((r, a, 0.0)) for r, a in profile]
        edges = [bm.edges.new((verts[i], verts[i + 1])) for i in range(len(verts) - 1)]
        if closed and len(verts) > 2:
            edges.append(bm.edges.new((verts[-1], verts[0])))
        bmesh.ops.spin(bm, geom=verts + edges, cent=(0, 0, 0), axis=(0, 1, 0),
                       angle=2 * math.pi, steps=sides, use_merge=True)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        turn = {"Y": (0, 0, 0), "X": (0, 0, -math.pi / 2), "Z": (math.pi / 2, 0, 0)}[axis]
        self._place(bm, loc, rot if rot is not None else turn)
        return self._add(name, bm, mat, bevel, angle=50.0 if self.light else 40.0)

    def tube(self, name, r_out, r_in, length, loc, mat, axis="Y", sides=32, bevel=0.0008,
             rot=None):
        """A hollow cylinder of `length` centred on `loc` along `axis`."""
        h = length / 2
        prof = [(r_in, -h), (r_out, -h), (r_out, h), (r_in, h)] if r_in > 0 else \
            [(0, -h), (r_out, -h), (r_out, h), (0, h)]
        return self.lathe(name, prof, loc, mat, axis, sides, bevel, rot)

    def cyl(self, name, r, length, loc, mat, axis="Y", sides=24, bevel=0.0008, rot=None):
        return self.tube(name, r, 0, length, loc, mat, axis, sides, bevel, rot)

    def prism(self, name, profile, width, mat, x=0.0, bevel=0.0015, loc=(0, 0, 0), width_at=None):
        """A side profile [(y, z)...] (counter-clockwise seen from +X) pushed `width` across X,
        centred on `x`. `width_at(y, z)`, when given, is the width at each profile point instead
        (a blade thinning to its edge)."""
        bm = bmesh.new()
        verts = [bm.verts.new((x - width / 2, p[0], p[1])) for p in profile]
        face = bm.faces.new(verts)
        ext = bmesh.ops.extrude_face_region(bm, geom=[face])
        moved = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
        bmesh.ops.translate(bm, vec=(width, 0, 0), verts=moved)
        if width_at is not None:
            for v in bm.verts:
                half = width_at(v.co.y, v.co.z) / 2
                v.co.x = x + (half if v.co.x > x else -half)
        bmesh.ops.triangulate(bm, faces=bm.faces, quad_method="BEAUTY", ngon_method="BEAUTY")
        bmesh.ops.join_triangles(bm, faces=bm.faces, angle_face_threshold=0.01,
                                 angle_shape_threshold=3.0)
        self._place(bm, loc)
        return self._add(name, bm, mat, bevel)

    def loft(self, name, rings, mat, sides=24, power=2.0, caps=True, bevel=0.0, rot=None):
        """Sections along Y, each (y, cx, cz, rx, rz): a superellipse of exponent `power` (2 an
        ellipse, higher squarer) across X and Z centred on (cx, cz). A ring may add its own power
        as a sixth value."""
        sides = self._sides(sides)
        bm = bmesh.new()
        rows = []
        for ring in rings:
            y, cx, cz, rx, rz = ring[:5]
            pw = ring[5] if len(ring) > 5 else power
            row = []
            for k in range(sides):
                a = 2 * math.pi * k / sides
                c, s = math.cos(a), math.sin(a)
                ex = 2.0 / pw
                px = cx + rx * math.copysign(abs(c) ** ex, c)
                pz = cz + rz * math.copysign(abs(s) ** ex, s)
                row.append(bm.verts.new((px, y, pz)))
            rows.append(row)
        for r in range(len(rows) - 1):
            for k in range(sides):
                n = (k + 1) % sides
                bm.faces.new((rows[r][k], rows[r][n], rows[r + 1][n], rows[r + 1][k]))
        if caps:
            bm.faces.new(rows[0])
            bm.faces.new(list(reversed(rows[-1])))
        if rot is not None:
            self._place(bm, (0, 0, 0), rot)
        return self._add(name, bm, mat, bevel)

    def cable(self, name, points, r, mat, sides=10):
        """A round cable (a hose, a wire bundle, a prong) swept through `points`, closed at its
        ends."""
        bm = bmesh.new()
        _sweep(bm, [(Vector(p), r, r) for p in points], self._sides(sides))
        return self._add(name, bm, mat, 0.0)

    def screw(self, name, loc, mat, r=0.0025, axis="X", depth=0.0015):
        """A slotted screw head standing out of a face along `axis` (sign in front: "-X")."""
        sign = -1 if axis.startswith("-") else 1
        ax = axis[-1]
        prof = [(0, 0), (r, 0), (r, depth * 0.5), (r * 0.8, depth), (0, depth)]
        prof = [(p[0], p[1] * sign) for p in prof]
        turn = {"Y": (0, 0, 0), "X": (0, 0, -math.pi / 2), "Z": (math.pi / 2, 0, 0)}[ax]
        return self.lathe(name, prof, loc, mat, ax, 12, 0.0, turn, closed=True)

    def hand(self, side, centre, axis, knuckles, grip_r, index_curl=1.0, holds="body",
             pole=None, turn_range=60, grip="power"):
        """The body's `side` ("r" or "l") hand holding a grip of radius `grip_r` whose axis runs
        through `centre` along `axis` (toward the index's end), the knuckles toward `knuckles` (a
        direction off the axis); the fingers wrap round the front from there and the thumb round
        the back. The hand then settles on the grip: turned about its axis, within `turn_range`
        degrees of `knuckles`, and for its kind of `grip` crossing the palm more or less obliquely
        ("power": a handle, a pistol grip; "cradle": a fore-end or a pump lying along the palm), to
        where its arm is most natural; `finish` settles and builds it and reports the hold. Its arm
        runs from the shoulder, its elbow leaning toward `pole` (default out to its side and down),
        in the weapon's held frame (after `finish`'s turn). It rides the part it
        `holds`. The left hand is the right one built at the mirror place and mirrored, so the two
        are the same hand."""
        mirror = side == "l"
        away = ARM_AWAY * (2 if mirror else 1)
        with self.group("hand_%s_upper" % side, parent=None):
            _segment(self, "hand_%s_upper" % side, self.view["upper_arm"], UPPER_R, away, True)
        with self.group("hand_%s_fore" % side, parent=None):
            _segment(self, "hand_%s_fore" % side, self.view["forearm"], FORE_R, away + 0.5,
                     False, cuff=True)
        if pole is None:
            pole = (-1.0 if mirror else 1.0, -0.2, -1.0)
        self.arms.append({"side": side, "holds": holds, "centre": Vector(centre),
                          "axis": Vector(axis).normalized(), "knuckles": Vector(knuckles),
                          "grip_r": grip_r, "index_curl": index_curl, "grip": grip,
                          "pole": Vector(pole), "pole_m": Vector(pole).normalized(),
                          "turn_range": int(turn_range),
                          "away": {"upper": away, "fore": away + 0.5}})

    def _frame_of(self, arm, turn_deg):
        """The right hand's grip frame for `arm` turned `turn_deg` about its axis: at the mirror
        place for a left hand (built as the right one there, then mirrored)."""
        flip = (lambda v: Vector((-v[0], v[1], v[2]))) if arm["side"] == "l" else Vector
        k = Matrix.Rotation(math.radians(turn_deg), 3, arm["axis"]) @ arm["knuckles"]
        return _Frame(flip(arm["centre"]), flip(arm["axis"]), flip(k)), flip

    def _settle_hands(self, m):
        """Each hand settled on its grip, then built: every turn about the grip's axis within its
        range and every obliquity its kind of grip allows tried, judged by its arm at rest from
        its shoulder (`_solve`), the most natural kept. `m` takes the built frame to the held."""
        for arm in self.arms:
            best = None
            for along in WRIST_ALONG[arm["grip"]]:
                for turn in range(-arm["turn_range"], arm["turn_range"] + 1, 3):
                    frame, flip = self._frame_of(arm, turn)
                    w, k = _hand_points(frame, arm["grip_r"], along)
                    w, k = flip(w), flip(k)
                    h = _basis(m @ k - m @ w, m.to_3x3() @ arm["axis"], m @ w)
                    cost = self._solve(arm, h, self.torso_rest)["cost"]
                    if best is None or cost < best[0] - 1e-9:
                        best = (cost, along, turn)
            _, along, turn = best
            arm["turned"], arm["along"] = turn, along
            frame, flip = self._frame_of(arm, turn)
            first = len(self.parts)
            with self.group("hand_" + arm["side"], parent=None):
                w, k = _hand_mesh(self, "hand_" + arm["side"], frame, arm["grip_r"],
                                  arm["index_curl"], along)
            if arm["side"] == "l":
                for o in self.parts[first:]:
                    bm = bmesh.new()
                    bm.from_mesh(o.data)
                    bmesh.ops.scale(bm, vec=(-1, 1, 1), verts=bm.verts)
                    bmesh.ops.reverse_faces(bm, faces=bm.faces)
                    bm.to_mesh(o.data)
                    bm.free()
            arm["wrist"], arm["mid"] = flip(w), flip(k)

    def _body(self, m):
        """The torso at rest (its stance about the shoulders' middle) and the shoulders with it,
        in the held frame."""
        shoulders = list(self.shoulders.values())
        mid = sum(shoulders, Vector((0, 0, 0))) / len(shoulders)
        stance = Matrix.Rotation(-math.radians(self.stance), 4, "Z")
        for side in self.shoulders:
            self.shoulders[side] = mid + stance.to_3x3() @ (self.shoulders[side] - mid)
        self.torso_rest = Matrix.Translation(mid) @ stance

    def mirror_x(self, obj, name):
        """A copy of `obj` mirrored across X = 0 (the other side's part)."""
        me = obj.data.copy()
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.scale(bm, vec=(-1, 1, 1), verts=bm.verts)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        for m in obj.modifiers:
            nm = o.modifiers.new(m.name, m.type)
            for attr in ("width", "segments", "limit_method", "angle_limit", "harden_normals",
                         "profile", "miter_outer", "use_clamp_overlap", "keep_sharp", "weight"):
                if hasattr(m, attr):
                    setattr(nm, attr, getattr(m, attr))
        o["ge_group"] = obj.get("ge_group", "body")
        self.parts.append(o)
        return o

    # ── The end: one mesh, one texture, one file ──

    def finish(self, name, out, turn=None):
        """Joins the parts into one mesh named `name`, unwraps and bakes it, splits it into its
        nodes, poses the arms, keys the clips and writes `out`. `turn` (a Matrix) turns the whole
        weapon about the origin after the bake (the texture stays where the parts were): how it
        is held. The grip hand's hold (the right hand's grip, else the origin) becomes the
        origin."""
        m = turn.copy() if turn is not None else Matrix.Identity(4)
        grip = [a for a in self.arms if a["side"] == "r"]
        hold = m @ grip[0]["centre"] if grip else Vector((0, 0, 0))
        m = Matrix.Translation(-hold) @ m
        self._body(m)
        self._settle_hands(m)
        obj = self._join(name)
        tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        verts = len(obj.data.vertices)
        self._unwrap(obj)
        self._stand_apart(obj, 1)
        pictures = self._bake(obj)
        self._stand_apart(obj, -1)
        self._final_material(obj, name, pictures)
        nodes = self._split(obj, name)
        self._rest(nodes, name, m)
        self._animate(nodes)
        print("weapon-kit: %s: %d triangles, %d vertices, %d nodes, %d clips" %
              (name, tris, verts, len(nodes), len(self.clips)))
        ge_asset.export(out, textures=True, animations=bool(self.clips))

    def _stand_apart(self, obj, way):
        """The groups in `apart` moved off along X, each by itself (`way` 1), or back (-1): what a
        clip takes away from its place must not wear the shade of what it lay against."""
        me = obj.data
        for i, g in enumerate(self.apart):
            if g not in self.order:
                continue
            gi = self.order.index(g)
            group = me.attributes["ge_group"].data
            moved = {v for p in me.polygons if group[p.index].value == gi for v in p.vertices}
            for v in moved:
                me.vertices[v].co.x += way * ARM_AWAY * (3 + i)

    def finish_set(self, name, out, tex):
        """Every model laid with `lay` into one file: a node each at its own origin, one picture of
        `tex` texels for them all."""
        # A trim thinner than a texel would miss every one and take its neighbours' colours.
        self.tex, self.pad_px, self.least_px = tex, 4, 3
        self.grain_quality = 88  # seen from further off than a weapon in the hand
        self.from_afar = True
        obj = self._join(name)
        self._unwrap(obj)
        self._final_material(obj, name, self._bake(obj))
        nodes = self._split(obj, name)
        bpy.data.objects.remove(nodes.pop("body"))
        for g, o in sorted(nodes.items()):
            o.name = o.data.name = g
            o.data.transform(Matrix.Translation(-Vector(self.groups[g]["pivot"])))
            print("weapon-kit: %s: %d triangles" %
                  (g, sum(len(p.vertices) - 2 for p in o.data.polygons)))
        ge_asset.export(out, textures=True, animations=False)

    def _split(self, obj, name):
        """Each group's faces split off into an object of its own (the body keeps the rest)."""
        nodes = {"body": obj}
        for gi, g in enumerate(self.order):
            if g == "body":
                continue
            bpy.ops.object.mode_set(mode="OBJECT")
            vals = [0] * len(obj.data.polygons)
            obj.data.attributes["ge_group"].data.foreach_get("value", vals)
            if gi not in vals:
                continue
            # Only this group's faces, vertices and edges selected (the unwrap left all selected).
            me = obj.data
            me.vertices.foreach_set("select", [False] * len(me.vertices))
            me.edges.foreach_set("select", [False] * len(me.edges))
            for p, v in zip(me.polygons, vals):
                p.select = v == gi
                if p.select:
                    for i in p.vertices:
                        me.vertices[i].select = True
            for e in me.edges:
                e.select = me.vertices[e.vertices[0]].select and me.vertices[e.vertices[1]].select
            bpy.context.view_layer.objects.active = obj
            for o in bpy.context.scene.objects:
                o.select_set(o == obj)
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_mode(type="FACE")
            bpy.ops.mesh.separate(type="SELECTED")
            bpy.ops.object.mode_set(mode="OBJECT")
            part = [o for o in bpy.context.selected_objects if o != obj][0]
            part.name = name + "." + g
            part.data.name = part.name
            nodes[g] = part
        for o in nodes.values():
            if "ge_group" in o.data.attributes:
                o.data.attributes.remove(o.data.attributes["ge_group"])
        return nodes

    def _rest(self, nodes, name, m):
        """Every node's rest: the weapon's parts turned by `m` with their origins at their pivots;
        a torso at the shoulders; each arm posed between its shoulder and its hand. Records the
        world matrices and how each hand sits on what it holds, for `_animate`."""
        self.world = {}
        self.parent = {}
        for g, o in nodes.items():
            if g.startswith("hand_") and ("_upper" in g or "_fore" in g):
                continue
            o.data.transform(m)
            if g.startswith("hand_"):
                continue
            pivot = self.groups[g]["pivot"]
            if isinstance(pivot, str):  # "shoulder_r": the shoulder, in the held frame already
                pv = self.shoulders[pivot[-1]].copy()
            else:
                pv = m @ Vector(pivot)
            o.data.transform(Matrix.Translation(-pv))
            self.world[g] = Matrix.Translation(pv)
            self.parent[g] = self.groups[g]["parent"]
        for g in self.anchors:
            nodes[g] = bpy.data.objects.new(name + "." + g, None)
            bpy.context.scene.collection.objects.link(nodes[g])
            self.world[g] = Matrix.Translation(m @ Vector(self.groups[g]["pivot"]))
            self.parent[g] = self.groups[g]["parent"]
        torso = bpy.data.objects.new(name + ".torso", None)
        bpy.context.scene.collection.objects.link(torso)
        nodes["torso"] = torso
        self.world["torso"] = self.torso_rest
        self.parent["torso"] = None
        self.hold = {}
        for arm in self.arms:
            s = arm["side"]
            hand = "hand_" + s
            w = m @ arm["wrist"]
            k = m @ arm["mid"]
            a = (m.to_3x3() @ arm["axis"]).normalized()
            h = _basis(k - w, a, w)
            nodes[hand].data.transform(h.inverted())
            for seg in ("upper", "fore"):
                nodes["%s_%s" % (hand, seg)].data.transform(
                    Matrix.Translation((-arm["away"][seg], 0, 0)))
            self.hold[s] = self.world[arm["holds"]].inverted() @ h
            self.parent[hand + "_upper"] = "torso"
            self.parent[hand + "_fore"] = hand + "_upper"
            self.parent[hand] = hand + "_fore"
        worlds = self._pose(self.world)
        for arm in self.arms:
            a = arm["last"]
            print("weapon-kit: the %s hand settled %+d deg round its grip, the wrist %.3f along it; "
                  "the arm at rest: elbow %.0f deg bent pointing %.0f (0 down, 90 out), wrist %.0f "
                  "back %.0f thumbward, twist %.0f, shoulder up %.0f swing %.0f%s" %
                  (arm["side"], arm["turned"], arm["along"], a["elbow_flex"], a["elbow_roll"], a["wrist_extension"],
                   a["wrist_radial"], a["forearm_twist"], a["shoulder_elevation"],
                   a["shoulder_yaw"], "" if "over" not in arm else
                   "  OUT OF RANGE by %.0f" % arm["over"]))
        for g, o in nodes.items():
            o.rotation_mode = "QUATERNION"
            p = self.parent[g]
            if p is not None:
                o.parent = nodes[p]
            o.matrix_parent_inverse = Matrix.Identity(4)
            o.matrix_basis = (worlds[p].inverted() @ worlds[g]) if p is not None else worlds[g]
        self.rest_world = worlds

    def _solve(self, arm, h, torso, prev=None):
        """Arm `arm`'s elbow for the hand at `h` with the body at `torso` (its world): the place on
        the elbow's circle inside the arm's ranges (viewmodel/arm.hpp) with the most natural arm,
        near `prev` (the last frame's angle). Returns the shoulder, the elbow, its angle, how far
        past its reach, the angles and the score."""
        s = arm["side"]
        torso0 = self.torso_rest
        sh = torso @ torso0.inverted() @ self.shoulders[s]
        w = h.translation
        l1, l2 = self.view["upper_arm"], self.view["forearm"]
        turn = torso.to_3x3()  # the body's own axes: its stance and its motion
        right, up, fwd = (_view(turn @ Vector(v)) for v in ((1, 0, 0), (0, 0, 1), (0, 1, 0)))
        distal = _view(h.to_3x3() @ Vector((0, 1, 0)))
        radial = _view(h.to_3x3() @ Vector((1, 0, 0)))
        side = 1.0 if s == "r" else -1.0
        lim = self.view.get("limits", LIMITS)
        pole = (torso.to_3x3() @ torso0.to_3x3().inverted() @ arm["pole_m"]).normalized()

        def angles(e):
            return _arm_angles(_view(sh), _view(e), _view(w), distal, radial, right, up, fwd, side)

        def judge(e):
            ang = angles(e)
            lean = (e - sh).normalized().dot(pole)
            # Inside the ranges first; then comfort: each joint free inside its easy band and
            # dearer the further it strays toward its limit, so no one joint is run to its end to
            # spare another.
            cost = 50.0 * _excess(ang, lim) - 4.0 * lean
            for key, lo, hi, weight in COMFORT:
                d = max(0.0, lo - ang[key], ang[key] - hi)
                cost += weight * (d * 0.1) ** 2
            return cost

        e, theta, short, cost = _ik(sh, w, l1, l2, judge, prev)
        return {"sh": sh, "e": e, "theta": theta, "short": short, "ang": angles(e),
                "cost": cost + 200.0 * short, "pole": pole, "lim": lim}

    def _pose(self, world):
        """The arms' worlds added to `world` (the weapon's and the torso's): each hand on what it
        holds, its elbow by IK from its shoulder."""
        out = dict(world)
        for arm in self.arms:
            s = arm["side"]
            hand = "hand_" + s
            h = out[arm["holds"]] @ self.hold[s]
            r = self._solve(arm, h, out["torso"], arm.get("theta"))
            arm["theta"] = r["theta"]
            if r["short"] > 0.003:
                arm["short"] = max(arm.get("short", 0.0), r["short"])
            ang = r["ang"]
            arm["bend"] = max(arm.get("bend", 0.0), abs(ang["wrist_extension"]),
                              abs(ang["wrist_radial"]))
            over = _excess(ang, r["lim"])
            if over > 0.5:
                arm["over"] = max(arm.get("over", 0.0), over)
            arm["last"] = ang
            sh, e, w = r["sh"], r["e"], h.translation
            hand_x = h.to_3x3() @ Vector((1, 0, 0))
            out[hand + "_upper"] = _basis(e - sh, r["pole"].cross(e - sh), sh)
            out[hand + "_fore"] = _basis(w - e, hand_x, e)
            out[hand] = h
        return out

    def _spare_arm(self, arm, worlds):
        """A free hand's own turn through a clip (it holds a moving place, `anchor`): wherever its
        path takes the arm out of its ranges the hand is turned a little about its hold until it is
        back inside, the turns smoothed over the frames round them, so it moves as an arm would."""
        s, held = arm["side"], arm["holds"]
        n = len(worlds)
        lim = {k: v + (SPARE_DEG if k.endswith("_min") else -SPARE_DEG)
               for k, v in self.view.get("limits", LIMITS).items()}
        turns = [Vector((0, 0, 0)) for _ in range(n)]

        def solve(f, turn, theta):
            h = (worlds[f][held] @ self.hold[s] @
                 Euler(turn, "XYZ").to_matrix().to_4x4())
            r = self._solve(arm, h, worlds[f]["torso"], theta)
            return _excess(r["ang"], lim), r["theta"]

        for _ in range(12):
            theta, clean = arm.get("theta"), True
            for f in range(n):
                over, there = solve(f, turns[f], theta)
                step = 0.12
                while over > 0 and step > 0.02 and 0 < f < n - 1:
                    clean = False
                    tries = []
                    for axis in range(3):
                        for sign in (-step, step):
                            turn = turns[f].copy()
                            turn[axis] += sign
                            tries.append((*solve(f, turn, theta), tuple(turn)))
                    best = min(tries)
                    if best[0] < over - 0.05:
                        over, there, turns[f] = best[0], best[1], Vector(best[2])
                    else:
                        step /= 2
                theta = there
            if clean:
                break
            weights = [math.exp(-(k / 3.0) ** 2 / 2) for k in range(-8, 9)]
            turns = [sum((turns[min(max(f + k, 0), n - 1)] * w
                          for k, w in zip(range(-8, 9), weights)), Vector((0, 0, 0))) /
                     sum(weights) * min(1.0, f / 6, (n - 1 - f) / 6) for f in range(n)]
        for f in range(n):
            # About the hold, in the hand's own axes.
            hold = self.hold[s]
            worlds[f][held] = (worlds[f][held] @ hold @
                               Euler(turns[f], "XYZ").to_matrix().to_4x4() @ hold.inverted())

    def _animate(self, nodes):
        """Each clip keyed on every node at every frame (60 a second): the weapon's parts by their
        keys, smoothstepped; the arms by IK; pushed down as an NLA track of the clip's name."""
        scene = bpy.context.scene
        scene.render.fps = 60
        rest_theta = {a["side"]: a.get("theta") for a in self.arms}
        for arm in self.arms:
            arm.pop("short", None)
            arm.pop("bend", None)
            arm.pop("over", None)
        order = []  # parents before children
        while len(order) < len(self.world):
            for g in self.world:
                if g not in order and (self.parent[g] is None or self.parent[g] in order):
                    order.append(g)
        for name, keys, ease in self.clips:
            for g in keys:
                if g not in self.world:
                    raise SystemExit("weapon_kit: clip %s keys %s, which is no part" % (name, g))
            last = max(k[-1][0] for k in keys.values())
            frames = int(round(last * 60))
            for arm in self.arms:
                arm["theta"] = rest_theta[arm["side"]]
            prev = {}
            poses = []
            for f in range(frames + 1):
                t = f / 60
                world, size = {}, {}
                for g in order:
                    rest = self.world[g]
                    p = self.parent[g]
                    local = (self.world[p].inverted() @ rest) if p is not None else rest
                    if g in keys:
                        d, r, size[g] = _ease(keys[g], t, ease == "linear")
                        # Offset and turned in the parent's axes, about the part's own pivot, on
                        # top of its rest turn (a torso's stance).
                        local = (Matrix.Translation(local.translation + d) @
                                 Euler(r, "XYZ").to_matrix().to_4x4() @
                                 local.to_3x3().to_4x4())
                    world[g] = (world[p] @ local) if p is not None else local
                poses.append((world, size))
            for arm in self.arms:
                if arm["holds"] in self.anchors:
                    self._spare_arm(arm, [world for world, _ in poses])
            for f, (world, size) in enumerate(poses):
                worlds = self._pose(world)
                for g, o in nodes.items():
                    p = self.parent[g]
                    basis = (worlds[p].inverted() @ worlds[g]) if p is not None else worlds[g]
                    loc, rot, _ = basis.decompose()
                    if g in prev:
                        rot.make_compatible(prev[g])
                    prev[g] = rot
                    o.location = loc
                    o.rotation_quaternion = rot
                    if any(len(k) > 3 for k in keys.get(g, ())):
                        o.scale = (size[g],) * 3
                        o.keyframe_insert(data_path="scale", frame=f)
                    o.keyframe_insert(data_path="location", frame=f)
                    o.keyframe_insert(data_path="rotation_quaternion", frame=f)
            for g, o in nodes.items():
                action = o.animation_data.action
                action.name = name + "." + g
                for fc in _fcurves(action):
                    for kp in fc.keyframe_points:
                        kp.interpolation = "LINEAR"
                track = o.animation_data.nla_tracks.new()
                track.name = name
                strip = track.strips.new(name, 0, action)
                strip.name = name
                o.animation_data.action = None
        for g, o in nodes.items():
            p = self.parent[g]
            w = self.rest_world
            o.matrix_basis = (w[p].inverted() @ w[g]) if p is not None else w[g]
        for arm in self.arms:
            print("weapon-kit: the %s wrist bends %.0f deg at worst (forearm to hand)" %
                  (arm["side"], arm.get("bend", 0.0)))
            if "over" in arm:
                print("weapon-kit: the %s arm leaves its ranges by %.0f deg at worst: move the "
                      "grip or the hold (the lab names the joint)" % (arm["side"], arm["over"]))
            if "short" in arm:
                print("weapon-kit: the %s hand is %.3f m past the arm's reach at worst: move the "
                      "grip nearer the shoulder or the offset in weapons.cpp" %
                      (arm["side"], arm["short"]))
        scene.frame_set(0)

    def _join(self, name):
        dg = bpy.context.evaluated_depsgraph_get()
        meshes = []
        groups = [p.get("ge_group", "body") for p in self.parts]
        self.order = ["body"] + [g for g in self.groups if g != "body"]
        for p in self.parts:
            me = bpy.data.meshes.new_from_object(p.evaluated_get(dg), preserve_all_data_layers=True,
                                                 depsgraph=dg)
            me.transform(p.matrix_world)
            meshes.append((me, p.data.materials[0]))
        for p in self.parts:
            bpy.data.objects.remove(p)
        target = bpy.data.meshes.new(name)
        obj = bpy.data.objects.new(name, target)
        bpy.context.scene.collection.objects.link(obj)
        bm = bmesh.new()
        mats = []
        face_groups = []
        for (me, mat), p_group in zip(meshes, groups):
            face_groups.extend([self.order.index(p_group)] * len(me.polygons))
        for me, mat in meshes:
            if mat.name not in [m.name for m in mats]:
                mats.append(mat)
            index = [m.name for m in mats].index(mat.name)
            for p in me.polygons:
                p.material_index = index
            bm.from_mesh(me)
        # Custom normals do not survive bmesh: rebuild them from the parts' own after.
        bm.to_mesh(target)
        bm.free()
        for m in mats:
            target.materials.append(m)
        attr = target.attributes.new("ge_group", "INT", "FACE")
        attr.data.foreach_set("value", face_groups)
        # The normals: each part's own (hardened by its bevel), copied loop for loop.
        normals = []
        for me, _ in meshes:
            for loop in me.loops:
                normals.append(tuple(me.corner_normals[loop.index].vector))
        target.normals_split_custom_set(normals)
        for me, _ in meshes:
            bpy.data.meshes.remove(me)
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        return obj

    def _unwrap(self, obj):
        """Islands cut by angle (smart project), then packed by `_pack` into the 2:1 picture."""
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0,
                                 area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        self._pack(obj)

    def _pack(self, obj):
        """The islands packed into a box of `self.tex` texels: each turned to lie wider than tall,
        the tallest first, each set down where it lies lowest on those already there (their
        SKYLINE), at the largest scale that fits (found by halving), `self.pad_px` apart. Texels stay square, so a pattern keeps its shape, but for an
        island narrower than `self.least_px`, which is stretched to it."""
        from bpy_extras import bmesh_utils

        tex_w, tex_h = self.tex
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        uv = bm.loops.layers.uv.active
        # Bare cloth needs fewer texels than the weapon: the sleeves give some of theirs up.
        group = bm.faces.layers.int["ge_group"]
        sleeves = {i for i, g in enumerate(self.order) if g.endswith(("_upper", "_fore"))}
        islands = bmesh_utils.bmesh_linked_uv_islands(bm, uv)
        solid = BVHTree.FromBMesh(bm)
        boxes = []
        for faces in islands:
            pts = [l[uv].uv for f in faces for l in f.loops]
            x0 = min(p.x for p in pts)
            y0 = min(p.y for p in pts)
            w = max(p.x for p in pts) - x0
            h = max(p.y for p in pts) - y0
            share = SLEEVE_TEXELS if faces[0][group] in sleeves else \
                self._open(faces, solid) if self.from_afar else \
                self._near(faces, solid, faces[0][group] > 0)
            for f in faces:
                for l in f.loops:
                    l[uv].uv *= share
            x0, y0, w, h = x0 * share, y0 * share, w * share, h * share
            boxes.append({"faces": faces, "x0": x0, "y0": y0, "w": w, "h": h, "turn": h > w})
        order = sorted(range(len(boxes)), key=lambda i: -min(boxes[i]["w"], boxes[i]["h"]))

        pad_px = self.pad_px

        def place(scale):
            at = {}
            line = [(0.0, 0.0, float(tex_w))]  # the skyline: (x, height, width), left to right
            for i in order:
                b = boxes[i]
                w = max((b["h"] if b["turn"] else b["w"]) * scale, self.least_px) + pad_px
                h = max((b["w"] if b["turn"] else b["h"]) * scale, self.least_px) + pad_px
                best = None
                for k, (x, _, _) in enumerate(line):
                    if x + w > tex_w:
                        break
                    y, left, m = 0.0, w, k
                    while left > 1e-9 and m < len(line):
                        y = max(y, line[m][1])
                        left -= line[m][2]
                        m += 1
                    if y + h <= tex_h and (best is None or y < best[1] - 1e-9):
                        best = (x, y)
                if best is None:
                    return None
                x, y = best
                at[i] = (x + pad_px / 2, y + pad_px / 2)
                new = []
                for sx, sy, sw in line:  # what the island covers of the line rises to its top
                    if sx < x:
                        new.append((sx, sy, min(sw, x - sx)))
                    if sx <= x < sx + sw:
                        new.append((x, y + h, w))
                    if sx + sw > x + w + 1e-9:
                        from_x = max(sx, x + w)
                        new.append((from_x, sy, sx + sw - from_x))
                line = new
            return at

        lo, hi = 1.0, 1e4
        for _ in range(26):
            mid = (lo + hi) / 2
            if place(mid) is None:
                hi = mid
            else:
                lo = mid
        at = place(lo)
        for i, b in enumerate(boxes):
            ox, oy = at[i]
            wide, tall = (b["h"], b["w"]) if b["turn"] else (b["w"], b["h"])
            sx = max(1.0, self.least_px / max(wide * lo, 1e-6))
            sy = max(1.0, self.least_px / max(tall * lo, 1e-6))
            for f in b["faces"]:
                for l in f.loops:
                    p = l[uv].uv
                    dx, dy = (p.x - b["x0"]) * lo, (p.y - b["y0"]) * lo
                    if b["turn"]:
                        dx, dy = (p.y - b["y0"]) * lo, (b["x0"] + b["w"] - p.x) * lo
                    l[uv].uv = ((ox + dx * sx) / tex_w, (oy + dy * sy) / tex_h)
        bm.to_mesh(obj.data)
        bm.free()
        filled = sum(b["w"] * b["h"] for b in boxes) * lo * lo / (tex_w * tex_h)
        print("weapon-kit: %d islands fill %.0f%% of the texture" % (len(boxes), 100 * filled))

    @staticmethod
    def _open(faces, solid):
        """The same for a thing seen from all round: all of its texels where some way out from it is
        clear, few where it lies inside other parts or stands on the ground."""
        for f in faces:
            n, middle = f.normal, f.calc_center_median()
            if n.z < -0.9 and abs(middle.z) < 1e-4:
                continue
            across = n.orthogonal().normalized()
            ways = [n] + [(n * 0.6 + Quaternion(n, k * math.pi / 2) @ across).normalized() for k in range(4)]
            for at in [middle] + [middle.lerp(v.co, 0.8) for v in f.verts]:
                if any(solid.ray_cast(at + n * 0.0005, way, 0.6)[0] is None for way in ways):
                    return 1.0
        return UNSEEN_TEXELS

    def _near(self, faces, solid, moves):
        """How many of its texels an island of a held weapon keeps: most where the eye is close and
        sees it from one of the places a weapon is held at, few where it is turned away
        (a tilt in a reload shows it) and fewer where nothing shows it (the ends of parts inside
        others), more of those if the part `moves` and so may come out."""
        best = 0.0
        for eye in EYES:
            eye = Vector(eye)
            area = seen = 0.0
            for f in faces:
                size = f.calc_area()
                area += size
                # Its middle may lie under another part, so points toward its corners count too.
                middle = f.calc_center_median()
                if f.normal.dot(middle - eye) >= 0:
                    continue
                for at in [middle] + [middle.lerp(v.co, 0.8) for v in f.verts]:
                    way = at - eye
                    far = way.length
                    hit = solid.ray_cast(eye, way / far)
                    if hit[0] is not None and hit[3] > far - 0.002:
                        seen += size * min(CLOSE_TEXELS, (0.42 / max(far, 0.1)) ** 1.25)
                        break
            best = max(best, seen / max(area, 1e-12))
        least = MOVING_TEXELS if moves else \
            UNSEEN_TEXELS if self._open(faces, solid) < 1 else TURNED_TEXELS
        return max(least, best)

    def _bake(self, obj):
        scene = bpy.context.scene
        scene.render.engine = "CYCLES"
        scene.cycles.device = "CPU"
        scene.cycles.samples = BAKE_SAMPLES
        scene.cycles.use_denoising = False
        scene.cycles.seed = 0
        scene.render.bake.margin = 8
        scene.render.bake.margin_type = "EXTEND"
        scene.render.bake.use_clear = True
        mats = list(obj.data.materials)
        glows = any(m.get("ge_glows") for m in mats)

        def bake(kind):
            img = bpy.data.images.new(obj.name + "_" + kind, self.tex[0], self.tex[1], alpha=False)
            img.colorspace_settings.name = "sRGB" if kind in ("colour", "glow") else "Non-Color"
            for m in mats:
                nt = m.node_tree
                t = nt.nodes["bake_target"]
                t.image = img
                nt.nodes.active = t
                out = [n for n in nt.nodes if n.bl_idname == "ShaderNodeOutputMaterial"][0]
                nt.links.new(nt.nodes[m["ge_" + kind]].outputs[0], out.inputs["Surface"])
            if kind == "relief":
                bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT")
            else:
                bpy.ops.object.bake(type="EMIT")
            if kind == "glow":
                img.pack()
                return img
            return _as_jpeg(img, 90 if kind == "colour" else self.grain_quality)

        kinds = ("colour", "surface", "relief") + (("glow",) if glows else ())
        return {kind: bake(kind) for kind in kinds}

    def _final_material(self, obj, name, pictures):
        mat = bpy.data.materials.new(name)
        nt = mat.node_tree
        bsdf = nt.nodes.get("Principled BSDF")

        def picture(kind):
            tex = nt.nodes.new("ShaderNodeTexImage")
            tex.image = pictures[kind]
            tex.interpolation = "Closest"
            return tex.outputs["Color"]

        nt.links.new(picture("colour"), bsdf.inputs["Base Color"])
        split = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(picture("surface"), split.inputs[0])
        nt.links.new(split.outputs[1], bsdf.inputs["Roughness"])
        nt.links.new(split.outputs[2], bsdf.inputs["Metallic"])
        # The exporter reads the occlusion off a group of this name (glTF has it, Blender's own
        # surface does not).
        tree = bpy.data.node_groups.get("glTF Material Output")
        if tree is None:
            tree = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
            tree.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
        group = nt.nodes.new("ShaderNodeGroup")
        group.node_tree = tree
        nt.links.new(split.outputs[0], group.inputs["Occlusion"])
        lie = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(picture("relief"), lie.inputs["Color"])
        nt.links.new(lie.outputs["Normal"], bsdf.inputs["Normal"])
        if "glow" in pictures:
            nt.links.new(picture("glow"), bsdf.inputs["Emission Color"])
            bsdf.inputs["Emission Strength"].default_value = GLOW_STRENGTH
        obj.data.materials.clear()
        obj.data.materials.append(mat)
        for p in obj.data.polygons:
            p.material_index = 0
