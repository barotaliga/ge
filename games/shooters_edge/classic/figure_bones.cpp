// A figure on bones baked into one model of whole-body runs (figure_bones.hpp).
//
// ge:summary Bakes a soldier's body on bones, his head, helmet, pack and gun into one model's runs
// ge:keywords figure_bones bake runs body-mds wolfanim pose_bones submachine-gun dropped-gun
// ge:skill classic morph
// ge:test tests/classic_figure_bones_test.cpp
#include "shooters_edge/classic/figure_bones.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <sstream>
#include <utility>
#include <vector>

#include "morph/bone_model.hpp"
#include "morph/skin_file.hpp"
#include "morph/tags.hpp"
#include "shooters_edge/classic/figure_parts.hpp"
#include "shooters_edge/classic/held_parts.hpp"

namespace ge::classic {

namespace {

namespace mo = ge::morph;

// A run and the clip that plays it. The gun is let go in a death.
struct Run {
  const char* name;
  const char* clip;
  bool armed;
};
constexpr Run kRuns[] = {
    {"stand", "stand_machinegun", true},     {"run", "alert_run_2h", true},
    {"attack", "firing_machinegun", true},   {"jump", "jump_1step_2h", true},
    {"deatha", "death_machinegun_1", false}, {"deathb", "death_rifle_head_2", false},
    {"deathc", "death_gut", false},
};

constexpr std::string_view kGun = "models/weapons2/thompson/thompson.mdc";

std::string text_of(const content::SearchPath& files, const std::string& path) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, path, store);
  return {bytes.begin(), bytes.end()};
}

// The body on bones as a model of one frame a pose: `at` the body's frame of each.
mo::Model baked_body(const mo::BoneModel& body, const std::vector<mo::PosedBones>& posed) {
  mo::Model m;
  m.frames.resize(posed.size());
  uint32_t vertices = 0;
  for (size_t s = 0; s < body.surfaces.size(); ++s) {
    const mo::BoneModel::Surface& from = body.surfaces[s];
    mo::Surface to;
    to.name = from.name;
    to.first_vertex = vertices;
    to.vertex_count = uint32_t(from.vertices.size());
    to.first_index = uint32_t(m.indices.size());
    to.index_count = uint32_t(from.indices.size());
    for (const uint32_t i : from.indices) m.indices.push_back(vertices + i);
    for (const mo::BoneModel::Vertex& v : from.vertices)
      m.st.insert(m.st.end(), v.st.begin(), v.st.end());
    std::vector<float> positions, normals;
    for (size_t f = 0; f < posed.size(); ++f) {
      mo::pose_surface(body, posed[f], s, from.vertices.size(), &positions, &normals);
      mo::Frame& frame = m.frames[f];
      frame.positions.insert(frame.positions.end(), positions.begin(), positions.end());
      for (size_t v = 0; v + 2 < normals.size(); v += 3)
        frame.packed_normals.push_back(mo::pack_normal(&normals[v]));
    }
    vertices += to.vertex_count;
    m.surfaces.push_back(std::move(to));
  }
  return m;
}

// One of the models hung on the body: read, and where it stands on each frame.
struct Hung {
  content::OpenedModel opened;
  mo::SkinFile skin;
  bool dressed = false;  // by `skin`, else its own pictures
  std::vector<mo::TagPose> places;
};

bool open_hung(const content::SearchPath& files, const std::string& path, Hung& out) {
  std::string why;
  return content::open_model(files, path, out.opened, why) &&
         out.opened.form == content::ModelForm::morph && !out.opened.morph.frames.empty();
}

}  // namespace

std::map<std::string, FigureClip, std::less<>> read_clip_table(std::string_view text) {
  std::map<std::string, FigureClip, std::less<>> out;
  std::istringstream in{std::string(text)};
  for (std::string line; std::getline(in, line);) {
    if (const size_t note = line.find("//"); note != std::string::npos) line.resize(note);
    std::istringstream words(line);
    std::string name;
    FigureClip clip;
    if (!(words >> name >> clip.first >> clip.count) || clip.first < 0 || clip.count < 1) continue;
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    out.emplace(std::move(name), clip);
  }
  return out;
}

bool figure_bones_at(const content::SearchPath& files, std::string_view folder) {
  std::vector<uint8_t> store;
  return !content::find_file(files, std::string(folder) + "body.mds", store).empty();
}

