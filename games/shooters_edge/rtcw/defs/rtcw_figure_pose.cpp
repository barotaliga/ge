// Poses a loaded character at a moment (rtcw_figure_pose.hpp).
//
// ge:summary Poses a Return to Castle Wolfenstein character: clip frames, body, head, accessories
// ge:keywords rtcw figure pose clip-frames tags accessories mesh
// ge:skill classic morph
// ge:test tests/rtcw_figure_pose_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_figure_pose.hpp"

#include <array>
#include <span>
#include <string_view>

#include <cmath>
#include "morph/blend.hpp"
#include "morph/tags.hpp"

namespace ge::classic {

namespace {

using Place = morph::TagPose;

constexpr float kLegsDrop = 24.0f;  // the legs' origin over the ground, units

bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
    if (low(a[i]) != low(b[i])) return false;
  }
  return true;
}

// A point of a part's own space into the figure's, through where the part stands.
void put(const Place& at, const float* p, std::vector<float>* out) {
  for (int k = 0; k < 3; ++k)
    out->push_back(at.origin[k] + p[0] * at.axis[0][k] + p[1] * at.axis[1][k] +
                   p[2] * at.axis[2][k]);
}

// A normal carried the same way: through the axes alone (no origin), then rescaled to unit
// length, since the axes carry the figure's scale.
void put_normal(const Place& where, const float* normal, std::vector<float>* into) {
  Place turned_only = where;
  turned_only.origin = {};
  const size_t first = into->size();
  put(turned_only, normal, into);
  const std::span<float> got(into->data() + first, 3);
  const float span_sq = got[0] * got[0] + got[1] * got[1] + got[2] * got[2];
  if (span_sq <= 0) return;
  const float shrink = 1.0f / std::sqrt(span_sq);
  for (float& c : got) c *= shrink;
}

// The material a surface named `name` with its own `materials` is drawn with.
std::string material_of(std::string_view name, const std::vector<std::string>& materials,
                        const morph::SkinFile* skin) {
  morph::Surface s;
  s.name = std::string(name);
  s.materials = materials;
  return std::string(morph::surface_material(s, skin, 0));
}

bool shown(std::string_view surface, const RtcwFigurePose& pose) {
  return pose.blink || !same_name(surface, "h_blink");
}

// A vertex-animated part between two frames, at `at`, each surface a mesh.
void add_frames(const gen3::LodModel& lod, const morph::FramePair& frames, const Place& at,
                const morph::SkinFile* skin, std::string_view part, const RtcwFigurePose& pose,
                RtcwPosedFigure* out) {
  if (lod.levels.empty()) return;
  const morph::Model& m = lod.levels[0];
  morph::Blended blended;
  morph::blend_frames(m, frames.from, frames.to, 1.0f - frames.part, &blended);
  for (const morph::Surface& s : m.surfaces) {
    if (!shown(s.name, pose)) continue;
    RtcwMesh mesh;
    mesh.part = std::string(part);
    mesh.surface = s.name;
    mesh.material = material_of(s.name, s.materials, skin);
    for (uint32_t i = 0; i < s.vertex_count; ++i) {
      const size_t v = size_t(s.first_vertex) + i;
      put(at, &blended.positions[3 * v], &mesh.positions);
      put_normal(at, &blended.directions[3 * v], &mesh.normals);
      mesh.st.push_back(m.st[2 * v]);
      mesh.st.push_back(m.st[2 * v + 1]);
    }
    for (uint32_t i = 0; i < s.index_count; ++i)
      mesh.indices.push_back(m.indices[s.first_index + i] - s.first_vertex);
    out->meshes.push_back(std::move(mesh));
  }
}

// A tag of a vertex-animated part between two frames, hung on where the part stands; the part's
// own place when it lacks the tag.
Place tag_of(const gen3::LodModel& lod, std::string_view name, const morph::FramePair& frames,
             const Place& at) {
  morph::TagPose tag;
  if (lod.levels.empty() ||
      !morph::tag_between(lod.levels[0], name, frames.from, frames.to, frames.part, &tag))
    return at;
  return morph::hung_on(at, tag);
}

// Where the figure's parts stand that others hang on.
struct Frame {
  Place legs, torso, head;
  morph::FramePair legs_frames, torso_frames;
  morph::PosedBones bones;  // a skeletal body's
};

morph::FramePair frames_of(const RtcwFigure& f, int clip, int32_t ms) {
  if (!f.has_table || clip < 0 || clip >= int(f.table.clips.size())) return {};
  return rtcw_clip_frames(f.table.clips[size_t(clip)], ms);
}

Place body_tag(const RtcwFigure& f, const Frame& fr, std::string_view name) {
  morph::TagPose tag;
  if (morph::bone_tag(f.body, fr.bones, name, 0, &tag) < 0) return fr.legs;
  return morph::hung_on(fr.legs, tag);
}

