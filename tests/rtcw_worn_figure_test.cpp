// Another game's figure in a Return to Castle Wolfenstein player's place: which of its frames play
// for what the player does, how large it stands, and what it is dressed in.
//
// ge:summary Tests: worn figures' runs, stances, falls, size, sides, and a three-part one's gun
// ge:keywords rtcw classic-remix cr_player worn-figure frame-run stance death side test
// ge:skill classic render
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_figure.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#endif

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace mo = ge::morph;
using Kind = shooters_edge::models::FrameKind;

namespace {

// A triangle standing on the floor, 56 high; frame n leans n units forward at the top.
ge::gen3::LodModel post(size_t frames, std::vector<std::string> tags = {}) {
  mo::Model m;
  for (size_t n = 0; n < frames; ++n) {
    mo::Frame& f = m.frames.emplace_back();
    f.positions = {0, -4, -24, 0, 4, -24, float(n), 0, 32};
    constexpr float kAhead[3] = {1, 0, 0};
    f.packed_normals.assign(3, mo::pack_normal(kAhead));
    f.tags.resize(tags.size());
  }
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.tag_names = std::move(tags);
  mo::Surface& s = m.surfaces.emplace_back();
  s.name = "worn", s.vertex_count = 3, s.index_count = 3;
  return {.levels = {std::move(m)}};
}

mo::SkinFile skin(std::string material) {
  mo::SkinFile out;
  out.pairs.push_back({"worn", std::move(material)});
  return out;
}

const std::vector<std::string> kNames{
    "axrun1",  "axrun2",  "run1",    "run2",    "stand1",   "axstnd1",  "pain101",  "pain102",
    "deatha1", "deatha2", "deathb1", "deathb2", "nailatt1", "nailatt2", "shotatt1", "crwalk1"};

cl::RtcwWornFigure whole() {
  cl::RtcwWornFigure f;
  f.body = post(kNames.size());
  f.runs = cl::rtcw_worn_runs(kNames);
  f.dress = {skin("own"), skin("red"), skin("blue")};
  return f;
}

// Which frame shows whole: how far the top leans, undoing the size.
struct Watched {
  cl::RtcwWornFigure figure = whole();
  cl::RtcwWornClock clock;
  gc::RtcwFigureTold told;
  gc::RtcwFigurePose pose;
  gc::RtcwPosedFigure out;
  std::string_view stance = "shot";
  int32_t side = 0;
  float frame(cl::RtcwWornDoing does, int32_t now) {
    cl::pose_rtcw_worn(
        figure,
        {.told = &told, .does = does, .pose = &pose, .stance = stance, .side = side, .now_ms = now},
        clock, &out);
    CHECK(out.meshes.size() == 1);
    return out.meshes[0].positions[6] / cl::kRtcwWornScale;
  }
};

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

}  // namespace

TEST(a_figures_frames_are_cut_into_runs_by_name) {
  const auto runs = cl::rtcw_worn_runs(kNames);
  CHECK(runs.size() == 10);
  CHECK(runs[0].stem == "axrun" && runs[0].count == 2 && runs[0].kind == Kind::run);
  CHECK(runs[4].stem == "pain1" && runs[4].first == 6 && runs[4].kind == Kind::pain);
  CHECK(runs[9].stem == "crwalk" && runs[9].crouched && runs[9].kind == Kind::run);
}

TEST(a_weapon_is_held_as_its_name_says) {
  CHECK(cl::rtcw_worn_stance("super nailgun") == "nail");
  CHECK(cl::rtcw_worn_stance("rocket launcher") == "rock");
  CHECK(cl::rtcw_worn_stance("models/weapons2/Knife/knife.md3") == "ax");
  CHECK(cl::rtcw_worn_stance("models/weapons2/tesla/tesla.md3") == "light");
  CHECK(cl::rtcw_worn_stance("railgun") == "shot");
}

TEST(a_side_is_read_off_the_players_own_look) {
  CHECK(cl::rtcw_worn_side("multi_axis/redmedic1/redmedic1") == 1);
  CHECK(cl::rtcw_worn_side("multi/bluesoldier1/bluesoldier1") == 2);
  CHECK(cl::rtcw_worn_side("bj2/default/default") == 0);
}

TEST(what_a_player_does_is_read_off_what_is_told) {
  gc::RtcwFigureTold told;
  gc::RtcwFigureMotion motion;
  gc::RtcwClip clip;
  clip.movetypes = 1U << gc::kRtcwMoveRunBack;
  cl::RtcwWornDoing d = cl::rtcw_worn_doing(told, motion, &clip, 1000);
  CHECK(d.feet == Kind::run && d.backwards && d.acts == Kind::none);
  clip.movetypes = 1U << gc::kRtcwMoveIdle;
  motion.shot_ms = 900, motion.hurt_ms = 950;
  d = cl::rtcw_worn_doing(told, motion, &clip, 1000);
  CHECK(d.feet == Kind::stand && d.acts == Kind::attack);
  CHECK(cl::rtcw_worn_doing(told, motion, &clip, 1400).acts == Kind::none);
  clip.name = "both_jumpup";
  told.dead = true;
  d = cl::rtcw_worn_doing(told, motion, &clip, 1000);
  CHECK(d.feet == Kind::jump && d.acts == Kind::death);
  motion.speed = 200;
  CHECK(cl::rtcw_worn_doing(told, motion, nullptr, 1000).feet == Kind::run);
}

