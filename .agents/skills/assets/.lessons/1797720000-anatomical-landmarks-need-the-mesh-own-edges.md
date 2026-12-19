---
title: An anatomical skeleton's landmarks: walk the mesh's own edges, keep joints near anatomy
date: 2026-12-19
scope: engine/ragdoll/anatomy.cpp
concepts: [ragdoll, anatomy, skeleton, landmarks, geodesic, hips, hands, facing, joints, stretch]
---

Low-poly game models are several pieces (a forearm box, a gun) joined to the rest only by bridge
edges, so "farthest along the skin" goes wrong: a hand chosen that way landed next to its shoulder
(the gunner's arm piece bridged at the far end) or a hip slid onto a hanging forearm. What held on
the Quake soldier, ogre and Quake II gunner: the thigh = the skin flooded from the foot over the
mesh's OWN edges (no bridges) below the crotch; the hip over that thigh's cross-section just below
the crotch; the knee where the leg is halfway down by height, not by path length; the hand = the
farthest STRAIGHT reach from the shoulder over that side's skin, not a leg's, whose path is under
1.6x the straight line; legs never take skin above the hips in the motion refinement. Letting the
frames' pivots move joints freely wrecked the skeleton (crossed legs); pinning them to landmarks
raised stretch (ogre 2.0x to 3.1x). A 6% of height cap (spine 4%) kept both. Facing from mirror
symmetry was 15-75 degrees off on these meshes: take it from the game or don't fit.
