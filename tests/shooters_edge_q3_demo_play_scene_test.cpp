// Quake III Arena's recording as a scene: players' scores, lines, sounds and the map's models;
// events heard in their owners' voices; shots new to one scene; what the level stood with; hums,
// speakers and flight; items come back; a frame between two drawn gliding; kills and the
// recording player's eye.
//
// ge:summary Tests: a Quake III Arena recording's scene: scores, events, sounds, items, kills
// ge:keywords q3 demo scene scores events sounds items glide kills test
// ge:skill shooter replay testing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>
#include <vector>
#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_hotspots.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q3/client/q3_announcer.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace cn = shooters_edge::net;

namespace gc = ge::classic;

// A recording written here: players named by config strings, a door of the map's own, a sound
// event, the lines a server sends, a name changed by a long string in pieces.
std::vector<uint8_t> written() {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3GameState game;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6\\g_gametype\\3";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\77";
  game.strings[size_t(cl::kQ3CsSounds) + 9] = "sound/world/bell.wav";
  game.strings[size_t(cl::kQ3CsPlayers) + 0] = "n\\Ann\\t\\1\\model\\sarge/red\\c1\\4\\c2\\5";
  game.strings[size_t(cl::kQ3CsPlayers) + 3] = "n\\Bo\\t\\2\\model\\visor";
  game.strings[size_t(cl::kQ3CsPlayers) + 5] = "n\\Watcher\\t\\3\\model\\doom";
  int32_t sequence = 20;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }
  cn::Q3PlayerState me = {};
  me.view_height = 26;
  me.stats[gc::kQ3StatHealth] = 80;
  me.stats[gc::kQ3StatArmor] = 25;
  me.persistant[gc::kQ3PersScore] = 12;  // his own score is his state's, whatever the list says
  cn::Q3EntityState door = {};
  door.number = 200;
  door.type = gc::kQ3KindMover;
  door.solid = cl::kQ3SolidBrush;
  door.model = 3;
  door.pos.kind = gc::kQ3TrLinearStop;
  door.pos.time = 5000;
  door.pos.duration = 1000;
  door.pos.delta[2] = 64.0f;
  cn::Q3EntityState bell = {};
  bell.number = 300;
  bell.type = int32_t(gc::kQ3KindEvents) + int32_t(gc::kQ3EvGeneralSound);
  bell.event_parm = 9;
  bell.pos.base[0] = 12.0f;
  const std::string long_name(1500, 'x');
  for (int k = 0; k < 4; k++, sequence++) {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    int32_t command = k * 4;
    if (k == 1) {
      cn::q3_write_server_command(w, ++command,
                                  "scores 2 7 3 0 11 48 0 0 0 0 0 0 0 0 0 0 0 "
                                  "3 -1 90 0 0 0 0 0 0 0 0 0 0 0");
      cn::q3_write_server_command(w, ++command, "chat \"Bo: hello\"");
      cn::q3_write_server_command(w, ++command, "cp \"Fight!\"");
    }
    if (k == 2) {
      cn::q3_write_server_command(w, ++command, "bcs0 547 \"n\\" + long_name.substr(0, 700));
      cn::q3_write_server_command(w, ++command, "bcs1 547 \"" + long_name.substr(700));
      cn::q3_write_server_command(w, ++command, "bcs2 547 \"\\t\\1\"");
    }
    std::vector<cn::Q3EntityState> entities = {door};
    if (k == 1 || k == 2) entities.push_back(bell);  // an event entity lasts a few snapshots
    cn::Q3SnapshotOut to{5000 + k * 500, 0, {}, &me, entities};
    cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  cl::q3_demo_end(file);
  return file;
}

