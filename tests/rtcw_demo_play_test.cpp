// Tests: Return to Castle Wolfenstein's recordings played (games/shooters_edge/games/rtcw/client/
// rtcw_demo_play.hpp). A level told in each release becomes the drawn state: the eye, the lists,
// the map's moving parts, the player's own body; what happens is heard once and never for what
// stood there before; the server's words reach the HUD, the pages and the screen; and two
// snapshots give the view between them.
//
// ge:summary Tests of Return to Castle Wolfenstein's playback: state, events, words, in between
// ge:keywords rtcw demo-play playback snapshot event sound-start server-command interpolation
// ge:skill replay testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen3/server_message.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_loops_heard.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

using rtcw_tape::Tape;
using rtcw_tape::Watch;
namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace g3 = ge::gen3;
using Release = gc::RtcwRelease;

cn::RtcwEntityState crate(int32_t number, float x) {
  cn::RtcwEntityState e;
  e.number = number;
  e.type = 4;  // a mover
  e.solid = 0xffffff;
  e.model = 7;
  e.pos.kind = gc::kRtcwTrInterpolate;
  e.pos.base[0] = x;
  return e;
}

template <class R>
void a_level_is_seen(int protocol, Release release) {
  Tape<R> t(protocol);
  t.now.player.origin[0] = 100;
  t.now.player.view_angles[1] = 30;
  t.now.entities = {crate(70, 200)};
  t.begin();
  t.tick();
  t.now.entities[0].pos.base[0] = 210;
  t.tick();
  Watch w(std::move(t.file));
  const cl::RtcwDemoView& v = w.next();
  const cl::DemoState& s = w.demo.state;
  CHECK(v.release == release && v.time_ms == 10050);
  CHECK(s.map == "village1" && s.levels == 1);
  CHECK(std::fabs(s.eye.x - 100) < 1 && std::fabs(s.eye.z - 40) < 1);
  CHECK(std::fabs(s.angles.y - 30) < 0.01f);
  CHECK(s.areas.size() == 1 && s.areas[0] == 1);
  CHECK(s.stats[cl::kStatHealth] == 80);
  const cl::DemoEntity& e = s.entities[70];
  CHECK(e.present && !e.own_drawn && e.origin.x == 200);
  CHECK(s.models[size_t(e.model)] == "*7");
  // The player's own body stands in the list, made from their state.
  CHECK(v.entities.size() == 2 && v.entities.back().number == 0);
  const std::shared_ptr<const cl::DemoModuleView> first = s.module_view;
  w.next();
  CHECK(s.entities[70].origin.x == 210);
  std::shared_ptr<cl::DemoModuleView> drawn;
  cl::rtcw_view_between(*first, *s.module_view, 0.5f, drawn, {});
  const auto& half = static_cast<const cl::RtcwDemoView&>(*drawn);
  CHECK(half.time_ms == 10075);
  CHECK(half.scene.brushes.size() == 1);
  CHECK(std::fabs(half.scene.brushes[0].origin[0] - 205) < 0.01f);
  CHECK(cl::rtcw_play_next(w.demo, w.error) == cl::DemoRead::end && w.demo.ended);
}

int32_t heard(const cl::DemoState& s, std::string_view part) {
  return int32_t(std::count_if(s.started.begin(), s.started.end(), [&](const cl::DemoSound& x) {
    return std::string_view(x.name).find(part) != std::string_view::npos;
  }));
}

}  // namespace

TEST(a_level_of_each_release_becomes_the_drawn_state_and_the_view_between) {
  a_level_is_seen<cn::RtcwSpRecords>(49, Release::kSingle);
  a_level_is_seen<cn::RtcwMpRecords>(60, Release::kMulti);
}

