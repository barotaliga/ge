// Tests: what a Return to Castle Wolfenstein level's scripts do to its scenes, and what its
// characters say (games/shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp, _voice.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's scene orders and its characters' voices
// ge:keywords test rtcw level-script playsound music godmode zoom fireattarget teleport faceangles
// ge:keywords playanim halt voice sight-sound death-sound
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp"

namespace {

using namespace rtcw_crowd;
using Sound = gc::RtcwCastSound;

const std::vector<sv::RtcwSpawnPairs> kSet = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "ai_soldier"}, {"ainame", "otto"}, {"origin", "0 900 0"}, {"angle", "180"}},
    {{"classname", "info_player_start"}, {"origin", "-900 0 0"}},
    {{"classname", "path_corner"}, {"targetname", "Bell"}, {"origin", "300 300 40"}},
    {{"classname", "script_mover"}, {"scriptname", "lift"}, {"model", "*1"}, {"origin", "0 0 500"}},
};

struct Scene : Crowd {
  explicit Scene(const std::string& hans, const std::string& lift = "", float player_x = -900)
      : Crowd(kSet, ("hans\n{\nspawn\n{\n" + hans + "}\n}\n").c_str(), {player_x, 0, 0},
              open_level(), {}, ("lift\n{\nspawn\n{\nwait 500\n" + lift + "}\n}\n").c_str()) {}

  gc::RtcwPlayerState& hans() { return game.clients[1]; }
  sv::RtcwEnt& lift() {
    const auto at = std::find_if(game.sp.begin(), game.sp.end(),
                                 [](const sv::RtcwSpEntity& e) { return e.script_name == "lift"; });
    return game.ents[static_cast<size_t>(at - game.sp.begin())];
  }
  int heard(int32_t from, std::string_view sound) const {
    int n = 0;
    for (const sv::RtcwAnimSound& s : game.anims.sounds)
      if (s.slot == from && s.sound == sound) ++n;
    return n;
  }
  std::string first_fault() const { return c.faults.empty() ? "" : c.faults.front(); }
};

std::string_view voice(Sound s) {
  return gc::rtcw_cast_row(gc::RtcwCastCharacter::kSoldier).sounds[static_cast<size_t>(s)];
}

}  // namespace

TEST(sounds_and_music_left_to_play) {
  Scene s("playsound hans_hello\nmu_start sound/a.wav 500\nmu_fade 0.5 100\nmu_queue sound/b.wav\n",
          "playsound motor looping\nplaysound clank\nstopsound\nmu_stop 200\n");
  s.run(600);
  CHECK_MSG(s.c.faults.empty(), s.first_fault());
  CHECK(s.heard(1, "hans_hello") == 1);
  CHECK(s.c.scene.words == (std::vector<std::string>{"mu_start sound/a.wav 500",
                                                     "mu_fade 0.500000 100", "mu_stop 200"}));
  CHECK(s.c.scene.music == std::vector<std::string>{"sound/b.wav"});
  CHECK(s.c.scene.loops.size() == 2 && s.c.scene.loops[0].sound == "motor" &&
        s.c.scene.loops[1].sound.empty());
  CHECK(s.heard(s.c.scene.loops[0].entity, "clank") == 1);
  CHECK(s.c.waiting == 0);
}

TEST(marks_switched) {
  Scene on(
      "godmode on\nnotarget ON\nknockback off\nzoom on\nexplicit_routing on\n"
      "parachute on\ncigarette on\nlockplayer on\n");
  CHECK_MSG(on.c.faults.empty(), on.first_fault());
  const sv::RtcwMarks& m = on.c.marks[1];
  CHECK(m.unharmed && m.not_target && m.steady && m.zooming && m.routed && m.parachute);
  CHECK((on.hans().entity_flags & sv::kRtcwFlagSmokes) != 0);
  CHECK((on.hans().move_flags & gc::kRtcwFlagIgnoreInput) != 0);
  CHECK((on.hans().stats[gc::kRtcwStatKeys] & (1 << gc::kRtcwKeyBinocs)) != 0);
  CHECK(on.c.cast_commands[1].weapon_buttons & gc::kRtcwWeaponZoom);
  Scene off(
      "godmode on\nknockback off\nzoom on\ncigarette on\ngodmode off\nknockback on\n"
      "resetscript\n");
  off.run(200);
  const sv::RtcwMarks& n = off.c.marks[1];
  CHECK(!n.unharmed && !n.steady && !n.zooming);
  CHECK((off.hans().entity_flags & sv::kRtcwFlagSmokes) == 0 && off.heard(1, "Blank") > 0);
  CHECK(Scene("godmode maybe\n").c.faults.size() == 1);
}

