// A LOW-POLYGON MORPH MODEL SHADED SMOOTH: each frame's vertex normals are its triangles'
// area-weighted normals summed over every copy of a position (seam copies share one), so the
// facets are hidden without a vertex moving and no seam line shows.
//
// ge:summary A morph model's smooth normals: every frame's, shared across the seam
// ge:keywords smooth normals area-weighted seam morph frames
// ge:skill morph
// ge:test tests/morph_smooth_test.cpp
#pragma once

#include <vector>

#include "morph/model.hpp"

namespace ge::morph {

// Every frame's vertex normals, three floats a vertex.
std::vector<float> frame_normals(const Model& m, const Frame& f);

}  // namespace ge::morph