// A fight written here: the watched player (Ann, a sarge) jumps and picks armour up; Bo (a
// visor) fires a machinegun, then is hurt twice within half a second.
// `armour`: an armour lies beside them and comes back for taking on the third frame.
std::vector<uint8_t> fought(bool armour = false, bool flying = false, bool speakers = false) {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3GameState game;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\77";
  game.strings[size_t(cl::kQ3CsPlayers) + 0] = "n\\Ann\\t\\0\\model\\sarge";
  game.strings[size_t(cl::kQ3CsPlayers) + 3] = "n\\Bo\\t\\0\\model\\visor/blue";
  game.strings[size_t(cl::kQ3CsSounds) + 9] = "world/bell.wav";
  int32_t sequence = 20;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }
  cn::Q3PlayerState me = {};
  me.view_height = 26;
  me.stats[gc::kQ3StatHealth] = 100;
  me.weapon = gc::kQ3Railgun;
  cn::Q3EntityState bo = {};
  bo.number = 3;
  bo.type = gc::kQ3KindPlayer;
  bo.client = 3;
  bo.weapon = gc::kQ3Machinegun;
  bo.pos.base[0] = 64.0f;
  for (int k = 0; k < 5; k++, sequence++) {
    if (k == 1) {
      me.events[0] = gc::kQ3EvJump;
      me.event_sequence = 1;
      bo.event = gc::kQ3EvFireWeapon | gc::kQ3EventBit1;
    }
    if (k == 3) {
      me.external_event = gc::kQ3EvItemPickup | gc::kQ3EventBit1;
      me.external_event_parm = gc::q3_find_item("item_armor_combat");
      me.persistant[gc::kQ3PersHits] = 1;
      bo.event = gc::kQ3EvPain | gc::kQ3EventBit2;
      bo.event_parm = 30;
    }
    if (k == 4) bo.event = gc::kQ3EvPain | gc::kQ3EventBit1 | gc::kQ3EventBit2;  // 200 ms on
    if (k == 4) bo.weapon = gc::kQ3LightningGun, bo.flags |= gc::kQ3EfFiring;
    if (flying && k == 2) {
      bo.powerups |= 1 << gc::kQ3PowerFlight;
      me.powerups[gc::kQ3PowerFlight] = 60000;  // when it runs out, ms
    }
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    std::vector<cn::Q3EntityState> entities = {bo};
    if (armour) {
      cn::Q3EntityState lying = {};
      lying.number = 70;
      lying.type = gc::kQ3KindItem;
      lying.model = gc::q3_find_item("item_armor_combat");
      if (k >= 2) lying.event = gc::kQ3EvItemRespawn | gc::kQ3EventBit1;
      entities.push_back(lying);
    }
    if (speakers) {
      cn::Q3EntityState bell = {};  // sounds every half second, a tenth either way
      bell.number = 80;
      bell.type = gc::kQ3KindSpeaker;
      bell.client = 1, bell.frame = 5, bell.event_parm = 9;
      bell.pos.base[0] = 40.0f;
      cn::Q3EntityState quiet = bell;  // sounds only when triggered (as an event)
      quiet.number = 81, quiet.client = 0;
      entities.push_back(bell);
      entities.push_back(quiet);
      cn::Q3EntityState torch = bell;  // goes round for as long as it is in the frame
      torch.number = 82, torch.client = 0, torch.loop_sound = 9;
      if (k < 3) entities.push_back(torch);
    }
    cn::Q3SnapshotOut to{5000 + k * 200, 0, {}, &me, entities};
    cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  cl::q3_demo_end(file);
  return file;
}

// Three deaths told: Bo (in sight, at 64 0 0) rails Cy, who is out of sight; Cy then kills Bo
// from where the recording cannot see; Cy falls in the lava.
std::vector<uint8_t> killed() {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3GameState game;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\78";
  int32_t sequence = 20;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }
  cn::Q3PlayerState me = {};
  me.view_height = 26;
  me.stats[gc::kQ3StatHealth] = 100;
  cn::Q3EntityState bo = {};
  bo.number = 3;
  bo.type = gc::kQ3KindPlayer;
  bo.client = 3;
  bo.pos.base[0] = 64.0f;
  struct Told {
    int at, victim, killer, means;
    float x;
  };
  const Told told[] = {{1, 5, 3, gc::kQ3MeansRailgun, 500},
                       {2, 3, 5, gc::kQ3MeansRocketSplash, 64},
                       {3, 5, gc::kQ3EntityWorld, gc::kQ3MeansLava, 700}};
  // Bo's body from an earlier death lies far off: it names him and is not him.
  cn::Q3EntityState body = bo;
  body.number = 80;
  body.flags = gc::kQ3EfDead;
  body.pos.base[0] = 900.0f;
  for (int k = 0; k < 5; k++, sequence++) {
    std::vector<cn::Q3EntityState> entities = {bo, body};
    for (const Told& t : told) {
      if (k != t.at && k != t.at + 1) continue;  // an event's entity is sent for a while
      cn::Q3EntityState notice = {};
      notice.number = 200 + t.at;
      notice.type = int32_t(gc::kQ3KindEvents) + int32_t(gc::kQ3EvObituary);
      notice.other_entity = t.victim;
      notice.other_entity2 = t.killer;
      notice.event_parm = t.means;
      notice.pos.base[0] = t.x;
      entities.push_back(notice);
    }
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::Q3SnapshotOut to{5000 + k * 200, 0, {}, &me, entities};
    cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  cl::q3_demo_end(file);
  return file;
}

