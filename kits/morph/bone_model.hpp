// A SKELETAL MODEL OF THE THIRD GENERATION (magic `MDSW`, version 4): a body whose vertices hang
// on bones, posed on the CPU from two frame pairs at once, so a figure's legs and torso play
// different animations on one mesh. Read from the file's bytes (refusing damage), posed, and its
// tags and levels of detail worked out here; a game picks the frames, the torso's turn and the
// materials (a skin file names a surface's, skin_file.hpp).
//
// - **Bones** are kept parent first (a parent's index is below its child's). Each carries a
//   distance from its parent, a torso weight (0: the legs' animation, 1: the torso's, between: a
//   blend) and a flag for a tag point that no vertex hangs on.
// - **Frames** give the root's place and, for every bone, its pitch, yaw and roll and the pitch
//   and yaw of the direction from its parent, all in the model's own space (a bone's turn is not
//   added to its parent's).
// - **Posing** (`pose_bones`): each pair's angles blend the short way round; a torso-weighted
//   bone blends the legs pair's angles toward the torso pair's by its weight. A root stands at the
//   legs pair's root place; any other bone at its parent's place plus its distance along its
//   blended direction. Then every bone with a torso weight is turned about the torso parent's
//   place by `M(x) = w (x0 F + x1 L + x2 U) + (1 - w) x` (F, L, U the torso axes the game hands in;
//   not brought back to unit size, so a partial weight is a blend, not a pure turn).
// - **A vertex** (`pose_surface`) is the sum, by weight, of each weight's point: the bone's axes
//   dotted with the weight's offset (the axes are the rows), plus the bone's place, turned with
//   the torso as the bone is. Its normal is the first weight's bone's turn of the stored normal.
// - **A tag** (`bone_tag`) is its bone's place and axes (each axis turned by M), found by exact
//   name from a starting index.
// - **Detail** (`bone_detail`, `kept_vertices`, `collapsed_indices`): a factor from the projected
//   radius and the model's own scale and bias; a surface keeps its first n vertices and each
//   dropped one merges along the collapse map into a kept one; a triangle left with two equal
//   corners is dropped.
//
// `write_bone_model` makes fixture files of the format from the view.
//
// ge:summary A skeletal model (MDSW): bones, frames, weighted vertices, posed from two frame pairs
// ge:keywords mds mdsw skeletal-model bone-model bones torso-weight torso-parent legs-frame
// ge:keywords torso-frame pose_bones pose_surface bone_tag collapse-map bone_detail weights
// ge:keywords read_bone_model write_bone_model kept_vertices collapsed_indices
// ge:skill morph gen3
// ge:test tests/morph_bone_model_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "morph/model.hpp"

namespace ge::morph {

using Axes3 = std::array<std::array<float, 3>, 3>;

struct BoneModel {
  struct Bone {
    std::string name;
    int parent = -1;  // -1: a root
    float torso_weight = 0;
    float distance = 0;  // from the parent, model units
    bool tag_point = false;
  };
  // A bone in one frame, degrees.
  struct BoneFrame {
    std::array<float, 3> angles{};  // pitch, yaw, roll
    std::array<float, 2> toward{};  // pitch, yaw of the direction from the parent
  };
  struct Frame {
    std::array<float, 3> min{}, max{}, middle{};
    float radius = 0;
    std::array<float, 3> root{};  // the root bone's place
    std::vector<BoneFrame> bones;
  };
  struct Weight {
    int bone = 0;
    float weight = 0;
    std::array<float, 3> offset{};
  };
  struct Vertex {
    std::array<float, 3> normal{};
    std::array<float, 2> st{};
    uint32_t first_weight = 0, weight_count = 0;  // a run of the surface's `weights`
  };
  struct Surface {
    std::string name;         // as stored (lower case in the shipped files)
    std::string material;     // empty in the shipped files: a skin names it
    int fewest_vertices = 0;  // kept at the lowest detail
    std::vector<Vertex> vertices;
    std::vector<Weight> weights;
    std::vector<uint32_t> indices;  // three a triangle, counter-clockwise seen from outside
    std::vector<int> collapse;      // a vertex's merge target when it is dropped (lower index)
    std::vector<int> bone_refs;     // the bones it needs posed
  };
  struct Tag {
    std::string name;
    int bone = 0;
  };
  float detail_scale = 1, detail_bias = 0;
  int torso_parent = 0;
  std::vector<Bone> bones;
  std::vector<Frame> frames;
  std::vector<Surface> surfaces;
  std::vector<Tag> tags;
};

bool read_bone_model(std::span<const uint8_t> bytes, const std::string& where, BoneModel* out,
                     std::string* error);
std::vector<uint8_t> write_bone_model(const BoneModel& m);

// Two frames and the share of the way from the first to the second (0 .. 1).
struct FramePair {
  int from = 0, to = 0;
  float part = 0;
};

struct BonePose {
  FramePair legs, torso;
  Axes3 torso_axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};  // the torso's turn against the legs
};

// Every bone posed: its place, its axes (forward, left, up) after the torso's turn, and the turn
// a weight's offset takes (rows: a point is `turn * offset + place`).
struct PosedBones {
  std::vector<std::array<float, 3>> place;
  std::vector<Axes3> axes;
  std::vector<Axes3> turn;
};

// A frame past the last reads the last.
void pose_bones(const BoneModel& m, const BonePose& pose, PosedBones* out);

// The first `keep` vertices of surface `s` placed (xyz each) and their normals.
void pose_surface(const BoneModel& m, const PosedBones& bones, size_t s, size_t keep,
                  std::vector<float>* positions, std::vector<float>* normals);

// The tag named `name` (case matters) from index `start` on: its index with its pose, or -1
// with a zero pose.
int bone_tag(const BoneModel& m, const PosedBones& bones, std::string_view name, int start,
             TagPose* out);

// The detail factor (0 .. 1) from the projected radius (0: the middle is behind the eye) and the
// renderer's scale and bias; `low` halves it, `dead` takes a fifth off.
float bone_detail(const BoneModel& m, float projected_radius, float lod_scale, float lod_bias,
                  bool low, bool dead);
// How many of surface `s`'s vertices a factor keeps.
size_t kept_vertices(const BoneModel::Surface& s, float detail, bool dead);
// The surface's triangles over its first `keep` vertices, dropped ones merged along the map.
std::vector<uint32_t> collapsed_indices(const BoneModel::Surface& s, size_t keep);

}  // namespace ge::morph
