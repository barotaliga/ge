// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// CURVED PATCHES THAT MEET, MADE TO MEET (46): each patch is cut into its grid on its own
// (patch_mesh.hpp), so where two patches share an edge one may have a point between two of the
// other's, and the surface would open there; and lines that thin by distance must thin alike on
// both sides of an edge. Two passes over a map's grids, among the patches of one group (those a
// compile gave the same ball to thin by: `PatchGrid::lod_centre`, `lod_radius`):
//
// - **Seams closed** (`close_patch_seams`): a grid's four borders are walked in threes (first
//   forwards, then backwards). Where another grid of the group has two neighbouring border
//   points on the first and the third (within 0.1 of a unit each way, and not on each other
//   within 0.01), that grid gets a line between them through the second (`patch_mesh_insert`).
//   A grid that got a line is looked at again, until nothing is added. A border with two of its
//   inner points on each other is never walked.
// - **Detail shared** (`share_patch_detail`): where an inner border point of one grid lies on
//   an inner border point of another, the other's line takes the first one's level of detail,
//   and what was changed spreads on from there. Each grid is changed from one side only.
//
// Both keep the map's order of patches, so the same map gives the same grids everywhere. A group
// of more than `kPatchGroupMost` patches is left as cut (no stock map comes near it; a damaged
// file cannot ask for unbounded work).
//
// ge:summary Patches of one group made to meet: a line added where edges differ, detail shared
// ge:keywords patch seam stitch crack border edge group level-of-detail fine share insert-line
// ge:keywords close_patch_seams share_patch_detail lod_centre lod_radius v46
// ge:skill brush
// ge:test tests/brush_patch_seams_test.cpp
#pragma once

#include <cstddef>
#include <span>

#include "brush/map.hpp"
#include "brush/patch_mesh.hpp"

namespace ge::brush {

// The most patches of one group the passes look at.
inline constexpr size_t kPatchGroupMost = 512;

// Adds the lines that close the seams between `meshes` (`grids[i]` says which group `meshes[i]`
// thins with; only its `lod_centre` and `lod_radius` are read). The number of lines added.
int close_patch_seams(std::span<PatchMesh> meshes, std::span<const PatchGrid> grids);

// Makes the lines that share an inner border point thin alike (above).
void share_patch_detail(std::span<PatchMesh> meshes, std::span<const PatchGrid> grids);

}  // namespace ge::brush