TEST(what_happens_is_heard_once_and_not_for_what_stood_there_before) {
  constexpr int32_t kNamedSound = 68, kAtAPlace = 40;
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[288 + 5] = "sound/doors/creak.wav";
  t.now.entities = {crate(70, 200)};
  t.now.entities[0].event = kNamedSound;
  t.now.entities[0].event_parm = 5;
  t.now.player.event_sequence = 3;
  t.now.player.events[2] = kNamedSound;
  t.now.player.event_parms[2] = 5;
  t.begin();
  t.tick();
  t.tick();
  t.now.entities[0].event = kNamedSound | 0x100;  // the same again
  t.tick();
  t.tick();
  t.now.player.event_sequence = 4;
  t.now.player.events[3] = kNamedSound;
  t.now.player.event_parms[3] = 5;
  t.tick();
  t.tick();
  cn::RtcwEntityState once;
  once.number = 90;
  once.type = kAtAPlace + kNamedSound;
  once.event_parm = 5;
  once.pos.base[1] = 64;
  t.now.entities.push_back(once);
  t.tick();
  t.tick();
  Watch w(std::move(t.file));
  for (const int32_t times : {0, 0, 1, 0, 1, 0, 1, 0}) {
    w.next();
    CHECK_MSG(heard(w.demo.state, "doors/creak.wav") == times,
              "at frame " + std::to_string(w.demo.state.frames));
  }
}

TEST(the_watched_players_own_footsteps_are_counted_and_nothing_else_of_his) {
  constexpr int32_t kStep = 1, kSplashStep = 9, kJump = 25;
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick();
  int32_t happened = 0;
  for (const int32_t event : {kStep, kJump, kSplashStep}) {
    t.now.player.events[size_t(happened) & 3] = event;
    t.now.player.event_sequence = ++happened;
    t.tick();
  }
  t.tick();
  Watch w(std::move(t.file));
  for (const int32_t steps : {0, 1, 1, 2, 2}) {
    w.next();
    CHECK(cl::rtcw_frame_things(w.demo.state).own_steps == steps);
  }
}

TEST(a_speaker_with_chance_in_its_wait_sounds_on_its_own) {
  constexpr int32_t kSpeaker = 7;
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[288 + 5] = "sound/world/owl.wav";
  cn::RtcwEntityState owl;
  owl.number = 80;
  owl.type = kSpeaker;
  owl.event_parm = 5;
  owl.frame = 4, owl.client = 1;  // four tenths of a second, one either way
  cn::RtcwEntityState still = owl;
  still.number = 81, still.client = 0;  // no chance in it: the game says when
  t.now.entities = {owl, still};
  t.begin();
  constexpr int kFrames = 40;  // two seconds
  for (int n = 0; n < kFrames; ++n) t.tick();
  Watch w(std::move(t.file));
  int32_t times = 0, last = -1;
  for (int n = 0; n < kFrames; ++n) {
    w.next();
    const int32_t now = heard(w.demo.state, "world/owl.wav");
    CHECK(now <= 1 && (n > 0 || now == 1));
    if (now == 0) continue;
    if (last >= 0) CHECK_MSG(n - last >= 6 && n - last <= 10, std::to_string(n - last));
    last = n, ++times;
  }
  CHECK(times >= 4 && times <= 7);
}

TEST(what_drawn_effects_tell_is_heard_with_the_next_snapshot) {
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  for (int n = 0; n < 3; ++n) t.tick();
  cl::rtcw_effects_told() = {};
  cl::drawn_sounds() = {};
  Watch w(std::move(t.file));
  const cl::RtcwDemoView& v = w.next();
  const cl::DemoState& s = w.demo.state;
  CHECK(heard(s, "world/block.wav") == 0);
  cl::rtcw_say(cl::RtcwEffectSound{.name = "sound/world/block.wav", .at = {5, 6, 7}});
  cl::rtcw_say(cl::RtcwEffectHum{.name = "sound/zombie/attack/spirit_loop.wav", .cause = 1});
  cl::RtcwEffectsTold& told = cl::rtcw_effects_told();
  told.dark_ms = v.time_ms;
  told.hurt({.whom = 0, .by = 7, .what = cl::RtcwEffectBlow::kSpirit});
  const cl::RtcwDemoView& next = w.next();
  CHECK(heard(s, "world/block.wav") == 1);
  CHECK(std::ranges::count(next.to_server, "cld 0 7 2") == 1);
  CHECK(!s.started.empty() && s.started[0].origin.y == 6);
  CHECK(hud::rtcw_hud_dark(next.hud, next.time_ms + 200) == 1);
  // The sound is this reader's to take, named sounds and all; the hum is left to the playback.
  CHECK(s.takes_drawn_once && cl::drawn_sounds().take_hums().size() == 1);
  w.next();
  CHECK(heard(s, "world/block.wav") == 0);
  CHECK(cl::rtcw_demo_view(s)->to_server.empty());
}

