// Quake III Arena's figure built for the player page (q3_figure_turn.hpp): opened once a look,
// posed a step at a time, each part's mesh moved onto its place and joined.
//
// ge:summary Quake III Arena's player-page figure opened, posed, placed and joined into one mesh
// ge:keywords q3-menu player-page turntable q3_built_figure tag_weapon idle pose join_meshes
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/games/q3/menu/q3_figure_turn.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "morph/tags.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/figure_art.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace {

namespace gc = ge::classic;
namespace content = ge::classic::content;

constexpr const char* kHeld = "models/weapons2/machinegun/machinegun.md3";

// What one look keeps between calls.
struct Opened {
  const ge::vfs::SearchPath* files = nullptr;
  std::string model, skin;
  bool ok = false;
  content::SearchPath path;
  content::Q3FigureFiles figure;
  content::Q3Model weapon;
  std::map<std::string, std::optional<ge::ui::Image>, std::less<>> pictures;
  gc::Q3FigureMemory memory;
  int32_t last_ms = -1;
};

Opened& opened() {
  static Opened o;
  return o;
}

void open(Opened& o, const ge::vfs::SearchPath& files, std::string_view model,
          std::string_view skin) {
  o = {};
  o.files = &files;
  o.model = model;
  o.skin = skin;
  o.path.vfs = files;
  o.path.loose_first = false;
  content::Q3FigureAsk ask;
  ask.model = o.model;
  ask.skin = o.skin.empty() ? "default" : o.skin;
  ask.head_skin = ask.skin;
  bool stood_in = false;
  std::string error;
  o.ok = content::open_q3_figure_or_default(o.path, ask, o.figure, &stood_in, error) &&
         !o.figure.legs.levels.empty() && !o.figure.torso.levels.empty() &&
         !o.figure.head.levels.empty();
  std::string why;
  if (o.ok && !content::open_q3_model(o.path, kHeld, o.weapon, why)) o.weapon = {};
}

// A part's mesh moved onto `at`: each point along the place's axes from its origin.
ge::overview::Mesh placed(const gc::content::Q3Model& part, int frame,
                          const ge::morph::SkinFile* skin, const ge::morph::TagPose& at,
                          const gc::MaterialPicture& picture) {
  ge::overview::Mesh m = gc::skinned_mesh(part.levels[0], frame, skin, picture);
  for (size_t i = 0; i + 2 < m.pos.size(); i += 3) {
    const float x = m.pos[i], y = m.pos[i + 1], z = m.pos[i + 2];
    for (size_t k = 0; k < 3; ++k)
      m.pos[i + k] = at.origin[k] + at.axis[0][k] * x + at.axis[1][k] * y + at.axis[2][k] * z;
  }
  return m;
}

}  // namespace

bool q3_built_figure(const ge::vfs::SearchPath& files, std::string_view model,
                     std::string_view skin, double time_s, ge::overview::Mesh& out) {
  Opened& o = opened();
  if (o.files != &files || o.model != model || o.skin != skin) open(o, files, model, skin);
  if (!o.ok) return false;
  const auto now_ms = static_cast<int32_t>(time_s * 1000.0);
  if (now_ms < o.last_ms) {
    o.memory = {};
    o.last_ms = -1;
  }
  gc::Q3FigureInput in;
  in.now_ms = now_ms;
  in.frame_ms = o.last_ms < 0 ? 0 : now_ms - o.last_ms;
  o.last_ms = now_ms;
  const gc::Q3FigurePose pose = gc::q3_pose_figure(o.figure.table, in, o.memory);
  const gc::Q3FigurePlaces at =
      gc::q3_place_figure(pose, o.figure.legs.levels[0], o.figure.torso.levels[0], {0, 0, 0});
  const gc::MaterialPicture picture = [&o](std::string_view material) -> const ge::ui::Image* {
    auto found = o.pictures.find(material);
    if (found == o.pictures.end()) {
      const FindFile find = [&o](std::string_view path, std::vector<uint8_t>& store) {
        return content::find_file(o.path, path, store);
      };
      found = o.pictures.emplace(std::string(material), q3_picture(find, material)).first;
    }
    return found->second ? &*found->second : nullptr;
  };
  const auto skin_of = [](const ge::morph::SkinFile& s) { return s.pairs.empty() ? nullptr : &s; };
  out = placed(o.figure.legs, pose.legs_frame, skin_of(o.figure.legs_skin), at.legs, picture);
  gc::join_meshes(out, placed(o.figure.torso, pose.torso_frame, skin_of(o.figure.torso_skin),
                              at.torso, picture));
  gc::join_meshes(out, placed(o.figure.head, 0, skin_of(o.figure.head_skin), at.head, picture));
  ge::morph::TagPose hand;
  if (!o.weapon.levels.empty() &&
      ge::morph::tag_between(o.figure.torso.levels[0], "tag_weapon", pose.torso_frame,
                             pose.torso_frame, 1.0f, &hand))
    gc::join_meshes(out, placed(o.weapon, 0, nullptr, ge::morph::hung_on(at.torso, hand), picture));
  return !out.idx.empty();
}

}  // namespace shooters_edge::menu