TEST(a_man_of_one_piece_plays_the_run_that_suits) {
  Watched w;
  CHECK(near(w.frame({}, 1000), 4));
  const cl::RtcwWornDoing runs{.feet = Kind::run};
  w.frame(runs, 1100);
  CHECK(near(w.frame(runs, 1200), 2) && near(w.frame(runs, 1300), 3));
  CHECK(near(w.frame(runs, 1400), 2));  // round again
  w.stance = "ax";
  w.frame(runs, 1500);
  CHECK(near(w.frame(runs, 1600), 0));
  w.stance = "nail";
  const cl::RtcwWornDoing fires{.acts = Kind::attack};
  w.frame(fires, 1700);
  CHECK(near(w.frame(fires, 1800), 12));
  const cl::RtcwWornDoing creeps{.feet = Kind::run, .crouched = true};
  w.frame(creeps, 1900);
  CHECK(near(w.frame(creeps, 2000), 15));
  const cl::RtcwWornDoing leaps{.feet = Kind::jump};  // it has no jump
  w.frame(leaps, 2100);
  CHECK(near(w.frame(leaps, 2200), 2));
}

TEST(a_body_falls_once_one_way_and_one_met_dead_lies) {
  Watched w;
  w.frame({}, 1000);
  cl::RtcwWornDoing dies{.acts = Kind::death, .variant = 3};
  CHECK(near(w.frame(dies, 1100), 4));
  CHECK(near(w.frame(dies, 1200), 10));
  dies.variant = 8;  // another clip of this game's on the same body
  CHECK(near(w.frame(dies, 1300), 11) && near(w.frame(dies, 1900), 11));
  Watched met;
  CHECK(near(met.frame(dies, 1000), 9));
}

TEST(he_stands_as_tall_as_what_can_be_hit_in_his_sides_dress) {
  Watched w;
  w.side = 2;
  w.told.angles[0] = 60;  // he looks down: he does not lie down
  w.frame({}, 1000);
  const std::vector<float>& at = w.out.meshes[0].positions;
  CHECK(near(at[2], gc::kRtcwBoxLow) && near(at[8], gc::kRtcwBoxHigh));
  CHECK(w.out.meshes[0].material == "blue");
  CHECK(!w.out.has_muzzle);
  CHECK(w.out.feet.count == 0);
  w.figure.feet = gc::find_rtcw_feet(w.figure.body);
  w.frame({}, 1005);
  CHECK(w.out.feet.count == 2 && near(w.out.feet.foot[0].at[2], gc::kRtcwBoxLow));
  const gc::RtcwHeldWeapon gun;
  w.pose.weapon = &gun;
  w.frame({}, 1010);
  CHECK(w.out.has_muzzle && w.out.muzzle[0] > 20);
}

#if SE_BUILT_Q3
TEST(a_man_of_three_pieces_holds_the_players_gun) {
  cl::RtcwWornFigure f;
  f.legs = post(200, {"tag_torso"});
  f.torso = post(200, {"tag_head", "tag_weapon"});
  f.head = post(1);
  for (auto& dress : f.dressed) dress = {skin("own"), skin("own"), skin("own")};
  f.dressed[1] = {skin("red"), skin("red"), skin("red")};
  for (size_t i = 0; i < f.table.clips.size(); ++i)
    f.table.clips[i] = {.first = int32_t(i), .count = 1, .repeat = 1, .frame_ms = 100};
  gc::RtcwHeldWeapon gun;
  gun.gun = post(1, {"tag_flash"});
  gc::RtcwFigureTold told;
  gc::RtcwFigurePose pose;
  pose.weapon = &gun;
  cl::RtcwWornClock clock;
  gc::RtcwPosedFigure out;
  cl::RtcwWornAsk ask{.told = &told, .pose = &pose, .side = 1, .now_ms = 1000};
  cl::pose_rtcw_worn(f, ask, clock, &out);
  CHECK(out.meshes.size() == 4 && out.has_muzzle);
  CHECK(out.meshes[0].part == "legs" && out.meshes[0].material == "red");
  CHECK(clock.legs.playing == gc::kQ3LegsIdle && clock.torso.playing == gc::kQ3TorsoStand);
  // The gun is this game's: as large as it is, whatever the man's size.
  const std::vector<float>& at = out.meshes[3].positions;
  CHECK(near(at[8] - at[2], 56));
  ask.now_ms = ask.shot_ms = 1050;
  ask.does.feet = Kind::run, ask.does.backwards = true;
  cl::pose_rtcw_worn(f, ask, clock, &out);
  const int32_t first = clock.torso.playing;
  CHECK((first & ~gc::kQ3AnimToggle) == gc::kQ3TorsoAttack);
  CHECK(clock.legs.playing == gc::kQ3LegsBack);
  ask.now_ms = ask.shot_ms = 1100;
  cl::pose_rtcw_worn(f, ask, clock, &out);
  CHECK(clock.torso.playing == (first ^ gc::kQ3AnimToggle));
  ask.does.acts = Kind::death;
  cl::pose_rtcw_worn(f, ask, clock, &out);
  CHECK(clock.legs.playing == gc::kQ3AnimDeath1);
  cl::RtcwWornClock met;
  cl::pose_rtcw_worn(f, ask, met, &out);
  CHECK(met.legs.playing == gc::kQ3AnimDead1);
}
#endif
