// The player's own weapon in Return to Castle Wolfenstein's view: its clip list, its files, what it
// plays, its moving parts, the spinning ones, the flash, where it hangs and when it is not seen.
//
// ge:summary Tests Return to Castle Wolfenstein's first-person weapon from fixture files
// ge:keywords rtcw rtcw_held first-person view-weapon clip-list moving-parts barrel-spin sway
// ge:skill classic testing
// test-links: ge_classic
#include <cmath>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace mo = ge::morph;

using Files = std::map<std::string, std::vector<uint8_t>>;

// `frames` frames of a triangle whose first corner's x is the frame's number, a tag 10 ahead each.
mo::Model model(int frames, const std::vector<std::string>& tags) {
  mo::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  m.tag_names = tags;
  for (int i = 0; i < frames; ++i) {
    mo::Frame f;
    f.positions = {float(i), 0, 0, 0, 4, 0, 0, 0, 4};
    for (size_t t = 0; t < tags.size(); ++t) {
      mo::TagPose tag;
      tag.origin = {10.0f * float(t + 1), 0, 0};
      f.tags.push_back(tag);
    }
    m.frames.push_back(f);
  }
  mo::Surface s;
  s.name = "metal";
  s.vertex_count = s.index_count = 3;
  m.surfaces = {s};
  return m;
}

// Twelve clips of two frames each from 2n on, 100 ms a frame; the first part moves in the first
// shot and the first reload, and is gone while the weapon is raised.
std::string list() {
  std::string out = "newfmt // parts\n";
  for (int i = 0; i < 12; ++i) {
    const bool moves = i == gc::kRtcwHandsAttack1 || i == gc::kRtcwHandsReload1;
    out += std::to_string(2 * i);
    out += " 2 10 0 ";
    out += moves ? "1 0 " : "0 0 ";
    out += i == gc::kRtcwHandsRaise ? "1\n" : "0\n";
  }
  return out;
}

Files packs(const std::string& stem) {
  Files f;
  const auto put = [&](const std::string& tail, const mo::Model& m) {
    f[stem + tail + ".md3"] = mo::write_model3(m);
  };
  put("", model(1, {"tag_flash", "tag_brass", "tag_flash2", "tag_brass2", "tag_scope"}));
  put("_hand", model(24, {"tag_weapon", "tag_barrel", "tag_barrel2", "tag_barrel3"}));
  put("_flash", model(1, {}));
  put("_scope", model(1, {}));
  put("_barrel", model(4, {}));
  put("_barrel2", model(1, {}));
  put("_barrel3", model(1, {}));
  const std::string text = list();
  f[stem.substr(0, stem.rfind('/') + 1) + "weapon.cfg"] = {text.begin(), text.end()};
  return f;
}

cl::RtcwHeldModel load(int32_t weapon, const std::string& stem) {
  const Files files = packs(stem);
  cl::RtcwHeldModel out;
  std::string why;
  CHECK(cl::load_rtcw_held(
      [&files](const std::string& name, std::vector<uint8_t>&) -> std::span<const uint8_t> {
        const auto it = files.find(name);
        return it == files.end() ? std::span<const uint8_t>() : it->second;
      },
      weapon, &out, &why));
  CHECK(why.empty());
  return out;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.02f; }

const cl::RtcwHeldPiece* piece(const cl::RtcwHeldPose& pose, const ge::gen3::LodModel& model) {
  for (const cl::RtcwHeldPiece& p : pose.pieces)
    if (p.model == &model) return &p;
  return nullptr;
}

const std::string kMauser = "models/weapons2/mauser/v_mauser";

}  // namespace

// The clip list: four numbers a clip, three more in the newer form, comments skipped.
TEST(rtcw_held_clip_list) {
  std::string old = "// a gun\n";
  for (int i = 0; i < 12; ++i) old += "3 5 20 9\n";
  cl::RtcwHeldClips clips;
  std::string why;
  CHECK(cl::read_rtcw_held_clips(old, &clips, &why));
  CHECK(clips[11].clip.first == 3);
  CHECK(clips[11].clip.frame_ms == 50);
  CHECK(clips[11].clip.repeat == 5);  // no more than it has
  CHECK(clips[11].moving == 0u);
  CHECK(cl::read_rtcw_held_clips(list(), &clips, &why));
  CHECK(clips[gc::kRtcwHandsAttack1].moving == 1u);
  CHECK(clips[gc::kRtcwHandsRaise].hidden == 1u);
  CHECK(!cl::read_rtcw_held_clips("1 2 3 0\n4 5", &clips, &why));
  CHECK(why == std::string("the list ends in clip 2 of 12"));
  CHECK(clips[0].clip.frame_ms == 333);
}

