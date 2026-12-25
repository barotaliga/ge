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

// Reads the model at `path`. The packs' skin files keep the working name `.md3` for models that
// shipped packed (`.mdc`), so the other kind is tried where the named one is not there.
bool open_hung(const content::SearchPath& files, const std::string& path, Hung& out) {
  std::string at = path;
  std::vector<uint8_t> store;
  if (at.ends_with(".md3") && content::find_file(files, at, store).empty())
    at.replace(at.size() - 4, 4, ".mdc");
  std::string why;
  return content::open_model(files, at, out.opened, why) &&
         out.opened.form == content::ModelForm::morph && !out.opened.morph.frames.empty();
}

// What a skin file hangs on the body besides the head and the weapon, and the tag it hangs from.
struct Worn {
  const char* kind;
  const char* tag;
};
constexpr Worn kWorn[] = {
    {"md3_back", "tag_back"}, {"md3_beltl", "tag_bleft"}, {"md3_beltr", "tag_bright"}};
constexpr const char* kHats[] = {"md3_hat", "md3_hat2"};
constexpr size_t kMostHung = 1 + std::size(kHats) + std::size(kWorn) + 1;

// A clip's name as the table keeps it: the packs' spelling is mixed ("firing_grenadeA").
std::string lowered(std::string name) {
  std::transform(name.begin(), name.end(), name.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  return name;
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
    out.emplace(lowered(std::move(name)), clip);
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
  if (!figure_bones_at(files, folder)) return false;
  // Each run as long as its clip, at most `kMostRunFrames`.
  const auto clips = read_clip_table(text_of(files, std::string(folder) + "wolfanim.cfg"));
  std::vector<FigureRun> runs;
  for (const Run& r : kRuns) {
    const auto clip = clips.find(lowered(r.clip));
    const int n = clip == clips.end() ? 1 : std::min(clip->second.count, kMostRunFrames);
    runs.push_back(
        {.name = r.name, .legs = r.clip, .frames = n, .once = !r.armed, .armed = r.armed});
  }
  return figure_bones(files, {.folder = folder, .skin = skin, .weapon = kGun, .runs = runs}, out,
                      error);
}

bool figure_bones(const content::SearchPath& files, const FigureDress& dress,
                  content::OpenedModel& out, std::string& error) {
  out = {};
  error.clear();
  const std::string dir(dress.folder), look(dress.skin);
  const std::string head_look(dress.head.empty() ? dress.skin : dress.head);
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
  const auto clip_of = [&](std::string_view name) -> const FigureClip* {
    const auto clip = clips.find(lowered(std::string(name)));
    if (clip != clips.end()) return &clip->second;
    error = dir + "wolfanim.cfg names no clip " + std::string(name);
    return nullptr;
  };
  for (const FigureRun& r : dress.runs) {
    const FigureClip* legs = clip_of(r.legs);
    const FigureClip* torso = r.torso.empty() ? legs : clip_of(r.torso);
    if (legs == nullptr || torso == nullptr) return false;
    for (int k = 0; k < r.frames; ++k) {
      const auto at = [&](const FigureClip& c) {
        const int step =
            r.once && r.frames > 1 ? k * (c.count - 1) / (r.frames - 1) : k * c.count / r.frames;
        return std::min(c.first + step, last_frame);
      };
      const int f = at(*legs), g = at(*torso);
      mo::PosedBones bones;
      mo::pose_bones(body, {{f, f, 0}, {g, g, 0}, mo::BonePose{}.torso_axes}, &bones);
      posed.push_back(std::move(bones));
      names.push_back(std::string(r.name) + std::to_string(k + 1));
      armed_frames.push_back(r.armed ? 1 : 0);
    }
  }
  const mo::Model baked = baked_body(body, posed);

  // What hangs on him.
  constexpr mo::SkinRead kModels{.models = true};
  const mo::SkinFile body_skin =
      mo::read_skin_file(text_of(files, dir + "body_" + look + ".skin"), kModels);
  const mo::SkinFile head_skin =
      mo::read_skin_file(text_of(files, dir + "head_" + head_look + ".skin"), kModels);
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
  hung.reserve(kMostHung);  // the head's address is kept while the hats are hung on it
  const auto hang = [&](const std::string& path, std::vector<mo::TagPose> places,
                        const mo::SkinFile* skin) -> const Hung* {
    Hung h;
    if (places.empty() || !open_hung(files, path, h)) return nullptr;
    h.places = std::move(places);
    if (skin != nullptr) {
      h.skin = *skin;
      h.dressed = true;
    }
    hung.push_back(std::move(h));
    return &hung.back();
  };
  // A thing a skin file names: a model, or (no ending) another skin file beside it that names the
  // model and its pictures, both in that file's own folder.
  const auto wear = [&](std::string_view named, std::vector<mo::TagPose> places) {
    const std::string at = dir + std::string(named);
    if (at.find('.', at.rfind('/') + 1) != std::string::npos) {
      hang(at, std::move(places), nullptr);
      return;
    }
    const mo::SkinFile own = mo::read_skin_file(text_of(files, at + ".skin"), kModels);
    const std::string_view model = mo::skin_model(own, "md3_part");
    if (!model.empty())
      hang(at.substr(0, at.rfind('/') + 1) + std::string(model), std::move(places), &own);
  };
  const auto named_by_either = [&](std::string_view kind) {
    const std::string_view name = mo::skin_model(head_skin, kind);
    return name.empty() ? mo::skin_model(body_skin, kind) : name;
  };
  // The head's own skin names it, or the body's does; a figure whose skins name none has the
  // folder's own when its skin has pictures for one (a zombie).
  std::string_view head = named_by_either("md3_part");
  if (head.empty() && !head_skin.pairs.empty()) head = "head.md3";
  if (const Hung* on = hang(dir + std::string(head), on_body("tag_head"), &head_skin);
      on != nullptr) {
    mo::TagPose at_mouth;
    if (mo::tag_between(on->opened.morph, "tag_mouth", 0, 0, 1, &at_mouth)) {
      std::vector<mo::TagPose> places;
      places.reserve(on->places.size());
      for (const mo::TagPose& p : on->places) places.push_back(mo::hung_on(p, at_mouth));
      for (const char* kind : kHats)
        if (const std::string_view hat = named_by_either(kind); !hat.empty()) wear(hat, places);
    }
  }
  for (const Worn& w : kWorn)
    if (const std::string_view named = mo::skin_model(body_skin, w.kind); !named.empty())
      wear(named, on_body(w.tag));
  std::vector<mo::TagPose> gun;
  if (!dress.weapon.empty()) gun = on_body("tag_weapon");
  for (size_t f = 0; f < gun.size(); ++f)
    if (armed_frames[f] == 0) {  // let go: drawn as a point at the hand
      for (auto& axis : gun[f].axis) axis = {0, 0, 0};
    }
  hang(std::string(dress.weapon), std::move(gun), nullptr);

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