// The recording player (slot 0, at 100 0 0) has no entity of his own: he is hurt for 40 after Bo
// fired, facing him, and kills Cy, who is out of sight.
std::vector<uint8_t> own_fight() {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3GameState game;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\79";
  int32_t sequence = 20;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }
  cn::Q3PlayerState me = {};
  me.view_height = 26;
  me.origin[0] = 100.0f;
  me.stats[gc::kQ3StatHealth] = 100;
  cn::Q3EntityState bo = {};
  bo.number = 3;
  bo.type = gc::kQ3KindPlayer;
  bo.client = 3;
  bo.pos.base[0] = 400.0f;
  bo.apos.base[1] = 180.0f;  // facing the recording player
  for (int k = 0; k < 6; k++, sequence++) {
    if (k == 1) bo.event = gc::kQ3EvFireWeapon | gc::kQ3EventBit1;
    if (k == 2) me.stats[gc::kQ3StatHealth] = 60;
    std::vector<cn::Q3EntityState> entities = {bo};
    if (k == 4 || k == 5) {
      cn::Q3EntityState notice = {};
      notice.number = 200;
      notice.type = int32_t(gc::kQ3KindEvents) + int32_t(gc::kQ3EvObituary);
      notice.other_entity = 5;
      notice.other_entity2 = 0;
      notice.event_parm = gc::kQ3MeansRailgun;
      notice.pos.base[0] = 700.0f;
      entities.push_back(notice);
    }
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::Q3SnapshotOut to{5000 + k * 200, 0, {}, &me, entities};
    cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  cl::q3_demo_end(file);
  return file;
}

}  // namespace

TEST(players_scores_lines_sounds_and_the_maps_own_models_are_read) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(written(), d, error));
  const cl::DemoState& s = d.state;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.map == "q3dm6" && s.serverinfo.size() == 2 && s.serverinfo[1].first == "g_gametype");
  CHECK(s.names[0] == "Ann" && s.teams[0] == "red" && s.figures[0] == "sarge");
  CHECK(s.skins[0] == "red" && s.top[0] == 4 && s.bottom[0] == 5 && !s.spectator[0]);
  CHECK(s.names[3] == "Bo" && s.teams[3] == "blue" && s.figures[3] == "visor" &&
        s.skins[3].empty());
  // Each whole figure: a team game dresses it by its side; a head not named is the body's own,
  // in the default skin.
  CHECK(s.figure_keys[0] == "sarge/red|/default|red|");
  CHECK(s.figure_keys[3] == "visor/default|/default|blue|" && s.figure_keys[1].empty());
  CHECK(s.spectator[5] && s.teams[5].empty() && !s.spectator[1]);
  CHECK(s.stats[cl::kStatHealth] == 80 && s.stats[cl::kStatArmour] == 25);
  CHECK(s.sounds[9] == "world/bell.wav");  // as the sound list holds it: under the folder
  // The door is the map's own model 3, at the start of its way.
  const cl::DemoEntity& door = s.entities[200];
  CHECK(door.present && s.models[size_t(door.model)] == "*3" && door.origin.z == 0.0f);
  CHECK(s.started.empty() && s.prints.empty());

  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(door.origin.z == 32.0f);  // half a second of 64 units a second
  CHECK(s.frags[0] == 12 && s.ping[0] == 48 && s.frags[3] == -1 && s.ping[3] == 90);
  CHECK(s.prints.size() == 1 && s.prints[0].level == 3 && s.prints[0].text == "Bo: hello\n");
  CHECK(s.centre == "Fight!");
  // The bell rings once, where its entity is, though the entity is sent twice.
  CHECK(s.started.size() == 1 && s.started[0].sound == 9 && s.started[0].origin.x == 12.0f);
  CHECK(!s.entities[300].present);

  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(door.origin.z == 64.0f && s.started.empty() && s.prints.empty());
  // The long string's three pieces made one name.
  CHECK(s.names[3].size() == 1500 && s.teams[3] == "red");

  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(door.origin.z == 64.0f);  // stopped at its duration
  CHECK(cl::next_frame(d, error) == cl::DemoRead::end && error.empty());
}