// The slot past the snapshot's entities that plays `name`; null: none.
const cl::DemoEntity* lasts(const cl::DemoState& s, std::string_view name) {
  for (size_t n = size_t(gc::kRtcwMaxEntities); n < s.entities.size(); ++n) {
    const cl::DemoEntity& e = s.entities[n];
    if (e.present && e.loop > 0 && s.sounds[size_t(e.loop)] == name) return &e;
  }
  return nullptr;
}

// How loud it is at the ear, 1 as loud as a loop gets.
float loudness(const cl::DemoState& s, std::string_view name) {
  const cl::DemoEntity* e = lasts(s, name);
  return e == nullptr ? 0 : float(e->loop_volume) / (255 * cl::kRtcwLoopLoudest);
}

TEST(what_lasts_carries_as_far_as_the_level_says_from_the_middle_of_what_moves) {
  constexpr size_t kSounds = 288;
  auto files = std::make_shared<cl::RtcwPlayFiles>();
  std::string why;
  const auto open = [](const std::string& name, std::string& text) {
    if (name.ends_with("filelist.txt")) text = "all.sounds";
    if (name.ends_with("all.sounds")) text = "doorDrone\n{\n\tsound sound/world/drone.wav\n}\n";
    return !text.empty();
  };
  CHECK_MSG(cl::read_rtcw_sound_book(open, &files->sounds, &why), why);
  cl::rtcw_play_files(files);
  auto map = std::make_shared<cl::RtcwPlayMap>();
  map->middles.resize(8);
  map->middles[7] = {705, 0, 0};
  cl::rtcw_play_map(map);

  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[kSounds + 1] = "sound/world/fire.wav";
  t.game.strings[kSounds + 2] = "sound/world/mill.wav";
  t.game.strings[kSounds + 3] = "doorDrone";
  const auto speaker = [](int32_t number, float x, int32_t sound, int32_t reach) {
    cn::RtcwEntityState e;
    e.number = number;
    e.type = 7;
    e.pos.base[0] = x;
    e.loop_sound = sound;
    e.damage_flags = reach;
    return e;
  };
  cn::RtcwEntityState door = crate(70, 0);
  door.loop_sound = 3;
  t.now.entities = {speaker(66, 705, 1, 0), speaker(67, 705, 2, 512), door};
  t.begin();
  t.tick();
  Watch w(std::move(t.file));
  w.next();
  const cl::DemoState& s = w.demo.state;
  CHECK_MSG(std::abs(loudness(s, "world/fire.wav") - 0.5F) < 0.01F,
            std::to_string(loudness(s, "world/fire.wav")));
  CHECK(loudness(s, "world/mill.wav") == 0);  // told to reach 512
  CHECK(std::abs(loudness(s, "world/drone.wav") - 0.5F) < 0.01F);
  CHECK(s.entities[66].loop == 0);  // heard once, from the slots past the snapshot's
  cl::rtcw_play_map(nullptr);
  cl::rtcw_play_files(nullptr);
}

TEST(the_servers_words_reach_the_hud_the_pages_and_the_lists) {
  constexpr int32_t kPageOpens = 136, kPageGiven = 138;
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[1008 + 2] = "clip_codeddispatch";
  t.game.strings[3] = "Village";
  t.game.strings[2] = "sound/music/calm";
  t.begin();
  t.tick({"cp \"You found a secret area\"", "oid 1 \"Objective met\"", "print \"a line\\n\"",
          "nosuchword 1"});
  t.tick({"cs 289 \"sound/world/bell.wav\"", "rockandroll"});
  t.now.player.event_sequence = 2;
  t.now.player.events[0] = kPageOpens;
  t.now.player.event_parms[0] = 2;
  t.now.player.events[1] = kPageGiven;
  t.now.player.event_parms[1] = 4;
  t.tick();
  Watch w(std::move(t.file));
  const cl::DemoState& s = w.demo.state;
  {
    const cl::RtcwDemoView& v = w.next();
    CHECK(s.title == "Village");
    CHECK(v.music && v.music->size() == 1 && v.music->front().text == "sound/music/calm");
    CHECK(v.hud.centre == "You found a secret area" && v.hud.objective == "Objective met");
    CHECK(s.prints.size() == 2 && !s.prints[0].quiet && !v.waits);
  }
  {
    const cl::RtcwDemoView& v = w.next();
    CHECK(s.sounds[1] == "world/bell.wav");
    CHECK(v.waits && v.pages.page == "pregame" && v.pages.opened == 1);
    CHECK(v.music->size() == 2);  // the sound comes back
    CHECK(shooters_edge::hud::rtcw_hud_fade(v.hud, v.time_ms) == 1);
  }
  const cl::RtcwDemoView& v = w.next();
  CHECK_MSG(v.pages.page == "clip_codeddispatch", v.pages.page);
  CHECK(v.pages.opened == 2 && v.pages.held == 4 && v.hud.note == 1);
}

