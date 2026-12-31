// Poses a loaded character at a moment (rtcw_figure_pose.hpp).
//
// ge:summary Poses a Return to Castle Wolfenstein character: clip frames, body, head, accessories
// ge:keywords rtcw figure pose clip-frames tags accessories mesh
// ge:skill classic morph
// ge:test tests/rtcw_figure_pose_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include <cmath>
#include "core/libm/libm.hpp"
#include "gen3/figure.hpp"
#include "morph/blend.hpp"
#include "morph/tags.hpp"

namespace ge::classic {

namespace {

using Place = morph::TagPose;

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

// A part's own turn of `degrees` about its forward axis.
Place rolled(float degrees) {
  const double r = double(degrees) * (3.14159265358979323846 / 180.0);
  const float s = float(core::libm::sin(r)), c = float(core::libm::cos(r));
  Place p;
  p.axis = {{{1, 0, 0}, {0, c, s}, {0, -s, c}}};
  return p;
}

// A tag of a model on its first frame, hung on `at` with the child's own turn; `at` turned so
// when the model lacks the tag.
Place rolled_tag(const gen3::LodModel& lod, std::string_view name, const Place& at, float degrees) {
  morph::TagPose tag;
  if (lod.levels.empty() || !morph::tag_between(lod.levels[0], name, 0, 0, 0, &tag)) tag = Place{};
  return morph::hung_on(at, tag, rolled(degrees));
}

void add_weapon(const RtcwFigure& f, const Frame& fr, const RtcwFigurePose& pose,
                RtcwPosedFigure* out) {
  Place at = f.files.skeletal ? body_tag(f, fr, "tag_weapon")
                              : tag_of(f.torso, "tag_weapon", fr.torso_frames, fr.torso);
  if (f.files.scale[0] != 0) {
    for (size_t i = 0; i < 3; ++i) {
      const float undo = 1.0f / f.files.scale[i];
      for (float& c : at.axis[i]) c *= undo;
    }
  }
  add_rtcw_held(pose, at, out);
}

void add_armour(const RtcwFigure& f, const Frame& fr, const RtcwFigurePose& pose,
                RtcwPosedFigure* out) {
  const RtcwArmour& a = *pose.armour;
  const int plates = rtcw_armour_plates(a.set);
  const morph::FramePair rest{};
  for (int i = 0; i < plates; ++i) {
    const size_t slot = size_t(rtcw_armour_slot(a.set, i, pose.damage));
    if (slot >= a.slots.size() || a.slots[slot].levels.empty()) continue;
    const std::string_view tag = rtcw_armour_tag(a.set, i);
    const Place at =
        f.files.skeletal ? body_tag(f, fr, tag) : tag_of(f.torso, tag, fr.torso_frames, fr.torso);
    add_frames(a.slots[slot], rest, at, nullptr, "armour", pose, out);
  }
}

// The loper's spinner on the legs' `tag_spinner`, turned about its own up axis.
void add_spinner(const RtcwFigure& f, const Frame& fr, const RtcwFigurePose& pose,
                 RtcwPosedFigure* out) {
  const double r = double(pose.spinner_yaw) * (3.14159265358979323846 / 180.0);
  const float s = float(core::libm::sin(r)), c = float(core::libm::cos(r));
  Place yawed;
  yawed.axis = {{{c, s, 0}, {-s, c, 0}, {0, 0, 1}}};
  morph::TagPose tag;
  bool found = false;
  if (f.files.skeletal)
    found = morph::bone_tag(f.body, fr.bones, "tag_spinner", 0, &tag) >= 0;
  else if (!f.legs.levels.empty())
    found = morph::tag_between(f.legs.levels[0], "tag_spinner", fr.legs_frames.from,
                               fr.legs_frames.to, fr.legs_frames.part, &tag);
  if (!found) tag = Place{};
  add_frames(f.spinner, morph::FramePair{}, morph::hung_on(fr.legs, tag, yawed), nullptr, "spinner",
             pose, out);
}

// Where the parts of `f` stand in `pose`.
Frame stand(const RtcwFigure& f, const RtcwFigurePose& pose) {
  Frame fr;
  const float scale = f.files.scale[0];
  fr.legs.axis = pose.legs_axes;
  if (scale != 0) {
    for (size_t k = 0; k < 3; ++k)
      for (float& c : fr.legs.axis[k]) c *= f.files.scale[k];
    fr.legs.origin[2] = -gen3::kFigureFootDrop * (1.0f - f.files.scale[2]);
  }
  fr.legs_frames = pose.timed ? pose.legs_frames : frames_of(f, pose.legs_clip, pose.legs_ms);
  fr.torso_frames = pose.timed ? pose.torso_frames : frames_of(f, pose.torso_clip, pose.torso_ms);
  if (f.files.skeletal) {
    morph::BonePose bp;
    bp.legs = fr.legs_frames;
    bp.torso = fr.torso_frames;
    bp.torso_axes = pose.torso_axes;
    morph::pose_bones(f.body, bp, &fr.bones);
    fr.torso = fr.legs;
    morph::TagPose tag, turn;
    turn.axis = pose.head_axes;
    fr.head = morph::bone_tag(f.body, fr.bones, "tag_head", 0, &tag) < 0
                  ? fr.legs
                  : morph::hung_on(fr.legs, tag, turn);
  } else if (!f.legs.levels.empty() && !f.torso.levels.empty()) {
    // Two models: the kit's tag chain hangs the torso on the legs and the head on the torso.
    gen3::FigurePose chain;
    chain.legs = pose.legs_axes;
    chain.torso = pose.torso_axes;
    chain.head = pose.head_axes;
    chain.legs_before = fr.legs_frames.from;
    chain.legs_frame = fr.legs_frames.to;
    chain.legs_back = 1.0f - fr.legs_frames.part;
    chain.torso_before = fr.torso_frames.from;
    chain.torso_frame = fr.torso_frames.to;
    chain.torso_back = 1.0f - fr.torso_frames.part;
    const gen3::FigurePlaces at = gen3::place_figure(chain, f.legs.levels[0], f.torso.levels[0],
                                                     {0, 0, 0}, scale != 0 ? scale : 1.0f);
    fr.legs = at.legs;
    fr.torso = at.torso;
    fr.head = at.head;
  }
  return fr;
}

}  // namespace

float rtcw_spinner_yaw(int32_t ms, bool dead) { return dead ? 0.0f : -(float(ms) * 0.3f); }

gen3::FigureClip rtcw_kit_clip(const RtcwClip& clip) {
  return {.first = clip.first,
          .count = clip.frames,
          .repeat = clip.loop_frames,
          .frame_ms = clip.frame_ms,
          .lead_ms = clip.initial_ms};
}

morph::FramePair rtcw_clip_frames(const RtcwClip& clip, int32_t ms) {
  morph::FramePair out;
  out.from = out.to = clip.first;
  if (clip.frame_ms <= 0 || clip.frames <= 0) return out;
  // The kit's part clock, the clip started at 0 and blended in over its own lead, run as a client
  // runs it but a step each millisecond, so every frame shows on time.
  const gen3::FigureClip kit = rtcw_kit_clip(clip);
  gen3::PartClock part;
  gen3::reset_part(kit, part, 0, 0);
  for (int32_t now = 0; now <= ms; ++now) gen3::run_part(kit, part, 0, now, 1.0f);
  out.from = part.before;
  out.to = part.frame;
  out.part = 1.0f - part.back;
  return out;
}

void add_rtcw_model(const gen3::LodModel& model, const morph::FramePair& frames,
                    const morph::TagPose& at, std::string_view part, RtcwPosedFigure* out,
                    const morph::SkinFile* skin) {
  add_frames(model, frames, at, skin, part, RtcwFigurePose{}, out);
}

void add_rtcw_held(const RtcwFigurePose& pose, const morph::TagPose& at, RtcwPosedFigure* out) {
  if (pose.weapon == nullptr || pose.weapon->gun.levels.empty()) return;
  const RtcwHeldWeapon& w = *pose.weapon;
  const morph::FramePair rest{};
  add_frames(w.gun, rest, at, nullptr, "weapon", pose, out);
  if (!w.barrel.levels.empty())
    add_frames(w.barrel, rest, rolled_tag(w.gun, "tag_barrel", at, pose.barrel_roll), nullptr,
               "barrel", pose, out);
  const Place muzzle = rolled_tag(w.gun, "tag_flash", at, pose.flash_roll);
  out->has_muzzle = true;
  std::copy_n(muzzle.origin.begin(), 3, out->muzzle);
  if (pose.flash && !w.flash.levels.empty())
    add_frames(w.flash, rest, muzzle, nullptr, "flash", pose, out);
}

void pose_rtcw_figure(const RtcwFigure& f, const RtcwFigurePose& pose, RtcwPosedFigure* out) {
  out->meshes.clear();
  out->has_muzzle = false;
  out->feet = {};
  const Frame fr = stand(f, pose);
  const morph::FramePair rest{};
  if (pose.feet != nullptr)
    out->feet = f.files.skeletal ? rtcw_feet_in(*pose.feet, fr.bones, fr.legs)
                                 : rtcw_feet_in(*pose.feet, f.legs, fr.legs_frames, fr.legs);
  if (f.files.skeletal) {
    add_body(f, fr, pose, out);
  } else if (!f.legs.levels.empty() && !f.torso.levels.empty()) {
    add_frames(f.legs, fr.legs_frames, fr.legs, &f.legs_skin, "legs", pose, out);
    add_frames(f.torso, fr.torso_frames, fr.torso, &f.torso_skin, "torso", pose, out);
  }
  add_frames(f.head.model, pose.head_frames, fr.head, f.head.has_skin ? &f.head.skin : nullptr,
             "head", pose, out);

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
    if (hung.model.levels.empty() || (pose.bare && i == size_t(RtcwAcc::kHat))) continue;
    const Hang& h = kHang[i];
    Place at;
    if (h.parent == 2) {
      at = tag_of(f.head.model, h.tag, pose.head_frames, fr.head);
    } else if (f.files.skeletal) {
      at = body_tag(f, fr, h.tag);
    } else if (h.parent == 0) {
      at = tag_of(f.legs, h.tag, fr.legs_frames, fr.legs);
    } else {
      at = tag_of(f.torso, h.tag, fr.torso_frames, fr.torso);
    }
    add_frames(hung.model, rest, at, hung.has_skin ? &hung.skin : nullptr, h.tag, pose, out);
  }
  if (pose.weapon != nullptr) add_weapon(f, fr, pose, out);
  if (pose.armour != nullptr) add_armour(f, fr, pose, out);
  if (!f.spinner.levels.empty()) add_spinner(f, fr, pose, out);
}