// A weapon its holder sees no model of, and one the packs lack, say so.
TEST(rtcw_held_no_model) {
  cl::RtcwHeldModel out;
  std::string why;
  const auto none = [](const std::string&, std::vector<uint8_t>&) {
    return std::span<const uint8_t>();
  };
  CHECK(!cl::load_rtcw_held(none, gc::kRtcwWeaponMp40, &out, &why));
  CHECK(why == std::string("models/weapons2/mp40/v_mp40.md3: not in the packs"));
  CHECK(!cl::load_rtcw_held(none, gc::kRtcwWeaponNone, &out, &why));
}

// A match's packs: a class's tool of its own, and the Axis's sleeve in place of the gun or a part.
TEST(rtcw_held_in_a_match) {
  Files files = packs("models/multiplayer/syringe/v_syringe");
  files.merge(packs("models/weapons2/mp40/v_mp40"));
  const std::vector<uint8_t> sleeve = mo::write_model3(model(1, {}));
  files["models/multiplayer/syringe/v_syringe_axis.md3"] = sleeve;
  files["models/multiplayer/mp40/v_mp40_barrel3_axis.md3"] = sleeve;
  const auto find = [&files](const std::string& name, std::vector<uint8_t>&) {
    const auto it = files.find(name);
    return it == files.end() ? std::span<const uint8_t>() : std::span<const uint8_t>(it->second);
  };
  std::string why;
  cl::RtcwHeldModel held;
  CHECK(!cl::load_rtcw_held(find, cl::kRtcwHeldSyringe, &held, &why));  // the campaign has none
  for (const int32_t weapon : {int32_t{cl::kRtcwHeldSyringe}, int32_t{gc::kRtcwWeaponMp40}}) {
    CHECK(cl::load_rtcw_held(find, weapon, &held, &why, gc::RtcwRelease::kMulti));
    const ge::gen3::LodModel& worn = weapon == gc::kRtcwWeaponMp40 ? held.parts[2] : held.gun;
    cl::RtcwHeldPose pose;
    cl::rtcw_held_pieces(held, {}, {}, {.axis = true}, &pose);
    CHECK(piece(pose, held.sleeve) != nullptr);
    CHECK(piece(pose, worn) == nullptr);
    cl::rtcw_held_pieces(held, {}, {}, {}, &pose);
    CHECK(piece(pose, held.sleeve) == nullptr);
    CHECK(piece(pose, worn) != nullptr);
  }
  using gc::RtcwRelease;
  CHECK(cl::rtcw_play_held(RtcwRelease::kMulti, gc::kRtcwMpWeaponMedicSyringe) ==
        cl::kRtcwHeldSyringe);
  CHECK(cl::rtcw_play_held(RtcwRelease::kMulti, gc::kRtcwMpWeaponSten) == gc::kRtcwWeaponSten);
  CHECK(cl::rtcw_play_held(RtcwRelease::kSingle, gc::kRtcwWeaponGauntlet) ==
        gc::kRtcwWeaponGauntlet);
}

// A clip is blended into; raising the weapon starts at once.
TEST(rtcw_held_blends_and_starts) {
  const cl::RtcwHeldModel held = load(gc::kRtcwWeaponMauser, kMauser);
  cl::RtcwHeldClock clock;
  cl::run_rtcw_held(held, {.now_ms = 1000, .anim = gc::kRtcwHandsIdle1}, clock);
  cl::run_rtcw_held(held, {.now_ms = 1500, .anim = gc::kRtcwHandsIdle1}, clock);
  cl::run_rtcw_held(held, {.now_ms = 1510, .anim = gc::kRtcwHandsAttack1}, clock);
  CHECK(clock.hands.before == 1);  // still leaving the pose it stood in
  cl::run_rtcw_held(held, {.now_ms = 1560, .anim = gc::kRtcwHandsAttack1}, clock);
  CHECK(clock.hands.frame == 4);
  CHECK(clock.hands.back > 0.2f && clock.hands.back < 0.8f);
  cl::run_rtcw_held(held, {.now_ms = 1570, .anim = gc::kRtcwHandsRaise}, clock);
  CHECK(clock.hands.before == 12);
  // The same clip again, marked by its restart bit.
  cl::run_rtcw_held(held, {.now_ms = 1900, .anim = gc::kRtcwHandsRaise}, clock);
  CHECK(clock.hands.frame == 13);
  cl::run_rtcw_held(held, {.now_ms = 1910, .anim = gc::kRtcwHandsRaise | 512}, clock);
  CHECK(clock.hands.before == 12);
}

