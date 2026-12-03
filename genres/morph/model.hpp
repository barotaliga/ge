// A VERTEX-ANIMATED MODEL OR A SPRITE IN THE CLASSIC FORMATS, read into one view: the skins as
// palette indices, the mesh as triangles over vertices that carry their texture coordinates, and
// every frame as a full set of positions (a morph target), named and timed as the file times
// them. Stated once here; read.hpp fills it from the file's bytes, refusing damage, and
// write.hpp makes fixture files that read back into it.
//
// - **Vertices** are split where the file shares a position between two texture coordinates (a
//   vertex on the skin's seam used by a back-facing triangle reads the skin's right half), so a
//   vertex here has exactly one position a frame and one `st`.
// - **Coordinates** are the file's: model units, z up, already scaled and translated by the
//   header (a frame's packed bytes times `scale` plus `translate`). `to_engine` in
//   `genres/brush/map.hpp` turns them into the engine's frame, the same units as a map's.
// - **Normals** are not read: the file's are indices into a fixed table of directions, and a
//   reader that recomputes them from the frame's own triangles needs no table.
// - **Frames** in a group play in turn at the group's intervals; a lone frame is a group of one
//   with no interval. **Skins** likewise.
// - **Two model families** read into it: the first (magic `IDPO`) carries its skins as pictures
//   and splits its seam by the skin's halves; the second (`IDP2`) names its skins as picture files
//   of the game's (`skin_paths`, each `skin_width` by `skin_height`, `skins` then empty) and gives
//   a seam vertex a second texture coordinate, so a vertex here is a file vertex and coordinate
//   pair. Its frames have no groups: the game sets the frame number itself.
// - **The third family** (`IDP3`) keeps its mesh in surfaces, each with its own vertices (a seam
//   already split), and its positions as 16-bit 64ths of a unit; the surfaces are read one after
//   another into the one mesh, the first surface's first shader naming the skin (`skin_paths`).
//   Each surface keeps its name and the materials it lists (`surfaces`: a skin file names a
//   material by the surface's name, skin_file.hpp), every frame keeps the file's own normals
//   packed as it packs them (`packed_normals`, `unpack_normal`: the family's light is worked out
//   from them), and a frame places the model's tags, named places another model is hung on
//   (`tag_names`, `Frame::tags`; tags.hpp). A model of tags alone has no mesh.
//
// ge:summary Classic vertex-animated models and sprites in one view: skins, mesh, morph frames
// ge:keywords morph model mdl sprite spr skin frame group interval vertex-animation seam palette
// ge:skill morph
// ge:test tests/morph_read_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ge::morph {

struct Skin {
  int width = 0, height = 0;
  std::vector<uint8_t> indices;  // width * height palette indices, rows top to bottom
  float interval = 0;            // seconds this skin shows in its group; 0 for a lone skin
  int group = 0;                 // which group of skins it is in
};

// A tag in one frame: a place and three axes (forward, left, up), in the model's own units.
struct TagPose {
  std::array<float, 3> origin{};
  std::array<std::array<float, 3>, 3> axis{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
};

struct Frame {
  std::string name;
  std::vector<float> positions;  // xyz a vertex, model units
  std::array<float, 3> min{}, max{};
  // The third family's: the ball its file gives the frame, a middle in model units and a
  // radius (what a game asks about where the whole model is; neither is worked out here).
  std::array<float, 3> middle{};
  float radius = 0;
  float interval = 0;  // seconds this frame shows in its group; 0 for a lone frame
  int group = 0;
  // The third family's: one a vertex, as the file packs a direction (`unpack_normal`); and one
  // pose a tag, in the order of the model's `tag_names`.
  std::vector<uint16_t> packed_normals;
  std::vector<TagPose> tags;
};

// A part of the third family's mesh drawn with a material of its own: a run of the model's
// vertices and of its indices.
struct Surface {
  std::string name;  // lower case, a trailing `_1` or `_2` cut: what a skin file names
  std::vector<std::string> materials;  // the file's own, picked by the skin number
  uint32_t first_vertex = 0, vertex_count = 0;
  uint32_t first_index = 0, index_count = 0;
};

// A packed direction: the high byte turns about the up axis, the low byte tips from it, each a
// 256th of a turn. The sines are single precision, as the family's light is worked out.
void unpack_normal(uint16_t packed, float out[3]);
// The nearest packing of a unit direction.
uint16_t pack_normal(const float n[3]);

struct Model {
  std::vector<Skin> skins;
  std::vector<std::string> skin_paths;  // the second family's: picture files the game holds
  int skin_width = 0, skin_height = 0;  // the size its texture coordinates are measured in
  std::vector<float> st;                // two a vertex: texture coordinates, 0..1 across the skin
  std::vector<uint32_t> indices;        // three a triangle, counter-clockwise seen from outside
  std::vector<Frame> frames;
  std::vector<Surface> surfaces;       // the third family's; empty for the others
  std::vector<std::string> tag_names;  // the third family's, in the file's order
  std::vector<int> source_vertex;      // a vertex's index in the file (before the seam split)
  std::array<float, 3> eye{};
  float radius = 0;
  uint32_t flags = 0;  // the file's effect flags (a trail, a spin), passed through
  bool synced = true;  // the file's sync type: every copy animates in step
  uint32_t vertex_count() const { return static_cast<uint32_t>(st.size() / 2); }
};

// A sprite: frames of indexed pictures, each with its origin, facing the viewer as `facing` says.
enum class Facing : uint8_t { upright, facing, parallel, oriented, parallel_oriented };

struct SpriteFrame {
  std::string picture;  // the second family's: the frame's picture file (`indices` then empty)
  int width = 0, height = 0;
  int origin_x = 0, origin_y = 0;  // the picture's top left against the sprite's origin, units
  std::vector<uint8_t> indices;
  float interval = 0;
  int group = 0;
};

struct Sprite {
  Facing facing = Facing::parallel;
  float radius = 0;
  int max_width = 0, max_height = 0;
  std::vector<SpriteFrame> frames;
};

}  // namespace ge::morph