void add_body(const RtcwFigure& f, const Frame& fr, const RtcwFigurePose& pose,
              RtcwPosedFigure* out) {
  std::vector<float> positions, normals;
  for (size_t si = 0; si < f.body.surfaces.size(); ++si) {
    const morph::BoneModel::Surface& s = f.body.surfaces[si];
    if (!shown(s.name, pose)) continue;
    const size_t keep = s.vertices.size();
    morph::pose_surface(f.body, fr.bones, si, keep, &positions, &normals);
    RtcwMesh mesh;
    mesh.part = "body";
    mesh.surface = s.name;
    mesh.material = material_of(
        s.name,
        s.material.empty() ? std::vector<std::string>{} : std::vector<std::string>{s.material},
        &f.legs_skin);
    for (size_t v = 0; v < keep; ++v) {
      put(fr.legs, &positions[3 * v], &mesh.positions);
      put_normal(fr.legs, &normals[3 * v], &mesh.normals);
      mesh.st.push_back(s.vertices[v].st[0]);
      mesh.st.push_back(s.vertices[v].st[1]);
    }
    mesh.indices = morph::collapsed_indices(s, keep);
    out->meshes.push_back(std::move(mesh));
  }
}

}  // namespace

morph::FramePair rtcw_clip_frames(const RtcwClip& clip, int32_t ms) {
  morph::FramePair out;
  out.from = out.to = clip.first;
  if (clip.frame_ms <= 0 || clip.frames <= 0 || ms < clip.initial_ms) return out;
  const int32_t since = ms - clip.initial_ms;
  const int32_t coming = since / clip.frame_ms + 1;
  const auto frame = [&](int32_t f) {
    if (f >= clip.frames) {
      f -= clip.frames;
      f = clip.loop_frames > 0 ? f % clip.loop_frames + clip.frames - clip.loop_frames
                               : clip.frames - 1;
    }
    return clip.first + f;
  };
  out.from = frame(coming - 1);
  out.to = frame(coming);
  out.part = float(since - (coming - 1) * clip.frame_ms) / float(clip.frame_ms);
  return out;
}

void pose_rtcw_figure(const RtcwFigure& f, const RtcwFigurePose& pose, RtcwPosedFigure* out) {
  out->meshes.clear();
  Frame fr;
  const float scale = f.files.scale[0];
  if (scale != 0) {
    for (int k = 0; k < 3; ++k) fr.legs.axis[size_t(k)][size_t(k)] = f.files.scale[size_t(k)];
    fr.legs.origin[2] = -kLegsDrop * (1.0f - f.files.scale[2]);
  }
  fr.legs_frames = frames_of(f, pose.legs_clip, pose.legs_ms);
  fr.torso_frames = frames_of(f, pose.torso_clip, pose.torso_ms);
  const morph::FramePair rest{};

  if (f.files.skeletal) {
    morph::BonePose bp;
    bp.legs = fr.legs_frames;
    bp.torso = fr.torso_frames;
    morph::pose_bones(f.body, bp, &fr.bones);
    add_body(f, fr, pose, out);
    fr.torso = fr.legs;
    fr.head = body_tag(f, fr, "tag_head");
  } else {
    add_frames(f.legs, fr.legs_frames, fr.legs, &f.legs_skin, "legs", pose, out);
    fr.torso = tag_of(f.legs, "tag_torso", fr.legs_frames, fr.legs);
    add_frames(f.torso, fr.torso_frames, fr.torso, &f.torso_skin, "torso", pose, out);
    fr.head = tag_of(f.torso, "tag_head", fr.torso_frames, fr.torso);
  }
  add_frames(f.head.model, rest, fr.head, f.head.has_skin ? &f.head.skin : nullptr, "head", pose,
             out);

  // Each slot: its parent (0 legs, 1 torso, 2 head) and its tag.
  struct Hang {
    int parent;
    std::string_view tag;
  };
  static constexpr std::array<Hang, kRtcwAccSlots> kHang{{
      {0, "tag_bright"},
      {0, "tag_bleft"},
      {1, "tag_ubelt"},
      {1, "tag_back"},
      {1, "tag_weapon"},
      {1, "tag_weapon2"},
      {2, "tag_mouth"},
      {2, "tag_mouth"},
      {2, "tag_mouth"},
  }};
  static_assert(size_t(RtcwAcc::kBeltLeft) == 0 && size_t(RtcwAcc::kMouth3) == 8);
  for (size_t i = 0; i < f.acc.size(); ++i) {
    const RtcwHung& hung = f.acc[i];
    if (hung.model.levels.empty()) continue;
    const Hang& h = kHang[i];
    Place at;
    if (h.parent == 2) {
      at = tag_of(f.head.model, h.tag, rest, fr.head);
    } else if (f.files.skeletal) {
      at = body_tag(f, fr, h.tag);
    } else if (h.parent == 0) {
      at = tag_of(f.legs, h.tag, fr.legs_frames, fr.legs);
    } else {
      at = tag_of(f.torso, h.tag, fr.torso_frames, fr.torso);
    }
    add_frames(hung.model, rest, at, hung.has_skin ? &hung.skin : nullptr, h.tag, pose, out);
  }
}

}  // namespace ge::classic