TEST(the_games_events_are_heard_once_each_in_the_voice_of_whoever_they_happen_to) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(), d, error));
  const cl::DemoState& s = d.state;
  const auto heard = [&s](std::string_view name) -> const cl::DemoSound* {
    for (const cl::DemoSound& x : s.started)
      if (x.name != nullptr && std::string_view(x.name).starts_with(name)) return &x;
    return nullptr;
  };
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.started.empty());
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.started.size() == 2);
  const cl::DemoSound* jump = heard("player/sarge/jump1.wav");
  CHECK(jump != nullptr && jump->entity == 0 && jump->channel == cl::kQ3ChanVoice);
  const cl::DemoSound* shot = heard("weapons/machinegun/machgf");
  CHECK(shot != nullptr && shot->entity == 3 && shot->channel == cl::kQ3ChanWeapon);
  CHECK(shot != nullptr && shot->origin.x == 64.0f);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.started.empty());  // the same events still on the states: old news
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.started.size() == 3 && heard("misc/ar2_pkup.wav") != nullptr);
  const cl::DemoSound* beep = heard("feedback/hit.wav");  // the count of hits rose
  CHECK(beep != nullptr && beep->attenuation == 0.0f && beep->channel == cl::kQ3ChanLocal);
  CHECK(heard("player/visor/pain50_1.wav") != nullptr);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.started.empty());  // a second cry inside half a second is not given
}

TEST(a_shot_is_new_to_the_one_scene_made_after_it) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(), d, error));
  // Bo (entity 3) fires in the second frame: his figure says so in that scene alone.
  const auto fired_ms = [&d]() {
    const cl::Q3DemoView* view = cl::q3_demo_view(d.state);
    if (view == nullptr) return -2;
    for (const cl::Q3SceneFigure& fig : view->scene.figures)
      if (fig.entity == 3) return fig.fired_ms;
    return -2;
  };
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(fired_ms() == -1);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(fired_ms() == 0);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(fired_ms() == 200);  // 200 ms a frame: long past the flash
}

TEST(a_recording_heard_opens_its_sounds_as_its_own_game_does) {
  // The packs hold the first figure's cry alone: the game gives it to a figure with none.
  std::vector<float> tone(2205);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(
      {{"sound/player/sarge/pain50_1.wav", ge::audio::wav_bytes(tone, 1, 22050)}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  cl::Demo d;
  CHECK(cl::open_demo(fought(), d, error));
  ge::bsp::Map map;
  map.family = ge::bsp::Family::v46;
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  std::vector<std::string> lines;
  std::string centre;
  for (int i = 0; i < 4; ++i) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    if (i == 0) hearing.level(d.state, files, &map);
    cl::DemoHeard h;
    h.started = d.state.started;
    hearing.frame(d.state, h, 0.05f, lines, centre);
  }
  CHECK(hearing.sounds() != nullptr);
  if (hearing.sounds() == nullptr) return;
  // Its map is asked for no other game's beds: the sound list names none as not found.
  for (const std::string& l : hearing.sounds()->list_lines())
    CHECK_MSG(l.find("ambience/") == std::string::npos, l);
  CHECK_MSG(hearing.sounds()->stats().started == 1,
            std::to_string(hearing.sounds()->stats().started));
}

TEST(what_the_level_stood_with_is_listed_at_its_start_and_the_list_grows_no_more) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_q3_demo({}), d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  const std::vector<std::string> first = d.state.models;
  bool item = false;
  for (const std::string& m : first) item = item || m.find("models/") == 0;
  CHECK(item);
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  CHECK_MSG(d.state.models == first, std::to_string(d.state.models.size()));
}