bool figure_bones(const content::SearchPath& files, std::string_view folder, std::string_view skin,
                  content::OpenedModel& out, std::string& error) {
  out = {};
  error.clear();
  const std::string dir(folder), look(skin);
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, dir + "body.mds", store);
  if (bytes.empty()) return false;
  mo::BoneModel body;
  if (!mo::read_bone_model(bytes, dir + "body.mds", &body, &error)) return false;
  const auto clips = read_clip_table(text_of(files, dir + "wolfanim.cfg"));
  const int last_frame = int(body.frames.size()) - 1;

  // The runs' frames of the body, posed.
  std::vector<std::string> names;
  std::vector<mo::PosedBones> posed;
  std::vector<int> armed_frames;  // 1 where he holds the gun
  for (const Run& r : kRuns) {
    const auto clip = clips.find(r.clip);
    if (clip == clips.end()) {
      error = dir + "wolfanim.cfg names no clip " + r.clip;
      return false;
    }
    const int whole = clip->second.count, n = std::min(whole, kMostRunFrames);
    for (int k = 0; k < n; ++k) {
      // A death ends on its last frame, where he lies; a round goes on to its first.
      const int step = r.armed || n < 2 ? k * whole / n : k * (whole - 1) / (n - 1);
      const int f = std::min(clip->second.first + step, last_frame);
      mo::PosedBones bones;
      mo::pose_bones(body, {{f, f, 0}, {f, f, 0}, mo::BonePose{}.torso_axes}, &bones);
      posed.push_back(std::move(bones));
      names.push_back(r.name + std::to_string(k + 1));
      armed_frames.push_back(r.armed ? 1 : 0);
    }
  }
  const mo::Model baked = baked_body(body, posed);

  // What hangs on him.
  constexpr mo::SkinRead kModels{.models = true};
  const mo::SkinFile body_skin =
      mo::read_skin_file(text_of(files, dir + "body_" + look + ".skin"), kModels);
  const mo::SkinFile head_skin =
      mo::read_skin_file(text_of(files, dir + "head_" + look + ".skin"), kModels);
  const auto on_body = [&](std::string_view tag) {
    std::vector<mo::TagPose> places;
    for (const mo::PosedBones& bones : posed) {
      mo::TagPose at;
      if (mo::bone_tag(body, bones, tag, 0, &at) < 0) return std::vector<mo::TagPose>{};
      places.push_back(at);
    }
    return places;
  };
  std::vector<Hung> hung;
  hung.reserve(4);  // the head's address is kept while the hat is hung on it
  const auto hang = [&](const std::string& path, std::vector<mo::TagPose> places,
                        const mo::SkinFile* dress) -> const Hung* {
    Hung h;
    if (places.empty() || !open_hung(files, path, h)) return nullptr;
    h.places = std::move(places);
    if (dress != nullptr) {
      h.skin = *dress;
      h.dressed = true;
    }
    hung.push_back(std::move(h));
    return &hung.back();
  };
  // The head's own skin names it (the match's soldiers); else the body's does.
  std::string_view head = mo::skin_model(head_skin, "md3_part");
  if (head.empty()) head = mo::skin_model(body_skin, "md3_part");
  if (!head.empty())
    if (const Hung* on = hang(dir + std::string(head), on_body("tag_head"), &head_skin);
        on != nullptr) {
      const std::string_view hat = mo::skin_model(head_skin, "md3_hat");
      const std::string_view hat_named = hat.empty() ? mo::skin_model(body_skin, "md3_hat") : hat;
      mo::TagPose at_mouth;
      if (!hat_named.empty() &&
          mo::tag_between(on->opened.morph, "tag_mouth", 0, 0, 1, &at_mouth)) {
        std::vector<mo::TagPose> places;
        places.reserve(on->places.size());
        for (const mo::TagPose& p : on->places) places.push_back(mo::hung_on(p, at_mouth));
        hang(dir + std::string(hat_named), std::move(places), nullptr);
      }
    }
  if (const std::string_view pack = mo::skin_model(body_skin, "md3_back"); !pack.empty())
    hang(dir + std::string(pack), on_body("tag_back"), nullptr);
  std::vector<mo::TagPose> gun = on_body("tag_weapon");
  for (size_t f = 0; f < gun.size(); ++f)
    if (armed_frames[f] == 0) {  // let go: drawn as a point at the hand
      for (auto& axis : gun[f].axis) axis = {0, 0, 0};
    }
  hang(std::string(kGun), std::move(gun), nullptr);

  JoinedPart whole{&baked, &body_skin, {}, {mo::TagPose{}}};
  for (size_t f = 0; f < posed.size(); ++f) whole.frames.push_back(int(f));
  std::vector<JoinedPart> parts{std::move(whole)};
  for (const Hung& h : hung)
    parts.push_back({&h.opened.morph, h.dressed ? &h.skin : nullptr, {0}, h.places});
  if (!join_parts(files, parts, names, out, error)) {
    if (error.empty()) error = "the figure in " + dir + " has no surfaces";
    return false;
  }
  return true;
}

}  // namespace ge::classic