TEST(manner_and_things) {
  Scene s(
      "movetype crouch\nstatetype alert\nattrib Running_Speed 99\nattrib nothing 1\n"
      "sethealth 33\nsetarmor 90\ngivearmor item_armor_body\ngiveinventory key_binocs\n"
      "foundsecret\ncvar g_lights 1\ncvar objective 4\nobjectivesneeded 3\n");
  CHECK_MSG(s.c.faults.empty(), s.first_fault());
  CHECK(s.c.thinks[1].stride == sv::RtcwStride::kCrouch);
  CHECK(s.c.minds[1].state == gc::RtcwCastState::kAlert);
  CHECK(s.c.casts[0].setup.attributes[size_t(gc::RtcwCastAttribute::kRunningSpeed)] == 99);
  CHECK(s.hans().stats[gc::kRtcwStatHealth] == 33);
  CHECK(s.hans().stats[gc::kRtcwStatArmor] == 100);
  CHECK(s.c.mission.secrets_found == 1 && s.c.mission.needed == 3 && s.c.scene.stats);
  CHECK(s.c.scene.settings.size() == 1 && s.c.scene.settings[0].name == "g_lights");
  s.run(1000);
  CHECK(s.c.thinks[1].stride == sv::RtcwStride::kCrouch);
}

TEST(fires_at_a_thing_until_told_enough) {
  Scene s("fireattarget Bell 1000\nsethealth 7\n");
  const auto shoots = [&] { return (s.c.cast_commands[1].buttons & gc::kRtcwButtonAttack) != 0; };
  // the move's half: the body looks where its hands do
  const auto step = [&] {
    s.run(50);
    const ge::shooter::Vec3f v = s.c.drives[1].view;
    s.hans().view_angles[0] = v.x;
    s.hans().view_angles[1] = v.y;
  };
  CHECK(!shoots());
  for (int i = 0; i < 60 && !shoots(); ++i) step();
  CHECK(shoots());
  CHECK(std::abs(s.hans().view_angles[1] - 45) < 1);
  CHECK(s.hans().stats[gc::kRtcwStatHealth] != 7);
  sv::rtcw_campaign_fired(s.game, s.c, 1, gc::kRtcwWeaponMp40);
  for (int i = 0; i < 30; ++i) step();
  CHECK(s.hans().stats[gc::kRtcwStatHealth] == 7);
}

TEST(teleported_onto_another_and_pushed) {
  Scene s("wait 500\nteleport Bell\npushaway otto\n");
  s.place(0, {310, 300, 40});
  ge::gen3::space_link(*s.space, s.game.ents[0]);
  s.run(600);
  CHECK_MSG(s.c.faults.empty(), s.first_fault());
  CHECK(s.hans().origin[0] == 300 && s.hans().origin[2] == 41);
  CHECK(s.c.strikes.size() == 1 && s.c.strikes[0].target == 0 &&
        s.c.strikes[0].cause == gc::kRtcwDeathTelefrag);
  const float* v = s.game.clients[2].velocity;
  CHECK(std::abs(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - 80000) < 10);
}

TEST(entities_turned_played_and_halted) {
  Scene turned("", "faceangles 0 90 0 400\nsethealth 5\n");
  turned.run(400);
  CHECK(turned.lift().r.angles.y > 0 && turned.lift().r.angles.y < 90);
  turned.run(600);
  CHECK(turned.lift().r.angles.y == 90 && turned.lift().s.apos.duration == 0);
  Scene played("", "playanim 3 7 looping forever\nwait 300\nplayanim 10 12 rate 20\n");
  played.run(250);
  CHECK(played.lift().s.frame >= 3 && played.lift().s.frame < 7);
  played.run(1500);
  CHECK(played.lift().s.frame == 12);
  Scene halted("", "gotomarker Bell 100\nwait 400\nhalt\n");
  halted.run(1200);
  CHECK(halted.lift().s.pos.duration == 0 && halted.lift().r.origin.z < 500 &&
        halted.lift().r.origin.z > 100);
}

TEST(characters_cry_out) {
  Scene s("");
  sv::RtcwHurt hurt;
  hurt.slot = 1;
  hurt.take = 90;
  s.hans().stats[gc::kRtcwStatHealth] = 40;
  sv::rtcw_campaign_hurt(s.game, s.c, hurt);
  CHECK(s.heard(1, voice(Sound::kPain)) == 1);
  s.run(3000);
  CHECK(s.heard(1, voice(Sound::kSight)) == 1);
  const struct {
    int32_t cause, health;
    Sound sound;
  } rows[] = {{gc::kRtcwDeathMp40, -5, Sound::kDeath},
              {gc::kRtcwDeathKnifeStealth, -5, Sound::kQuietDeath},
              {gc::kRtcwDeathFlamethrower, -5, Sound::kFlameDeath},
              {gc::kRtcwDeathMp40, -500, Sound::kCount}};
  for (const auto& r : rows) {
    Scene d("");
    d.hans().stats[gc::kRtcwStatHealth] = r.health;
    hurt.cause = r.cause;
    sv::rtcw_campaign_died(d.game, d.c, hurt);
    for (const Sound cry : {Sound::kDeath, Sound::kQuietDeath, Sound::kFlameDeath})
      CHECK_MSG(d.heard(1, voice(cry)) == (cry == r.sound ? 1 : 0), std::string(voice(cry)));
  }
}