TEST(a_weapon_held_hums_on_whoever_holds_it_and_the_watched_player_too) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(), d, error));
  const cl::DemoState& s = d.state;
  const auto hum = [&s](size_t entity) -> std::string_view {
    const cl::DemoEntity& e = s.entities[entity];
    if (!e.present || e.loop <= 0 || size_t(e.loop) >= s.sounds.size()) return {};
    return s.sounds[size_t(e.loop)];
  };
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(hum(0) == "weapons/railgun/rg_hum.wav");  // the watched player's own, in no entity
  CHECK(hum(3).empty());                          // a machinegun is silent in the hand
  for (int k = 1; k < 5; k++) CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(hum(3) == "weapons/lightning/lg_hum.wav");  // the arc, while it fires
}

TEST(a_speaker_that_sounds_by_itself_is_heard_each_time_its_wait_is_up) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(false, false, true), d, error));
  const cl::DemoState& s = d.state;
  std::vector<int> rang;  // the frames the bell was heard in
  for (int k = 0; k < 5; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    for (const cl::DemoSound& x : s.started) {
      CHECK(x.entity != 81 && x.entity != 82);  // one waiting for a trigger, one that goes round
      if (x.entity == 80 && x.sound == 9 && x.origin.x == 40.0f) rang.push_back(k);
    }
  }
  // At once, then after 0.4 to 0.6 s: the third or fourth frame of 0.2 s each, and no more.
  CHECK_MSG(rang.size() == 2 && rang[0] == 0 && (rang[1] == 2 || rang[1] == 3),
            std::to_string(rang.size()));
}

TEST(a_speaker_that_goes_round_is_there_for_its_loop_while_the_server_sends_it) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(false, false, true), d, error));
  for (int k = 0; k < 5; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    const cl::DemoEntity& torch = d.state.entities[82];
    CHECK(torch.present == (k < 3));
    if (k < 3) CHECK(torch.loop == 9 && torch.loop_volume == 181 && torch.model == 0);
    CHECK(!d.state.entities[80].present && !d.state.entities[81].present);  // no loop of theirs
  }
}

TEST(with_cg_debugevents_every_event_is_printed_by_entity_number_and_name) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(false), d, error));
  cl::q3_play_switches().debug_events = true;
  std::vector<std::string> lines;
  for (int k = 0; k < 5; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    for (const cl::DemoPrint& line : d.state.prints)
      if (line.text.starts_with("entity ")) lines.push_back(line.text);
  }
  cl::q3_play_switches().debug_events = false;
  const bool fired = std::any_of(lines.begin(), lines.end(), [](const std::string& line) {
    return line.ends_with(" event " + std::to_string(ge::classic::kQ3EvFireWeapon) +
                          " weapon fired\n");
  });
  CHECK_MSG(fired, lines.empty() ? std::string("no lines") : lines[0]);
  // Off again: nothing printed.
  CHECK(cl::open_demo(fought(false), d, error));
  for (int k = 0; k < 5; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    for (const cl::DemoPrint& line : d.state.prints) CHECK(!line.text.starts_with("entity "));
  }
}

TEST(whoever_flies_hums_with_the_flight_over_their_weapons_hum) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(false, true), d, error));
  const cl::DemoState& s = d.state;
  const auto hum = [&s](size_t entity) -> std::string_view {
    const cl::DemoEntity& e = s.entities[entity];
    if (!e.present || e.loop <= 0 || size_t(e.loop) >= s.sounds.size()) return {};
    return s.sounds[size_t(e.loop)];
  };
  for (int k = 0; k < 2; k++) CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(hum(0) == "weapons/railgun/rg_hum.wav" && hum(3).empty());  // not flying yet
  for (int k = 2; k < 5; k++) CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(hum(0) == "items/flight.wav");  // the watched player, and the lightning gun's
  CHECK(hum(3) == "items/flight.wav");  // holder too, while flying
}

TEST(an_item_that_came_back_says_how_long_ago_in_the_scene) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(true), d, error));
  const auto back = [&d] {
    const cl::Q3DemoView* view = cl::q3_demo_view(d.state);
    return view != nullptr && view->scene.items.size() == 1 ? view->scene.items[0].back_ms : -2;
  };
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(back() == -1);  // it has lain there since before the recording
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(back() == 0);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(back() == 200);
}