std::vector<RtcwJointAt> rtcw_figure_joints(const RtcwFigure& f, const RtcwFigurePose& pose,
                                            std::span<const std::string_view> tags) {
  const Frame fr = stand(f, pose);
  std::vector<RtcwJointAt> out;
  for (const std::string_view name : tags) {
    morph::TagPose tag;
    const Place* on = nullptr;
    if (f.files.skeletal) {
      if (morph::bone_tag(f.body, fr.bones, name, 0, &tag) >= 0) on = &fr.legs;
    } else {
      const auto has = [&](const gen3::LodModel& part, const morph::FramePair& at) {
        return !part.levels.empty() &&
               morph::tag_between(part.levels[0], name, at.from, at.to, at.part, &tag);
      };
      if (has(f.torso, fr.torso_frames)) {
        on = &fr.torso;
      } else if (has(f.legs, fr.legs_frames)) {
        on = &fr.legs;
      }
    }
    if (on == nullptr && !f.head.model.levels.empty() &&
        morph::tag_between(f.head.model.levels[0], name, pose.head_frames.from, pose.head_frames.to,
                           pose.head_frames.part, &tag))
      on = &fr.head;
    RtcwJointAt& joint = out.emplace_back();
    if (on == nullptr) continue;
    const Place at = morph::hung_on(*on, tag);
    joint.has = true;
    std::copy_n(at.origin.begin(), 3, joint.at);
    joint.axes = at.axis;
  }
  return out;
}

}  // namespace ge::classic
