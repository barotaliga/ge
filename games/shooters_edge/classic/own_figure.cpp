// ge:summary A built player figure of our own posed into the classic frames, parts, dyes, stand-ins
// ge:keywords own-figure player-model warden make_own_figure own_figure_model dyed_picture frames
// ge:keywords weld source_vertex rest-pose arms head gib
// ge:skill classic morph assets
// ge:test tests/classic_own_figure_test.cpp
#include "shooters_edge/classic/own_figure.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <system_error>
#include <utility>

#include "assets/gltf.hpp"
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

void take_picture(const assets::Image& in, OwnFigure& out) {
  out.picture = in;
  out.marks.assign(size_t(in.width) * size_t(in.height), kOwnPlain);
  for (size_t i = 0; i < out.marks.size(); i++) {
    uint8_t& a = out.picture.rgba[i * 4 + 3];
    const bool dyed = (a & 0xf0) == kOwnShirt || (a & 0xf0) == kOwnPants;
    out.marks[i] = dyed ? a : a == kAlphaGlow ? kOwnGlow : kOwnPlain;
    a = 255;
  }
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
  out->unarmed = mo::keep_vertices(out->body, trunk);
  out->head = fallen_head(out->body, of_head, out->parts.stand);
  take_picture(model.images.front(), *out);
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
  *wears_own = true;
  if (path == "progs/player.mdl") {
    out = figure.body;
    return true;
  }
  if (path == "progs/h_player.mdl") {
    out = figure.head;
    return !out.indices.empty();
  }
  std::string skin_of;
  if (!vwep_stand_in(path, figure.body, figure.parts, open, out, &skin_of)) return false;
  *wears_own = skin_of == "progs/player.mdl";
  return true;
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
    const size_t index = size_t(row * 16 + (row < 8 ? step : 15 - step));
    std::copy_n(&palette[index * 3], 3, &out[i * 4]);
  }
  return out;
}

void halve_own_picture(assets::Image& picture, std::vector<uint8_t>& marks) {
  assets::Image half;
  half.width = std::max(1, picture.width / 2);
  half.height = std::max(1, picture.height / 2);
  half.rgba.resize(size_t(half.width) * size_t(half.height) * 4);
  std::vector<uint8_t> kept(size_t(half.width) * size_t(half.height));
  const auto at = [&](int x, int y) {
    return size_t(std::min(y, picture.height - 1)) * size_t(picture.width) +
           size_t(std::min(x, picture.width - 1));
  };
  for (int y = 0; y < half.height; y++)
    for (int x = 0; x < half.width; x++) {
      const size_t to = size_t(y) * size_t(half.width) + size_t(x);
      const size_t from[4] = {at(2 * x, 2 * y), at(2 * x + 1, 2 * y), at(2 * x, 2 * y + 1),
                              at(2 * x + 1, 2 * y + 1)};
      for (size_t c = 0; c < 4; c++) {
        int sum = 2;
        for (const size_t f : from) sum += picture.rgba[f * 4 + c];
        half.rgba[to * 4 + c] = uint8_t(sum / 4);
      }
      kept[to] = marks[from[0]];
    }
  picture = std::move(half);
  marks = std::move(kept);
}

}  // namespace ge::classic
