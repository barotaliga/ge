// Tests: Return to Castle Wolfenstein's character files (games/shooters_edge/games/rtcw/defs/
// rtcw_figure_files.hpp). A skeletal figure from its body skin, a figure in two halves, the head
// and its hat and mouths, accessories through their own skins, the scale's two decimals, the
// loper's upper skin with no surfaces, the fallbacks, path cuts and the gibs list. The game's 34
// shipped characters were opened over the real packs with every skin they ship.
//
// ge:summary Tests of Return to Castle Wolfenstein's character files (skins, models, accessories)
// ge:keywords rtcw figure character skin md3-part skeletal accessory playerscale gibs fallback
// ge:skill classic testing
// test-links: ge_classic
#include <map>
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_files.hpp"

using namespace ge::classic;

namespace {

constexpr RtcwRelease kSp = RtcwRelease::kSingle;

// A pretend pack: skins by path and the model paths that open.
struct Pack {
  std::map<std::string, RtcwSkinView> skins;
  std::set<std::string> models;

  RtcwSkinView& skin(const std::string& p, int surfaces = 1) {
    RtcwSkinView& v = skins[p];
    v.surfaces = surfaces;
    return v;
  }
  RtcwFigureLookup look() const {
    return {[this](std::string_view p, RtcwSkinView* out) {
              const auto it = skins.find(std::string(p));
              if (it == skins.end()) return false;
              *out = it->second;
              return true;
            },
            [this](std::string_view p) { return models.count(std::string(p)) > 0; }};
  }
};

const std::string kDir = "models/players/";

void add_head(Pack& pack, const std::string& model, const std::string& head_skin) {
  pack.skin(kDir + model + "/head_" + head_skin + ".skin");
  pack.models.insert(kDir + model + "/head.md3");
}

RtcwFigureFiles open_ok(const Pack& pack, std::string_view model, std::string_view skin,
                        std::string_view head,
                        RtcwFigureFallback fallback = RtcwFigureFallback::kSinglePlayer,
                        RtcwRelease release = kSp) {
  RtcwFigureFiles files;
  std::string why;
  CHECK_MSG(open_rtcw_figure(pack.look(), model, skin, head, fallback, release, &files, &why), why);
  return files;
}

}  // namespace

TEST(rtcw_figure_skeletal_from_its_body_skin) {
  Pack pack;
  add_head(pack, "bj2", "default");
  RtcwSkinView& body = pack.skin(kDir + "bj2/body_default.skin");
  body.scale = 1.126f;
  body.models = {{"MD3_BELTR", "holster"}, {"md3_back", "pack.md3"}};
  pack.models.insert(kDir + "bj2/body.mds");
  pack.skin(kDir + "bj2/holster.skin").models = {{"md3_part", "holster_a.md3"}};
  pack.models.insert(kDir + "bj2/acc/holster_a.md3");
  pack.models.insert(kDir + "bj2/pack.md3");

  const RtcwFigureFiles f = open_ok(pack, "bj2", "default", "default");
  CHECK(f.skeletal);
  CHECK(f.legs_skin == kDir + "bj2/body_default.skin");
  CHECK(f.torso_skin == f.legs_skin);
  CHECK(f.legs_model == kDir + "bj2/body.mds");
  CHECK(f.torso_model == f.legs_model);
  CHECK(f.head_mesh == kDir + "bj2/head.md3");
  // One number for all three axes, through two decimals.
  CHECK(f.scale[0] == 1.13f);
  CHECK(f.scale[2] == 1.13f);
  // `md3_beltr` fills the left belt slot; its skin's part sits in acc/.
  const RtcwPiece& belt = f.acc[static_cast<int>(RtcwAcc::kBeltLeft)];
  CHECK(belt.skin == kDir + "bj2/holster.skin");
  CHECK(belt.model == kDir + "bj2/acc/holster_a.md3");
  // A value holding `.md3` is the model, with no skin; the body skin is the torso's too.
  const RtcwPiece& back = f.acc[static_cast<int>(RtcwAcc::kBack)];
  CHECK(back.skin == "");
  CHECK(back.model == kDir + "bj2/pack.md3");
  CHECK(f.anim_table == kDir + "bj2/wolfanim.cfg");
  CHECK(f.gibs == kDir + "bj2/gibs.cfg");
}