TEST(what_a_player_calls_out_is_heard_written_and_shown_by_the_list_of_his_side) {
  constexpr size_t kPlayers = 576;
  auto files = std::make_shared<cl::RtcwPlayFiles>();
  files->voices.sides[0] = {{"Medic", {{"sound/axis/medic.wav", "Sani!", "sprites/voiceMedic"}}}};
  files->voices.sides[1] = {{"Medic", {{"sound/allies/medic.wav", "Medic!", ""}}},
                            {"taunt", {{"sound/allies/taunt.wav", "Hah!", ""}}}};
  cl::rtcw_play_files(files);
  Tape<cn::RtcwMpRecords> t(60);
  t.game.strings[kPlayers + 3] = "n\\Hans\\t\\1";
  t.game.strings[kPlayers + 4] = "n\\Joe\\t\\2";
  t.begin();
  t.tick();
  t.tick({"vtchat 0 3 53 Medic 10 20 30"});
  t.tick({"vchat 1 4 50 medic 1 2 3"});
  t.tick({"vchat 0 4 50 taunt 1 2 3", "vtell 0 4 50 NoSuchCall 0 0 0"});
  Watch w(std::move(t.file));
  cl::RtcwCallSwitches& on = cl::rtcw_own_view().calls;
  on = {};
  const cl::DemoState& s = w.demo.state;
  w.next();
  {
    const cl::RtcwDemoView& v = w.next();
    const hud::RtcwSpoke& spoke = v.match.spoke[3];
    CHECK(heard(s, "axis/medic.wav") == 1 && s.prints.size() == 1 && s.prints[0].quiet);
    CHECK_MSG(v.match.chat.size() == 1 && v.match.chat[0].text == "(Hans)^3( ): ^5Sani!",
              v.match.chat.empty() ? "no chat" : v.match.chat[0].text);
    CHECK(spoke.at[1] == 20 && std::abs(spoke.until - v.time_ms - 12000) <= 50);
    CHECK(std::string_view(spoke.sign) == "sprites/voiceMedic");
  }
  {
    const cl::RtcwDemoView& v = w.next();
    CHECK(heard(s, "allies/medic.wav") == 1 && v.match.chat.size() == 1);
    CHECK(std::abs(v.match.spoke[4].until - v.time_ms - 6000) <= 50);
  }
  on.no_taunts = true;
  const cl::RtcwDemoView& v = w.next();
  CHECK(heard(s, "taunt.wav") == 0 && v.match.chat.size() == 1);
  on = {};
  cl::rtcw_play_files(nullptr);
}

TEST(another_games_or_a_broken_file_does_not_open) {
  cl::Demo none;
  CHECK(!cl::rtcw_play_open({}, none));
  const std::vector<uint8_t> noise(400, 0x5a);
  CHECK(!cl::rtcw_play_open(noise, none));
  Tape<cn::RtcwSpRecords> other(68);  // the family's first game
  other.begin();
  other.tick();
  CHECK(!cl::rtcw_play_open(other.file, none));
}