TEST(an_item_is_drawn_once_by_the_scene_and_marked_for_the_shared_models_to_leave) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(true), d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  const cl::DemoEntity& armour = d.state.entities[70];
  CHECK(armour.present && armour.own_drawn && armour.model != 0);  // the live map still reads it
  const cl::Q3DemoView* view = cl::q3_demo_view(d.state);
  CHECK(view != nullptr && view->scene.items.size() == 1);  // the scene's turning copy
  // own_drawn keeps it out of the shared models (demo_video.cpp's demo_placed): no second copy
  // standing still at the item's spot.
}

TEST(a_recording_drawn_between_two_frames_glides_its_scene_and_keeps_the_readers_own) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(fought(true), d, error));
  cl::DemoLerp lerp;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  cl::lerp_frame(lerp, d.state);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  cl::lerp_frame(lerp, d.state);
  const cl::Q3DemoView* newest = cl::q3_demo_view(d.state);
  CHECK(newest != nullptr && lerp.from.view && lerp.to.view.get() == newest);
  const int32_t t0 = cl::q3_demo_view(cl::DemoState{d.state})->server_time;
  const double mid = (lerp.from.time + lerp.to.time) / 2;
  const cl::DemoState& drawn = cl::lerp_at(lerp, d.state, mid);
  const cl::Q3DemoView* between = cl::q3_demo_view(drawn);
  CHECK(between != nullptr && between != newest);
  CHECK(between->scene.time_ms < newest->scene.time_ms && newest->scene.time_ms == t0);
  CHECK(between->player.weapon == newest->player.weapon);
  // The next picture uses the same copy again; at the frame's own time the reader's stands.
  const cl::DemoModuleView* kept = drawn.module_view.get();
  CHECK(cl::lerp_at(lerp, d.state, mid).module_view.get() == kept);
  CHECK(cl::q3_demo_view(cl::lerp_at(lerp, d.state, lerp.to.time)) == newest);
}

TEST(every_death_the_game_tells_of_is_a_kill_of_the_scan_once) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(killed(), d, error));
  cl::DemoScan scan;
  CHECK_MSG(cl::scan_demo(d, scan, error), error.c_str());
  CHECK_MSG(scan.kills.size() == 3, std::to_string(scan.kills.size()));
  if (scan.kills.size() != 3) return;
  const cl::DemoKill& rail = scan.kills[0];
  CHECK(rail.victim == 5 && rail.killer == 3 && std::string_view(rail.told) == "rg");
  CHECK(rail.victim_at.x == 500.0f && rail.killer_at.x == 64.0f && rail.distance == 436.0f);
  const cl::DemoKill& splash = scan.kills[1];  // the killer was never seen: no place
  CHECK(splash.victim == 3 && splash.killer == 5 && std::string_view(splash.told) == "rl");
  CHECK(splash.killer_at.x == 0.0f && splash.distance == 0.0f);
  const cl::DemoKill& lava = scan.kills[2];
  CHECK(lava.victim == 5 && lava.killer == -1 && std::string_view(lava.told) == "lava");
  CHECK(scan.deaths == 3);
}

TEST(the_recording_player_stands_under_his_eye_for_his_damage_and_his_kills) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(own_fight(), d, error));
  cl::HotRead read;
  CHECK_MSG(cl::demo_hotspots(d, "own.dm_68", read, error), error.c_str());
  CHECK(read.maps.size() == 1);
  if (read.maps.size() != 1) return;
  int hits = 0, kills = 0;
  for (const ge::shooterbots::HotEvent& e : read.maps[0].events) {
    if (e.kind == ge::shooterbots::HotKind::hit) {
      hits++;
      CHECK(e.damage == 40 && e.at.x == 100.0f && e.from.x == 400.0f);
    }
    if (e.kind == ge::shooterbots::HotKind::kill) {
      kills++;
      CHECK(e.from.x == 100.0f && e.at.x == 700.0f && e.what == "rg");
    }
  }
  CHECK_MSG(hits == 1 && kills == 1, (std::to_string(hits) + " " + std::to_string(kills)).c_str());
}