TEST(rtcw_figure_in_two_halves_and_the_head_pieces) {
  Pack pack;
  RtcwSkinView& head = pack.skin(kDir + "loper/head_red.skin");
  head.models = {{"md3_part", "skull.md3"}, {"md3_hat", "horn"}, {"md3_hat3", "jaw"}};
  pack.models.insert(kDir + "loper/skull.md3");
  pack.models.insert(kDir + "loper/horn.md3");  // no skin: `<model>/<value>.md3`
  pack.skin(kDir + "loper/lower_red.skin");
  // The loper's upper skin registers with no surfaces.
  pack.skin(kDir + "loper/upper_red.skin", 0).models = {
      {"md3_part", "spin.md3"}, {"md3_animscript2", "a.md3"}, {"md3_animscript5", "b.md3"}};
  pack.models.insert(kDir + "loper/lower.md3");
  pack.models.insert(kDir + "loper/spin.md3");
  pack.models.insert(kDir + "loper/b.md3");

  const RtcwFigureFiles f = open_ok(pack, "loper", "red", "red");
  CHECK(!f.skeletal);
  CHECK(f.legs_model == kDir + "loper/lower.md3");
  CHECK(f.torso_model == kDir + "loper/spin.md3");
  CHECK(f.head_mesh == kDir + "loper/skull.md3");
  CHECK(f.acc[static_cast<int>(RtcwAcc::kHat)].model == kDir + "loper/horn.md3");
  // `md3_hat3` is the second mouth; its model is missing, so the piece holds no model.
  CHECK(f.acc[static_cast<int>(RtcwAcc::kMouth3)].model == "");
  CHECK(f.acc[static_cast<int>(RtcwAcc::kMouth2)].model == "");
  // The last script part the torso skin names wins.
  CHECK(f.script_part.model == kDir + "loper/b.md3");
  CHECK(f.scale[1] == 0.0f);
  // Another figure's upper skin with no surfaces does not register.
  CHECK(!rtcw_skin_registers(kDir + "bj2/upper_red.skin", RtcwSkinView{}));
}

TEST(rtcw_figure_fallbacks_follow_the_game) {
  Pack pack;
  add_head(pack, "guard", "default");
  add_head(pack, "bj2", "default");
  pack.skin(kDir + "bj2/body_default.skin");
  pack.skin(kDir + "bj2/body_blue.skin");
  pack.models.insert(kDir + "bj2/body.mds");
  pack.skin(kDir + "guard/body_default.skin");
  pack.models.insert(kDir + "guard/body.mds");

  // Single player: a missing head skin falls back to `default`; a missing body skin keeps the
  // model with the skin `default`.
  RtcwFigureFiles f = open_ok(pack, "guard", "blue", "angry");
  CHECK(f.head_skin == "default");
  CHECK(f.model == "guard");
  CHECK(f.skin == "default");
  // A team game keeps the skin and takes the default model; the animation files stay the
  // figure's own.
  f = open_ok(pack, "guard", "blue", "default", RtcwFigureFallback::kTeam);
  CHECK(f.model == "bj2");
  CHECK(f.skin == "blue");
  CHECK(f.anim_table == kDir + "guard/wolfanim.cfg");
  // Anything else takes the default model, skin and head.
  f = open_ok(pack, "guard", "blue", "default", RtcwFigureFallback::kOther);
  CHECK(f.model == "bj2");
  CHECK(f.skin == "default");
  CHECK(f.head_model == "bj2");
  // A head that fails twice skips the body and, in single player, goes to the defaults.
  f = open_ok(pack, "nobody", "default", "default");
  CHECK(f.model == "bj2");
  CHECK(f.head_model == "bj2");
  // The multiplayer release's default model is another.
  CHECK(rtcw_default_model(RtcwRelease::kMulti) == "multi");
  // When the fallback fails too, the figure is refused with what failed.
  RtcwFigureFiles none;
  std::string why;
  CHECK(!open_rtcw_figure(pack.look(), "guard", "blue", "default", RtcwFigureFallback::kTeam,
                          RtcwRelease::kMulti, &none, &why));
  CHECK(why.find("multi/blue") != std::string::npos);
}

TEST(rtcw_figure_paths_are_cut_and_gibs_are_listed) {
  Pack pack;
  const std::string longname(60, 'x');
  const std::string cut = (kDir + longname + "/head_default.skin").substr(0, 63);
  // Cut to 63 bytes, every file of a long-named figure comes to the same path.
  pack.skin(cut);
  pack.models.insert(cut);
  const RtcwFigureFiles f = open_ok(pack, longname, "default", "default");
  CHECK(f.head_skin_path == cut);
  CHECK(f.head_skin_path.size() == size_t{63});
  CHECK(f.skeletal);
  CHECK(f.legs_model == cut);

  const auto gibs = rtcw_gib_models("// gibs\nmodels/gibs/a.md3 \"\" models/gibs/b.md3\n");
  CHECK(gibs.size() == size_t{3});
  CHECK(gibs[1].empty());  // a quoted empty word keeps its place
  CHECK(gibs[2] == "models/gibs/b.md3");
  std::string many;
  for (int i = 0; i < 20; ++i) many += "m" + std::to_string(i) + " ";
  CHECK(rtcw_gib_models(many).size() == size_t{16});
}
