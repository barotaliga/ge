// A player figure of our own read from its built .glb (own_figure.hpp).
// voice: agent (a figure file's faults: whoever builds the figure reads them in the log and the
// tests; a player only sees the game's own figure drawn instead)
//
// ge:summary A built player figure of our own posed into the classic frames, parts, dyes, stand-ins
// ge:keywords own-figure player-model warden make_own_figure own_figure_model dyed_picture frames
// ge:keywords weld source_vertex rest-pose arms head gib
// ge:skill classic morph assets
// ge:test tests/classic_own_figure_test.cpp
#include "shooters_edge/classic/own_figure.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <system_error>
#include <utility>

#include "assets/gltf.hpp"
#include "assets/pose.hpp"
#include "morph/carry.hpp"
#include "morph/skeletal.hpp"

namespace ge::classic {

namespace mo = ge::morph;

namespace {

constexpr int kBody = 0, kGun = 1, kAxe = 2;
constexpr uint8_t kAlphaGlow = 254;
constexpr double kHeadTip = 0.6;  // rad: how far a fallen head lies over on its side

// The joint that holds each vertex the most, by name, in the meshes' order.
std::vector<std::string_view> holders(const assets::Model& m) {
  std::vector<std::string_view> out;
  for (const assets::Mesh& mesh : m.meshes)
    for (size_t v = 0; v < mesh.vertex_count(); v++) {
      const size_t at = v * assets::kJointsPerVertex;
      size_t best = 0;
      for (size_t k = 1; k < assets::kJointsPerVertex; k++)
        if (mesh.weights[at + k] > mesh.weights[at + best]) best = k;
      out.push_back(m.joints[mesh.joints[at + best]].name);
    }
  return out;
}

// Vertices that lie on one place of the bind pose are one source vertex, so the light runs
// smoothly over the picture's cuts; the meshes stay apart.
void weld(const assets::Model& m, mo::Model& out) {
  std::map<std::array<float, 4>, int> at;
  out.source_vertex.clear();
  float mesh_id = 0;
  for (const assets::Mesh& mesh : m.meshes) {
    for (size_t v = 0; v < mesh.vertex_count(); v++) {
      const float* p = &mesh.positions[v * 3];
      const auto [found, fresh] =
          at.try_emplace({p[0], p[1], p[2], mesh_id}, static_cast<int>(at.size()));
      out.source_vertex.push_back(found->second);
    }
    mesh_id++;
  }
}

void bound(mo::Frame& f) {
  f.min = {1e30f, 1e30f, 1e30f};
  f.max = {-1e30f, -1e30f, -1e30f};
  for (size_t i = 0; i < f.positions.size(); i++) {
    f.min[i % 3] = std::min(f.min[i % 3], f.positions[i]);
    f.max[i % 3] = std::max(f.max[i % 3], f.positions[i]);
  }
}

// The baked clips' frames in the game's order and numbered from 1, each alone, the soles on the
// hull's floor.
bool lay_frames(mo::Model& m, std::string* error) {
  std::map<std::string, size_t, std::less<>> by_name;
  for (size_t i = 0; i < m.frames.size(); i++) by_name.emplace(m.frames[i].name, i);
  std::vector<mo::Frame> laid;
  for (const FrameFamily& family : kOwnFamilies) {
    const std::string stem(family.name);
    int have = 0;
    while (by_name.contains(stem + std::to_string(have))) have++;
    if (have != family.count) {
      *error = "its clip " + stem + " holds " + std::to_string(have) + " frames, not " +
               std::to_string(family.count) + "; next: key one pose a tenth of a second, as " +
               "content/players/SPEC.md lists them";
      return false;
    }
    for (int k = 0; k < have; k++) {
      mo::Frame f = std::move(m.frames[by_name.at(stem + std::to_string(k))]);
      f.name = stem + std::to_string(k + 1);
      f.group = static_cast<int>(laid.size());
      f.interval = 0;
      for (size_t v = 2; v < f.positions.size(); v += 3)
        f.positions[v] += static_cast<float>(kOwnFloor);
      bound(f);
      laid.push_back(std::move(f));
    }
  }
  m.frames = std::move(laid);
  return true;
}

// Where a joint of the skeleton is: the start of the bone `bone`, `out_m` metres past it (away from
// the start of the bone `from`, as the figure is bound), moving with `bone`.
struct JointRow {
  std::string_view bone, from;
  double out_m;
};
constexpr JointRow kJoints[size_t(OwnJoint::count)] = {
    {"pelvis", "", 0},          {"spine", "", 0},   {"neck", "", 0},    {"head", "", 0},
    {"head", "neck", 0.2},  // the crown: straight up off the neck
    {"thigh_r", "", 0},         {"shin_r", "", 0},  {"foot_r", "", 0},  {"thigh_l", "", 0},
    {"shin_l", "", 0},          {"foot_l", "", 0},  {"upper_r", "", 0}, {"fore_r", "", 0},
    {"hand_r", "fore_r", 0.08}, {"upper_l", "", 0}, {"fore_l", "", 0},  {"hand_l", "fore_l", 0.08},
};

// The limb a bone belongs to.
OwnLimb limb_of(std::string_view bone) {
  const bool right = bone.ends_with("_r");
  if (bone == "head" || bone == "neck") return OwnLimb::head;
  if (bone == "spine" || bone == "chest" || bone.starts_with("pauld")) return OwnLimb::chest;
  if (bone.starts_with("thigh")) return right ? OwnLimb::thigh_r : OwnLimb::thigh_l;
  if (bone.starts_with("shin") || bone.starts_with("foot"))
    return right ? OwnLimb::shin_r : OwnLimb::shin_l;
  if (bone.starts_with("upper")) return right ? OwnLimb::upper_r : OwnLimb::upper_l;
  if (bone.starts_with("fore") || bone.starts_with("hand"))
    return right ? OwnLimb::fore_r : OwnLimb::fore_l;
  return OwnLimb::pelvis;  // the belt's plates and cloth
}

// The skeleton's joints in every frame, posed as `mo::bake_skeletal` poses the skin.
bool take_skeleton(const assets::Model& m, OwnSkeleton& out, std::string* error) {
  std::array<size_t, size_t(OwnJoint::count)> bone{};
  std::array<std::array<float, 3>, size_t(OwnJoint::count)> bound_at{};
  const auto index = [&](std::string_view name) {
    size_t i = 0;
    while (i < m.joints.size() && m.joints[i].name != name) i++;
    return i;
  };
  const auto start = [&](size_t joint) {
    const float zero[3] = {0, 0, 0};
    std::array<float, 3> at{};
    assets::transform_point(assets::invert(m.joints[joint].inverse_bind), zero, at.data());
    return at;
  };
  for (size_t j = 0; j < bone.size(); j++) {
    bone[j] = index(kJoints[j].bone);
    if (bone[j] >= m.joints.size()) {
      *error = "no bone named " + std::string(kJoints[j].bone) +
               "; next: name the skeleton's bones as content/players/SPEC.md lists them";
      return false;
    }
    bound_at[j] = start(bone[j]);
    const size_t from = kJoints[j].from.empty() ? m.joints.size() : index(kJoints[j].from);
    if (from >= m.joints.size()) continue;
    const std::array<float, 3> a = start(from);
    std::array<float, 3>& p = bound_at[j];
    float len = 0;
    for (size_t c = 0; c < 3; c++) len += (p[c] - a[c]) * (p[c] - a[c]);
    const float k = len > 0 ? float(kJoints[j].out_m) / std::sqrt(len) : 0;
    for (size_t c = 0; c < 3; c++) p[c] += (p[c] - a[c]) * k;
  }
  std::vector<assets::Trs> local(m.joints.size());
  std::vector<assets::Affine> global(m.joints.size()), palette(m.joints.size());
  for (const FrameFamily& family : kOwnFamilies) {
    const assets::Clip* clip = nullptr;
    for (const assets::Clip& c : m.clips)
      if (c.name == family.name) clip = &c;
    if (clip == nullptr) {
      *error = "no clip named " + std::string(family.name);
      return false;
    }
    for (int k = 0; k < family.count; k++) {
      assets::sample_clip(m, *clip, std::min(clip->duration_s(), k / kOwnFps), false, local);
      assets::pose_globals(m, local, global);
      assets::skin_palette(m, global, palette);
      OwnSkeleton::Pose& pose = out.frames.emplace_back();
      for (size_t j = 0; j < bone.size(); j++) {
        float p[3];
        assets::transform_point(palette[bone[j]], bound_at[j].data(), p);
        // The engine's frame into the game's, as the skin's bake turns it.
        pose[j] = {float(double(p[2]) * kOwnUnitsAMetre), float(-double(p[0]) * kOwnUnitsAMetre),
                   float(double(p[1]) * kOwnUnitsAMetre + kOwnFloor)};
      }
    }
  }
  return true;
}

// `from` halved a side: each texel the four's colour in the kind (plain, glowing, a dye) most of
// them are, its step theirs. A texel nothing reads (`used` 0) counts for nothing, so a chart's edge
// keeps its colour. `used` is halved with it.
OwnPicture halved(const OwnPicture& from, std::vector<uint8_t>& used) {
  OwnPicture to;
  const int w = from.image.width, h = from.image.height;
  to.image.width = std::max(1, w / 2);
  to.image.height = std::max(1, h / 2);
  const size_t n = size_t(to.image.width) * size_t(to.image.height);
  to.image.rgba.assign(n * 4, 255);
  to.marks.assign(n, kOwnPlain);
  std::vector<uint8_t> kept(n, 0);
  const auto kind = [](uint8_t mark) { return mark >= kOwnShirt ? mark & 0xf0 : int(mark); };
  for (size_t i = 0; i < n; i++) {
    const int x = int(i % size_t(to.image.width)) * 2, y = int(i / size_t(to.image.width)) * 2;
    std::array<size_t, 4> four{};
    for (int k = 0; k < 4; k++)
      four[size_t(k)] =
          size_t(std::min(y + k / 2, h - 1)) * size_t(w) + size_t(std::min(x + k % 2, w - 1));
    int most = 0, of = kOwnPlain;
    for (const size_t f : four) {
      if (used[f] == 0) continue;
      const auto same = int(std::count_if(four.begin(), four.end(), [&](size_t g) {
        return used[g] != 0 && kind(from.marks[g]) == kind(from.marks[f]);
      }));
      if (same > most) most = same, of = kind(from.marks[f]);
    }
    std::array<int, 4> sum{};  // red, green, blue, the step
    for (const size_t f : four) {
      if (most > 0 && (used[f] == 0 || kind(from.marks[f]) != of)) continue;
      for (size_t c = 0; c < 3; c++) sum[c] += from.image.rgba[f * 4 + c];
      sum[3] += of >= kOwnShirt ? from.marks[f] & 15 : 0;
    }
    const int share = most > 0 ? most : 4;
    for (size_t c = 0; c < 3; c++) to.image.rgba[i * 4 + c] = uint8_t((sum[c] + share / 2) / share);
    to.marks[i] = uint8_t(of + (sum[3] + share / 2) / share);
    kept[i] = most > 0 ? 1 : 0;
  }
  used = std::move(kept);
  return to;
}

void take_picture(const assets::Image& in, OwnFigure& out) {
  out.picture = in;
  const size_t n = size_t(in.width) * size_t(in.height);
  out.marks.assign(n, kOwnPlain);
  std::vector<uint8_t> used(n, 1);
  for (size_t i = 0; i < n; i++) {
    uint8_t& a = out.picture.rgba[i * 4 + 3];
    const bool dyed = (a & 0xf0) == kOwnShirt || (a & 0xf0) == kOwnPants;
    out.marks[i] = dyed ? a : a == kAlphaGlow ? kOwnGlow : kOwnPlain;
    used[i] = a != 0 ? 1 : 0;
    a = 255;
  }
  OwnPicture whole{out.picture, out.marks};
  for (size_t k = 0; k < kOwnSmaller; k++)
    out.smaller[k] = halved(k == 0 ? whole : out.smaller[k - 1], used);
}

// How many of the picture's texels a metre of the standing figure's skin takes, on the whole.
double texels_over(const OwnFigure& f) {
  const std::vector<float>& at = f.body.frames[f.parts.stand].positions;
  double texels = 0, area = 0;
  for (size_t t = 0; t + 2 < f.body.indices.size(); t += 3) {
    std::array<std::array<double, 3>, 2> side{};
    std::array<std::array<double, 2>, 2> flat{};
    const size_t o = f.body.indices[t];
    for (size_t e = 0; e < 2; e++) {
      const size_t v = f.body.indices[t + e + 1];
      for (size_t c = 0; c < 3; c++)
        side[e][c] = double(at[v * 3 + c] - at[o * 3 + c]) / kOwnUnitsAMetre;
      flat[e][0] = double(f.body.st[v * 2] - f.body.st[o * 2]) * f.picture.width;
      flat[e][1] = double(f.body.st[v * 2 + 1] - f.body.st[o * 2 + 1]) * f.picture.height;
    }
    const double x = side[0][1] * side[1][2] - side[0][2] * side[1][1];
    const double y = side[0][2] * side[1][0] - side[0][0] * side[1][2];
    const double z = side[0][0] * side[1][1] - side[0][1] * side[1][0];
    area += std::sqrt(x * x + y * y + z * z);
    texels += std::abs(flat[0][0] * flat[1][1] - flat[0][1] * flat[1][0]);
  }
  return area > 0 ? std::sqrt(texels / area) : 0;
}

// The head as a gib: its standing frame's, over on its side, its lowest point on the floor.
mo::Model fallen_head(const mo::Model& figure, const std::vector<bool>& of_head, size_t stand) {
  mo::Model one = figure;
  one.frames = {figure.frames[stand]};
  mo::Model head = mo::keep_vertices(one, of_head);
  if (head.frames.empty() || head.frames[0].positions.empty()) return head;
  mo::Frame& f = head.frames[0];
  f.name = "head";
  f.group = 0;
  bound(f);
  const float cx = (f.min[0] + f.max[0]) / 2, cy = (f.min[1] + f.max[1]) / 2;
  const auto c = static_cast<float>(std::cos(kHeadTip)), s = static_cast<float>(std::sin(kHeadTip));
  float low = 1e30f;
  for (size_t v = 0; v < f.positions.size(); v += 3) {
    float* p = &f.positions[v];
    const float y = p[1] - cy, z = p[2];
    p[0] -= cx;
    p[1] = y * c - z * s;
    p[2] = y * s + z * c;
    low = std::min(low, p[2]);
  }
  bound(f);
  const float mid = (f.min[1] + f.max[1]) / 2;
  for (size_t v = 0; v < f.positions.size(); v += 3) {
    f.positions[v + 1] -= mid;
    f.positions[v + 2] -= low;
  }
  bound(f);
  return head;
}

std::string figure_path(std::string_view name) {
  const std::string n(name);
  std::error_code ec;
  for (const std::string& dir :
       {std::string("games/shooters_edge/content/players"), std::string(SE_PLAYERS_DIR)}) {
    std::string path = dir;
    path.append("/").append(n).append("/").append(n).append(".glb");
    if (std::filesystem::is_regular_file(path, ec)) return path;
  }
  return "";
}

}  // namespace

bool make_own_figure(const assets::Model& model, std::string_view name, OwnFigure* out,
                     std::string* error) {
  *out = {};
  const auto fail = [&](const std::string& why) {
    *error = "the player model " + std::string(name) + ": " + why;
    return false;
  };
  if (model.images.empty())
    return fail("no picture in it; next: export it with its base colour texture embedded");
  out->name = name;
  const mo::BakeOptions bake{.fps = kOwnFps, .metres = 1 / kOwnUnitsAMetre};
  std::string why;
  if (!mo::bake_skeletal(model, name, bake, &out->body, &why)) return fail(why);
  if (!lay_frames(out->body, &why)) return fail(why);
  weld(model, out->body);

  std::vector<int>& piece = out->parts.piece_of;
  bool gun = false, axe = false;
  for (const assets::Mesh& mesh : model.meshes) {
    const int p = mesh.name == "gun" ? kGun : mesh.name == "axe" ? kAxe : kBody;
    gun = gun || p == kGun;
    axe = axe || p == kAxe;
    piece.insert(piece.end(), mesh.vertex_count(), p);
  }
  if (!gun || !axe) return fail("no mesh named gun or axe; next: name what its hands hold");
  out->parts.gun = kGun;
  out->parts.axe = kAxe;
  size_t first = 0;
  for (const FrameFamily& family : kOwnFamilies) {
    if (family.name == "stand") break;
    first += size_t(family.count);
  }
  out->parts.stand = first;

  const std::vector<std::string_view> held_by = holders(model);
  std::vector<bool> trunk(piece.size()), of_head(piece.size());
  for (size_t v = 0; v < piece.size(); v++) {
    if (piece[v] != kBody) continue;
    const std::string_view bone = held_by[v];
    if (bone == "hand_r") out->parts.rear_hand.push_back(uint32_t(v));
    if (bone == "hand_l") out->parts.front_hand.push_back(uint32_t(v));
    of_head[v] = bone == "head";
    trunk[v] = !bone.starts_with("hand") && !bone.starts_with("fore") &&
               !bone.starts_with("upper") && !bone.starts_with("pauld");
  }
  if (out->parts.rear_hand.empty() || out->parts.front_hand.empty())
    return fail("nothing held by hand_r or hand_l; next: weight the hands to those bones");
  for (size_t v = 0; v < piece.size(); v++)
    out->skeleton.limbs.push_back(piece[v] == kBody ? limb_of(held_by[v]) : OwnLimb::pelvis);
  if (!take_skeleton(model, out->skeleton, &why)) return fail(why);
  out->unarmed = mo::keep_vertices(out->body, trunk);
  out->head = fallen_head(out->body, of_head, out->parts.stand);
  take_picture(model.images.front(), *out);
  out->texels_a_metre = texels_over(*out);
  return true;
}

const OwnFigure* own_figure(std::string_view name, std::string* error) {
  if (name.empty() || name == "classic") return nullptr;
  // Read once a run, on whichever thread reads the first map: a world's read and the menu's page
  // may ask at once.
  static std::mutex guard;
  static std::map<std::string, std::unique_ptr<const OwnFigure>, std::less<>> kept;
  static std::map<std::string, std::string, std::less<>> faults;
  const std::lock_guard<std::mutex> lock(guard);
  if (const auto it = kept.find(name); it != kept.end()) return it->second.get();
  if (const auto it = faults.find(name); it != faults.end()) {
    *error = it->second;
    return nullptr;
  }
  const auto fault = [&](std::string why) {
    *error = why;
    faults.emplace(name, std::move(why));
    return nullptr;
  };
  const bool plain = std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
  const std::string path = plain ? figure_path(name) : "";
  if (path.empty()) return fault("there is no player model named " + std::string(name));
  assets::LoadOptions keep;
  keep.keep_textures = true;
  const assets::LoadResult read = assets::load_gltf_file(path, keep);
  if (!read.ok) return fault(path + ": " + read.error);
  auto figure = std::make_unique<OwnFigure>();
  std::string why;
  if (!make_own_figure(read.model, name, figure.get(), &why)) return fault(why);
  return kept.emplace(std::string(name), std::move(figure)).first->second.get();
}

bool own_figure_model(const OwnFigure& figure, std::string_view path, const OpenModel& open,
                      morph::Model& out, bool* wears_own) {
  *wears_own = false;
  if (path == "progs/player.mdl") {
    out = figure.body;
    *wears_own = true;
    return true;
  }
  if (path == "progs/h_player.mdl") {
    out = figure.head;
    *wears_own = !out.indices.empty();
    return *wears_own;
  }
  std::string skin_of;
  if (!vwep_stand_in(path, figure.body, figure.parts, open, out, &skin_of)) return false;
  *wears_own = skin_of == "progs/player.mdl";
  return true;
}

int own_picture_step(double texels_a_metre, double px_a_metre) {
  // A third of a step finer than a texel a pixel: sharper, for a sparkle too faint to see.
  constexpr double kFiner = 1.26;
  int step = 0;
  double texels = texels_a_metre;
  while (step < int(kOwnSmaller) && texels > px_a_metre * kFiner * std::numbers::sqrt2) {
    texels /= 2;
    step++;
  }
  return step;
}

std::vector<uint8_t> dyed_picture(const OwnFigure& figure, std::span<const uint8_t> palette,
                                  int top, int bottom) {
  std::vector<uint8_t> out = figure.picture.rgba;
  if (palette.size() < 768) return out;
  for (size_t i = 0; i < figure.marks.size(); i++) {
    const uint8_t region = figure.marks[i] & 0xc0;
    if (region != kOwnShirt && region != kOwnPants) continue;
    const int row = std::clamp(region == kOwnShirt ? top : bottom, 0, 13);
    const int step = figure.marks[i] & 15;
    // The rows from 8 up are stored bright to dark.
    const int colour = row * 16 + (row < 8 ? step : 15 - step);
    std::copy_n(palette.begin() + ptrdiff_t{colour} * 3, 3, out.begin() + ptrdiff_t(i) * 4);
  }
  return out;
}

}  // namespace ge::classic