// A part moves in its own clips, end to end in its model, and is left out where told.
TEST(rtcw_held_moving_parts) {
  const cl::RtcwHeldModel held = load(gc::kRtcwWeaponMauser, kMauser);
  cl::RtcwHeldPose pose;
  const auto play = [&](int32_t clip) {
    cl::RtcwHeldClock clock;
    cl::run_rtcw_held(held, {.now_ms = 1000, .anim = clip}, clock);
    cl::run_rtcw_held(held, {.now_ms = 1500, .anim = clip}, clock);
    cl::rtcw_held_pieces(held, clock, {}, {}, &pose);
    return clock.hands.frame;
  };
  CHECK(play(gc::kRtcwHandsReload1) == 15);
  CHECK(piece(pose, held.parts[0])->frames.to == 3);  // after the shot's two
  CHECK(piece(pose, held.gun)->frames.to == 0);
  CHECK(piece(pose, held.parts[1])->frames.to == 0);
  play(gc::kRtcwHandsReload1 | 512);
  CHECK(piece(pose, held.parts[0])->frames.to == 3);
  play(gc::kRtcwHandsIdle2);
  CHECK(piece(pose, held.parts[0])->frames.to == 0);
  play(gc::kRtcwHandsRaise);
  CHECK(piece(pose, held.parts[0]) == nullptr);
  CHECK(piece(pose, held.parts[1]) != nullptr);
  CHECK_BITS(piece(pose, held.parts[1])->at.origin[0], 30.0f);
}

// The flash shows for 30 ms at the muzzle, a pair's on the hand that shot.
TEST(rtcw_held_flash) {
  cl::RtcwHeldModel held = load(gc::kRtcwWeaponMauser, kMauser);
  cl::RtcwHeldPose pose;
  cl::rtcw_held_pieces(held, {}, {}, {.shot_ms = 29}, &pose);
  CHECK(piece(pose, held.flash) != nullptr);
  CHECK_BITS(pose.muzzle.origin[0], 20.0f);  // the gun 10 ahead of the hands, its muzzle 10 more
  CHECK_BITS(pose.brass.origin[0], 30.0f);
  CHECK(piece(pose, held.scope) == nullptr);
  cl::rtcw_held_pieces(held, {}, {}, {.owns_scope = true, .shot_ms = 30}, &pose);
  CHECK(piece(pose, held.flash) == nullptr);
  CHECK(piece(pose, held.scope) != nullptr);
  held.weapon = gc::kRtcwWeaponAkimbo;
  cl::rtcw_held_pieces(held, {}, {}, {.shot_ms = 0, .second_pistol = true}, &pose);
  CHECK_BITS(pose.muzzle.origin[0], 40.0f);
  CHECK_BITS(pose.brass.origin[0], 50.0f);
  held.weapon = gc::kRtcwWeaponSten;
  cl::rtcw_held_pieces(held, {}, {}, {.shot_ms = 0}, &pose);
  CHECK(piece(pose, held.flash) == nullptr);
}

// The Venom's barrels turn while it fires, run down over two seconds, and say when.
TEST(rtcw_held_venom_spin) {
  const cl::RtcwHeldModel held = load(gc::kRtcwWeaponVenom, "models/weapons2/venom/v_venom");
  cl::RtcwHeldClock clock;
  const auto at = [&](int32_t ms, bool shooting) {
    return cl::run_rtcw_held(
        held, {.now_ms = ms, .anim = gc::kRtcwHandsAttack1, .firing = true, .shooting = shooting},
        clock);
  };
  CHECK(at(0, false) == cl::RtcwSpinSound::kNone);
  CHECK(at(0, true) == cl::RtcwSpinSound::kUp);
  CHECK(at(90, true) == cl::RtcwSpinSound::kNone);
  CHECK(near(clock.shown_turn, 90));
  cl::RtcwHeldPose pose;
  cl::rtcw_held_pieces(held, clock, {}, {}, &pose);
  CHECK(near(piece(pose, held.parts[0])->at.axis[1][2], 1));   // a quarter round
  CHECK(near(piece(pose, held.parts[1])->at.axis[1][2], -1));  // the other way
  CHECK(near(piece(pose, held.parts[2])->at.axis[1][2], float(std::sin(11.25 * 3.14159265 / 180))));
  CHECK(at(100, false) == cl::RtcwSpinSound::kDown);
  at(1100, false);
  CHECK(near(clock.shown_turn, 100 + 750));
  at(2100, false);
  const float rest = clock.shown_turn;
  CHECK(near(rest, 100 + 1000));
  at(9000, false);
  CHECK_BITS(clock.shown_turn, rest);
}

// The Tesla's coils turn always, slower as it fires.
TEST(rtcw_held_tesla_spin) {
  const cl::RtcwHeldModel held = load(gc::kRtcwWeaponTesla, "models/weapons2/tesla/v_tesla");
  cl::RtcwHeldClock clock;
  cl::run_rtcw_held(held, {.now_ms = 100}, clock);
  CHECK(near(clock.shown_turn, 15));
  cl::run_rtcw_held(held, {.now_ms = 200, .firing = true}, clock);
  CHECK(near(clock.shown_turn, 20));
}