TEST(the_weapon_in_hand_is_told_as_it_was_until_the_next_snapshot_is_reached) {
  Tape<cn::RtcwSpRecords> t(49);
  t.now.player.weapon = gc::kRtcwWeaponMauser;
  t.now.player.weapons[0] = 1 << gc::kRtcwWeaponMauser | 1 << gc::kRtcwWeaponSniperrifle;
  t.begin();
  t.tick();
  t.now.player.weapon_state = gc::kRtcwSpHandsFiring;
  t.now.player.ammo_clip[gc::kRtcwWeaponMauser] = 9;
  t.now.player.event_sequence = 1;
  t.now.player.events[0] = gc::kRtcwSpEventFire;
  t.tick();
  t.now.player.persistant[gc::rtcw_player_look(Release::kSingle).gun_kept] = 1;
  t.tick();
  Watch w(std::move(t.file));
  const cl::RtcwHeldTold before = w.next().scene.hand;
  CHECK(before.weapon == gc::kRtcwWeaponMauser && before.shown && before.owns_scope);
  CHECK(before.shot_at_ms == 0 && !before.shooting);
  const std::shared_ptr<const cl::DemoModuleView> first = w.demo.state.module_view;
  const cl::RtcwHeldTold after = w.next().scene.hand;
  CHECK(after.shot_at_ms == 10100 && after.shooting &&
        (after.anim & ~gc::kRtcwAnimToggle) == gc::kRtcwHandsAttack1);
  std::shared_ptr<cl::DemoModuleView> drawn;
  cl::rtcw_view_between(*first, *w.demo.state.module_view, 0.9f, drawn, {});
  const auto& between = static_cast<const cl::RtcwDemoView&>(*drawn);
  CHECK(between.scene.hand.shot_at_ms == 0 && !between.scene.hand.shooting);
  CHECK(!w.next().scene.hand.shown);  // both hands are on the mounted gun
}

TEST(surfaces_change_by_the_servers_text_and_by_its_word) {
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[24] = "walls/a=walls/b: 1.00@";
  t.begin();
  t.tick();
  t.tick({"remapShader \"walls/c\" \"walls/d\" \"2\"", "remapShader \"walls/e\""});
  Watch w(std::move(t.file));
  w.next();
  CHECK(cl::rtcw_frame_things(w.demo.state).material_swaps == "walls/a=walls/b: 1.00@");
  w.next();
  CHECK(cl::rtcw_frame_things(w.demo.state).material_swaps ==
        "walls/a=walls/b: 1.00@walls/c=walls/d:2@");
}

TEST(the_night_scope_is_seen_through_while_it_is_the_weapon) {
  Tape<cn::RtcwSpRecords> t(49);
  t.now.player.weapon = gc::kRtcwWeaponSnooperscope;
  t.now.player.weapons[0] = 1 << gc::kRtcwWeaponSnooperscope;
  t.begin();
  t.tick();
  t.now.player.weapon = gc::kRtcwWeaponMauser;
  t.tick();
  Watch w(std::move(t.file));
  CHECK(w.next().scene.night);
  CHECK(cl::rtcw_frame_things(w.demo.state).unlit);  // the map stands without its light
  CHECK(!w.next().scene.night);
  CHECK(!cl::rtcw_frame_things(w.demo.state).unlit);
}

TEST(the_air_stands_in_the_maps_fog_until_the_server_asks_for_another) {
  constexpr size_t kFogText = 29;
  auto map = std::make_shared<cl::RtcwPlayMap>();
  map->air.set = map->air.by_distance = true;
  map->air.value = 2400;
  map->scene.on = true;
  cl::rtcw_play_map(map);
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick();
  t.tick({"cs " + std::to_string(kFogText) + " \"0 1200 1 0 0 0 100\""});
  t.tick();
  t.tick();
  Watch w(std::move(t.file));
  CHECK(w.next().fog.air.end == 2400);
  const std::shared_ptr<const cl::DemoModuleView> turning = w.demo.state.module_view;
  CHECK(cl::rtcw_frame_things(w.demo.state).distance_fog->scene.on);
  cl::rtcw_own_view().fog = false;  // the setting that clears the air
  CHECK(cl::rtcw_frame_things(w.demo.state).distance_fog == nullptr);
  cl::rtcw_own_view().fog = true;
  CHECK(w.next().fog.air.end == 1800);  // half way there
  std::shared_ptr<cl::DemoModuleView> drawn;
  cl::rtcw_view_between(*turning, *w.demo.state.module_view, 0.5f, drawn, {});
  CHECK(static_cast<const cl::RtcwDemoView&>(*drawn).fog.air.end == 2100);
  CHECK(w.next().fog.air.end == 1200);
  cl::rtcw_play_map(nullptr);
}

