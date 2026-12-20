// THE COMPRESSED VERTEX MODEL (magic `IDPC`, version 2): the third family's model with its
// frames kept small. Its header, frames, tag names, triangles, materials and texture coordinates
// are the third family's; what differs is read into the same view (model.hpp), so a game draws
// and hangs it as it does the third family's.
//
// - **Frames**: each surface keeps a few full BASE frames (positions in 64ths of a unit beside a
//   packed normal, as the third family keeps every frame) and COMPRESSED frames, each an offset
//   from a base. Every frame names its base and its compressed frame (or none). A compressed
//   vertex is one 32-bit word: three bytes, each its axis's offset as the byte less 127 times
//   0.05 of a unit (-6.35 to +6.40), then the index of a direction in a fixed table of 256
//   (`compressed_normal`) that stands in for the base's normal. A frame with no compressed frame
//   is its base, exactly. The view keeps every frame whole (base plus offset), so blending two
//   frames' positions straight is the same sum the format's own blend makes; a table direction is
//   kept as the nearest packed normal (`pack_normal`, within a 256th of a turn).
// - **Tags**: every frame's, all of frame 0's first, each 12 bytes: three 16-bit words of place
//   in 64ths of a unit, then pitch, yaw and roll in 16-bit words of 360/32700 of a degree,
//   turned into forward, left and up as the generation turns an entity's angles (`tag_axes`):
//   yaw about up, then pitch, then roll; all zero is +x, +y, +z.
// - **Surfaces** open with a kind word the format does not check (the shipped files hold 7);
//   their names are lower-cased and cut of a trailing `_1` or `_2` as the third family's.
// - **Refused**: a version other than 2, no frames, a frame naming a base or a compressed frame
//   the surface lacks, and every bound the third family's reader holds.
//
// `write_model_compressed` makes fixture files of the format from the view: frame 0 is a base,
// and each later frame a compressed frame of the last base when every offset fits, else a new
// base.
//
// ge:summary The compressed vertex model (IDPC): base and offset frames, small tags, read, written
// ge:keywords mdc idpc compressed-vertex-model compressed-frame base-frame normal-table
// ge:keywords compressed_normal tag_axes read_model_compressed write_model_compressed
// ge:skill morph gen3
// ge:test tests/morph_compressed_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "morph/model.hpp"

namespace ge::morph {

inline constexpr float kCompressedStep = 0.05f;  // a compressed offset's unit, model units
inline constexpr int kCompressedZero = 127;      // the byte that means no offset

// Direction `index` (0 .. 255) of the compressed frames' table: fifteen rings about +z, each
// 11.25 degrees from the next, the equator's 32 points first, then the rings below it going down,
// then the rings above it going up; a ring k steps from the equator holds 32 - 4|k| points,
// spread from +x toward +y.
std::array<float, 3> compressed_normal(int index);

// A tag's three axes (forward, left, up) from pitch, yaw and roll in degrees.
std::array<std::array<float, 3>, 3> tag_axes(float pitch, float yaw, float roll);

// The file (read.hpp's `read_model` reads it by its magic too).
bool read_model_compressed(std::span<const uint8_t> bytes, const std::string& where, Model* out,
                           std::string* error);

std::vector<uint8_t> write_model_compressed(const Model& m);

}  // namespace ge::morph