// The weapon hangs at the eye, swings with a stride, dips on landing, sinks in a wide view.
TEST(rtcw_held_place_moves) {
  cl::RtcwHeldSway sway;
  sway.eye[2] = 40;
  const mo::TagPose rest = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway);
  CHECK_BITS(rest.origin[2], 40.0f);
  CHECK(near(rest.axis[0][0], 1));
  sway.fov = 100;
  CHECK(near(cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).origin[2], 38));
  sway.fov = 90;
  sway.landing = -8;
  sway.landed_ms = 150;
  CHECK(near(cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).origin[2], 38));
  sway.landed_ms = 300;
  CHECK(near(cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).origin[2], 39));
  sway.landed_ms = 450;
  CHECK(near(cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).origin[2], 40));
  sway.speed = 200;
  sway.bob = 1;
  const float left = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).axis[0][1];
  sway.odd_step = true;
  const float right = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway).axis[0][1];
  CHECK(near(left, 0.035f) && near(right, -0.035f));  // two degrees each way
}

TEST(rtcw_held_stands_still_when_the_player_asks) {
  cl::RtcwHeldSway sway;
  sway.speed = 200, sway.bob = 1;
  sway.landing = -8, sway.landed_ms = 150;
  sway.now_ms = 1500;
  sway.swing = sway.drift = 0;
  const mo::TagPose still = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway);
  CHECK(near(still.origin[2], 0));
  CHECK(near(still.axis[0][1], 0) && near(still.axis[0][2], 0) && near(still.axis[1][2], 0));
}

// Through a narrower lens of its own the weapon is wider and higher about the middle of the
// screen, by the same share at every depth, and no nearer.
TEST(rtcw_held_has_a_lens_of_its_own) {
  cl::RtcwHeldSway sway;
  sway.eye[0] = 100, sway.eye[2] = 40;
  sway.angles[1] = 90;  // along +y: right is +x
  sway.offset[0] = 10, sway.offset[1] = -3, sway.offset[2] = -4;
  const mo::TagPose plain = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway);
  sway.widen = 1.5f;
  const mo::TagPose wide = cl::rtcw_held_place(gc::kRtcwWeaponMp40, sway);
  CHECK(near(wide.origin[1], plain.origin[1]));
  CHECK(near(wide.origin[0] - 100, 1.5f * (plain.origin[0] - 100)));
  CHECK(near(wide.origin[2] - 40, 1.5f * (plain.origin[2] - 40)));
  CHECK(near(std::hypot(wide.axis[0][0], wide.axis[0][1], wide.axis[0][2]), 1));
  CHECK(near(std::hypot(wide.axis[1][0], wide.axis[1][1], wide.axis[1][2]), 1.5f));
  CHECK(near(std::hypot(wide.axis[2][0], wide.axis[2][1], wide.axis[2][2]), 1.5f));
}

// Leaning rolls the weapon back, each by its share, and points it down.
TEST(rtcw_held_leaning) {
  cl::RtcwHeldSway sway;
  sway.lean = 20;
  const mo::TagPose garand = cl::rtcw_held_place(gc::kRtcwWeaponGarand, sway);
  const mo::TagPose knife = cl::rtcw_held_place(gc::kRtcwWeaponKnife, sway);
  CHECK(near(garand.origin[1], 5 + 20.0f / 6 * std::cos(20.0f / 6 * 3.14159f / 180)));
  CHECK(near(knife.origin[1], 5 + 10 * std::cos(10 * 3.14159f / 180)));
  CHECK(near(garand.axis[0][2], -float(std::sin(10 * 3.14159265 / 180))));
}

// The boot never points up; a scope, the binoculars and the like hide the weapon.
TEST(rtcw_held_boot_and_hiding) {
  cl::RtcwHeldSway sway;
  sway.angles[0] = -30;
  CHECK(near(cl::rtcw_boot_place(sway).axis[0][2], 0));
  sway.angles[0] = 30;
  CHECK(near(cl::rtcw_boot_place(sway).axis[0][2], -0.5f));

  gc::RtcwPlayerState ps;
  ps.weapon = gc::kRtcwWeaponMauser;
  const cl::RtcwHeldEye eye{.chosen = gc::kRtcwWeaponMauser};
  CHECK(!cl::rtcw_held_hidden(ps, eye));
  CHECK(cl::rtcw_held_hidden(ps, {.chosen = gc::kRtcwWeaponSniperrifle}));
  CHECK(cl::rtcw_held_hidden(ps, {.chosen = gc::kRtcwWeaponMauser, .scene = true}));
  ps.entity_flags = gc::kRtcwEntityZooming;
  CHECK(cl::rtcw_held_hidden(ps, eye));
  ps.entity_flags = 0;
  ps.weapon = gc::kRtcwWeaponNone;
  CHECK(cl::rtcw_held_hidden(ps, eye));
}