TEST(a_match_player_is_told_the_objective_whose_ground_he_stands_in) {
  // Part 7 of the map is all that lies past x = 150.
  auto map = std::make_shared<cl::RtcwPlayMap>();
  map->grounds.push_back(
      {.model = 7,
       .area = {.name = {}, .mins = {150, -4000, -4000}, .maxs = {4000, 4000, 4000}, .sides = {}}});
  cl::rtcw_play_map(map);
  Tape<cn::RtcwMpRecords> t(60);
  t.game.strings[4] = "Play fair";
  t.game.strings[cl::kRtcwTextGrounds + 1] = "the Main Gate";
  t.now.entities = {crate(70, 0)};
  t.now.entities[0].type = cl::kRtcwTypeGround;
  t.now.entities[0].team = 1;
  t.now.player.origin[0] = 100;
  t.now.player.maxs[0] = 18;
  t.begin();
  t.tick();
  t.tick();
  t.now.player.origin[0] = 140;
  t.tick();
  Watch w(std::move(t.file));
  CHECK(w.next().hud.objective.empty() && w.next().hud.objective.empty());
  const cl::RtcwDemoView& v = w.next();
  CHECK_MSG(v.hud.objective == "You are near the Main Gate\n", v.hud.objective);
  CHECK(v.hud.objective_since == v.time_ms);
  CHECK(cl::rtcw_play_greeting("village1").greeting == "Play fair");
  CHECK(cl::rtcw_play_greeting("dam").greeting.empty());
  cl::rtcw_play_map(nullptr);
}

TEST(a_scene_that_began_before_the_packs_were_open_is_seen_when_they_are) {
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick({"startCam cellar 0"});
  t.tick();
  Watch w(std::move(t.file));
  CHECK(!w.next().camera);
  auto files = std::make_shared<cl::RtcwPlayFiles>();
  files->open = [](const std::string& name, std::string& text) {
    if (name != "cameras/cellar.camera") return false;
    text =
        "cameraPathDef {\n time 4\n camera_Fixed {\n  time 4000\n  type 0\n  pos ( 10 20 30 )\n }\n"
        " target_Fixed {\n  time 4000\n  type 0\n  pos ( 10 90 30 )\n }\n}\n";
    return true;
  };
  cl::rtcw_play_files(files);
  CHECK(w.next().camera && w.demo.state.eye.y == 20);
  cl::rtcw_play_files(nullptr);
}

TEST(a_player_who_wears_another_games_weapon_is_heard_and_told_with_it) {
  const std::span<const std::string_view> games = cl::rtcw_worn_games();
  if (games.empty()) return;
  const std::string id(games.back());
  const std::string& fire =
      cl::rtcw_worn_look(gc::rtcw_worn(id, Release::kSingle), gc::kRtcwWeaponMp40)->fire;
  // Any of its shots: a gun has several, one picked each time, and they lie in one folder.
  const std::string shots =
      "worn:" + fire.substr(fire.find('/') + 1, fire.rfind('/') - fire.find('/'));
  for (const bool there : {true, false}) {  // its packs open, or not
    auto files = std::make_shared<cl::RtcwPlayFiles>();
    files->has = [there](const std::string&) { return there; };
    cl::rtcw_play_files(files);
    Tape<cn::RtcwSpRecords> t(49);
    t.game.strings[1] += "\\sv_wear\\" + id;
    t.now.player.weapon = gc::kRtcwWeaponMp40;
    t.begin();
    t.tick();
    t.now.player.event_sequence = 1;
    t.now.player.events[0] = gc::kRtcwSpEventFire;
    t.tick();
    Watch w(std::move(t.file));
    w.next();
    CHECK(w.next().worn == gc::rtcw_worn(id, Release::kSingle));
    CHECK_MSG(heard(w.demo.state, shots) == int32_t(there), shots);
  }
  cl::rtcw_play_files(nullptr);
}
