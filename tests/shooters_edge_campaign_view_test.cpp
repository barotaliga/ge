// Tests: the client's record of a campaign (games/shooters_edge/client/campaign_view.hpp): every
// message a single-player program writes for its clients read off a stream (the intermission, the
// finale and the cutscene with their text, the sell screen, the music's track recorded, a kill and
// a secret, the view turned), a message it does not know ending the read, the text typed out at
// eight characters a second, the completed time; and the listen client running the campaign host
// on the campaign stub (games/shooters_edge/q1/server/test_mod.hpp): its clock, the statistics a
// joining client is sent, the messages read after a frame, the next map read ahead and entered
// when the program changes level, and which game the server's lines ask for; in coop, the party
// of companions seated, carried through the level change and let go.
//
// ge:summary Tests: the campaign's client messages, typed text, and the listen client's campaign
// ge:keywords test campaign intermission finale cutscene sellscreen cdtrack killedmonster
// ge:keywords foundsecret setangle typed-text listen_campaign level-change wants_campaign
// ge:keywords coop party companions addbot removebot
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/math.hpp"
#include "shooters_edge/client/campaign_view.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/listen_record.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q1/client/q1_campaign.hpp"
#include "shooters_edge/q1/client/q1_coop_party.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q1/server/campaign.hpp"
#include "shooters_edge/q1/server/mod_match.hpp"
#include "shooters_edge/q1/server/test_mod.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace pf = shooters_edge::profiles;
using Bytes = std::vector<uint8_t>;

std::unique_ptr<cl::LoadedMap> stub_map(const std::string& name) {
  auto m = std::make_unique<cl::LoadedMap>();
  m->name = name;
  m->spec.name = name;
  m->spec.models = sv::arena_models();
  m->spec.entities = sv::kStubEntities;
  return m;
}

}  // namespace

TEST(the_level_end_messages_are_read_in_order) {
  cl::CampaignView v;
  cl::read_campaign(v, Bytes{30}, 12.5);
  CHECK(v.end == cl::LevelEnd::intermission);
  CHECK(v.ended_at == 12.5);
  cl::read_campaign(v, Bytes{31, 'O', 'n', '\n', 'w', 0, 32, 4, 1, 33}, 14);
  CHECK(v.end == cl::LevelEnd::finale);
  CHECK(v.text == "On\nw");
  CHECK(v.text_at == 14);
  CHECK(v.cdtrack == 4 && v.cdloop == 1);
  CHECK(v.sellscreen);
  cl::read_campaign(v, Bytes{34, 'x', 0}, 20);
  CHECK(v.end == cl::LevelEnd::cutscene && v.text == "x");
  CHECK(v.unread == 0 && v.unknown.empty());
}

TEST(kills_and_secrets_add_to_the_joining_clients_statistics) {
  cl::CampaignView v;
  cl::join_stats(v, 2, 3, 0, 1);
  cl::read_campaign(v, Bytes{27, 28, 27}, 5);
  CHECK(v.total_secrets == 2 && v.total_monsters == 3);
  CHECK(v.secrets == 1 && v.monsters == 3);
}

TEST(setangle_turns_the_view) {
  cl::CampaignView v;
  cl::read_campaign(v, Bytes{10, 0, 64, 0}, 1);
  CHECK(v.turned);
  CHECK(v.angles.x == 0 && v.angles.y == 90 && v.angles.z == 0);
}

TEST(a_message_it_does_not_know_ends_the_read) {
  cl::CampaignView v;
  cl::read_campaign(v, Bytes{27, 99, 30, 30}, 1);
  CHECK(v.monsters == 1);
  CHECK(v.end == cl::LevelEnd::none);  // the intermission after it is not reached
  CHECK(v.unread == 3);
  CHECK_MSG(v.unknown.find("message 99") != std::string::npos, v.unknown);
}

namespace {
// A coordinate as the stream carries it: an i16 of eighths of a unit.
void coord(Bytes& b, float v) {
  const auto raw = static_cast<int16_t>(v * 8);
  b.push_back(static_cast<uint8_t>(raw & 0xff));
  b.push_back(static_cast<uint8_t>((raw >> 8) & 0xff));
}
void point(Bytes& b, float x, float y, float z) { coord(b, x), coord(b, y), coord(b, z); }
}  // namespace

TEST(the_temporary_entities_become_effects) {
  cl::CampaignView v;
  Bytes b{23, 2};  // a gunshot
  point(b, 10, -20, 30.5f);
  b.insert(b.end(), {23, 3});  // an explosion
  point(b, 1, 2, 3);
  b.insert(b.end(), {23, 6, 5, 0});  // a beam of entity 5
  point(b, 0, 0, 0);
  point(b, 64, 0, -8);
  b.insert(b.end(), {23, 12});  // the coloured explosion: a point, then a colour range
  point(b, 4, 4, 4);
  b.insert(b.end(), {9, 16});
  b.insert(b.end(), {23, 11});  // a teleport
  point(b, 0, 0, 24);
  std::vector<cl::Effect> fx;
  cl::read_effects(v, b, fx);
  CHECK(fx.size() == 5);
  CHECK(fx[0].kind == cl::EffectKind::impact && fx[0].at.x == 10 && fx[0].at.y == -20 &&
        fx[0].at.z == 30.5f);
  CHECK(fx[1].kind == cl::EffectKind::explosion && fx[1].at.z == 3);
  CHECK(fx[2].kind == cl::EffectKind::beam && fx[2].entity == 5 && fx[2].end.x == 64 &&
        fx[2].end.z == -8);
  CHECK(fx[3].kind == cl::EffectKind::explosion && fx[3].code == 12 && fx[3].at.x == 4);
  CHECK(fx[4].kind == cl::EffectKind::teleport && fx[4].at.z == 24);
  CHECK(v.unread == 0 && v.unknown.empty());
}

TEST(an_unknown_or_cut_short_temporary_entity_ends_the_read) {
  cl::CampaignView v;
  std::vector<cl::Effect> fx;
  Bytes b{23, 99, 1, 2};
  cl::read_effects(v, b, fx);
  CHECK(fx.empty() && v.unread == 4);
  CHECK_MSG(v.unknown.find("temporary entity 99") != std::string::npos, v.unknown);
  cl::CampaignView w;
  cl::read_effects(w, Bytes{23, 3, 0, 0}, fx);
  CHECK(fx.empty() && w.unknown.find("cut short") != std::string::npos);
}

TEST(the_text_is_typed_eight_characters_a_second) {
  cl::CampaignView v;
  cl::read_campaign(v, Bytes{31, 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 0}, 10);
  CHECK(cl::typed_chars(v, 9) == 0);
  CHECK(cl::typed_chars(v, 10) == 0);
  CHECK(cl::typed_chars(v, 10.5) == 4);
  CHECK(cl::typed_chars(v, 11) == 8);
  CHECK(cl::typed_chars(v, 30) == 10);
  CHECK(cl::typed_chars(v, 10.5, 2) == 1);
}

TEST(the_completed_time_is_whole_minutes_and_seconds) {
  cl::CampaignView v;
  v.ended_at = 1.2 + 125.9;
  int m = 0, s = 0;
  cl::completed_time(v, 1.2, m, s);
  CHECK(m == 2 && s == 5);
  cl::completed_time(v, 500, m, s);
  CHECK(m == 0 && s == 0);
}

TEST(the_listen_client_plays_a_single_player_program_on_the_campaign_host) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  CHECK(cl::single_player(stub));
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  CHECK(l.campaign_host != nullptr && !l.match);
  CHECK(l.rules == &cl::q1_campaign(l)->server && l.server == cl::q1_campaign(l)->server.common);
  CHECK(cl::listen_tic(l) == sv::kCampaignStep);
  // The stub counts 3 monsters, one killed, and 2 secrets: what a joining client is sent.
  CHECK(l.campaign.total_monsters == 3 && l.campaign.monsters == 1);
  CHECK(l.campaign.total_secrets == 2 && l.campaign.secrets == 0);

  // The program's messages on the all-clients stream are read after the frame and emptied.
  l.server->out.all = {27, 30};
  cl::listen_frame(l, {});
  CHECK(l.campaign.monsters == 2);
  CHECK(l.campaign.end == cl::LevelEnd::intermission);
  CHECK(l.campaign.ended_at == l.server->sv.time);
  CHECK(l.server->out.all.empty());
  CHECK(cl::map_title(l) == "a single-player map");  // the world's message

  // The unreliable stream's temporary entities become the frame's effects, an explosion's spot
  // among the explosions too.
  const size_t blasts = l.explosions.size();
  l.server->out.unreliable = {23, 3, 8, 0, 16, 0, 24, 0};  // an explosion at (1, 2, 3)
  cl::listen_frame(l, {});
  CHECK(l.effects.size() == 1 && l.effects[0].kind == cl::EffectKind::explosion);
  CHECK(l.explosions.size() == blasts + 1 && l.explosions.back().y == 2);
  CHECK(l.server->out.unreliable.empty());

  // At 1.5 s the stub changes level to `second`: the map read ahead is the one entered.
  l.next = stub_map("second");
  const cl::LoadedMap* ahead = l.next.get();
  int frames = 0;
  while (!l.map_changed && frames < 400) {
    cl::listen_frame(l, {});
    frames++;
  }
  CHECK_MSG(l.map_changed, "no level change in " + std::to_string(frames) + " frames");
  CHECK(l.failed.empty());
  CHECK(l.map.get() == ahead && l.map->name == "second");
  CHECK(l.rules == &cl::q1_campaign(l)->server && l.server == cl::q1_campaign(l)->server.common);
  CHECK(l.campaign.end == cl::LevelEnd::none);  // a new map's record
  CHECK(l.entered_at == l.server->sv.time);
  CHECK(cl::q1_campaign(l)->history.back() == "change second");
  l.map_changed = false;
  cl::listen_frame(l, {});
  CHECK(!l.map_changed && l.failed.empty());
}

// Niclas, 2026-12-10: "map e1m2 renders me looking to the LEFT from the spawn ... then I bring up
// the console, and it renders the spawn correctly". The `map` command's new map is seen from the
// spawn's facing before any frame runs (under the console, autopause runs none): the program turns
// the player in `angles` with `fixangle`, which the server copies to `v_angle` only at a frame's
// end.
TEST(a_map_entered_is_seen_from_the_spawn_s_facing_before_its_first_frame) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  cl::listen_frame(l, {});
  l.view = {0, 0, 0};
  CHECK_MSG(cl::listen_change(l, stub_map("second"), error), error);
  CHECK_MSG(std::fabs(l.view.y - 135) < 0.01f,
            "entered looking along yaw " + std::to_string(l.view.y) + ", the spawn faces 135");
}

TEST(a_coop_campaign_seats_companions_carries_them_and_lets_them_go) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt;
  opt.console = {"deathmatch 0", "coop 1", "teamplay 1"};
  opt.companions = 2;
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  CHECK(cl::q1_party(l) != nullptr && cl::party_size(*cl::q1_party(l)) == 2);
  CHECK(l.server->clients[1].active && l.server->clients[2].active);
  CHECK(cl::q1_campaign(l)->players[1].active && cl::q1_campaign(l)->players[2].active);
  // The level change at 1.5 s carries them: on the next map, still seated, made afresh on it.
  l.next = stub_map("second");
  int frames = 0;
  while (!l.map_changed && frames < 400) {
    cl::listen_frame(l, {});
    frames++;
  }
  CHECK_MSG(l.map_changed && l.failed.empty(), l.failed);
  CHECK(cl::party_size(*cl::q1_party(l)) == 2);
  CHECK(l.server->clients[1].active && l.server->clients[2].active);
  CHECK(cl::q1_party(l)->graph_of == "second");
  cl::listen_frame(l, {});
  CHECK(cl::listen_lobby(l, "removebot"));
  CHECK(cl::party_size(*cl::q1_party(l)) == 1 && !l.server->clients[2].active);
  CHECK(cl::listen_lobby(l, "addbot expert"));
  CHECK(cl::party_size(*cl::q1_party(l)) == 1 + 1 &&
        cl::q1_party(l)->mates[2]->skill == ge::shooterbots::AimSkill::expert);
  CHECK(!cl::q1_party(l)->mates[2]->work);  // an escort by default
  // A helper (shooterbots/party.hpp): it works the map near the people, the exit left to them.
  CHECK(cl::listen_lobby(l, "addbot helper"));
  CHECK(cl::party_size(*cl::q1_party(l)) == 3 && cl::q1_party(l)->mates[3] &&
        cl::q1_party(l)->mates[3]->work);
  CHECK(l.prints.back().find("helper") != std::string::npos);
  for (int i = 0; i < 72; i++) cl::listen_frame(l, {});
  CHECK(l.failed.empty());
  CHECK(cl::q1_party(l)->round.people.exit_held &&
        cl::q1_party(l)->round.people.humans.size() == 1);
  CHECK(cl::q1_party(l)->mates[3]->work->way.stats.plans > 0);
  CHECK(cl::listen_lobby(l, "addbot average spy"));
  CHECK(l.prints.back().find("unknown word \"spy\"") != std::string::npos);
}

TEST(a_companion_in_single_player_turns_the_game_cooperative_until_it_leaves) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt;
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  const sv::QcServer& q = *sv::qc_of(cl::q1_campaign(l)->server);
  const int coop_global = q.q.layout->g.coop;
  CHECK(!l.server->cvars.find("coop")->on());
  const std::string alone = cl::listen_save_problem(l);

  // `addbot` in single player: the companion seated, the game cooperative there and then.
  CHECK(cl::listen_lobby(l, "addbot"));
  CHECK(cl::q1_party(l) != nullptr && cl::party_size(*cl::q1_party(l)) == 1);
  CHECK(l.server->clients[1].active && cl::q1_campaign(l)->players[1].active);
  CHECK(l.companion_coop);
  CHECK(l.server->cvars.find("coop")->on() && !l.server->cvars.find("deathmatch")->on());
  if (coop_global >= 0) CHECK(ge::progs::global_float(q.q.vm, coop_global) == 1.0f);
  CHECK(cl::listen_save_problem(l).find("companion") != std::string::npos);
  cl::listen_frame(l, {});

  // The last companion leaving: single player again, and the game can be saved.
  CHECK(cl::listen_lobby(l, "removebot"));
  CHECK(cl::party_size(*cl::q1_party(l)) == 0 && !l.server->clients[1].active);
  CHECK(!l.companion_coop && !l.server->cvars.find("coop")->on());
  if (coop_global >= 0) CHECK(ge::progs::global_float(q.q.vm, coop_global) == 0.0f);
  CHECK(cl::listen_save_problem(l) == alone);
  CHECK(l.prints.back() == "You play alone again.\n");
}

TEST(a_single_player_game_records_and_a_companion_added_is_in_the_recording) {
  // `record` in single player, then `addbot`: the recording is a multiview one, and the companion
  // comes into it named, with his own frames, so a viewer can follow his view.
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt;
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  cl::ListenRecorder r;
  cl::record_listen_begin(r, l, 0);
  std::vector<uint8_t> bytes;
  int played = 0;
  const auto frame = [&] {
    if (l.server == nullptr || l.map_changed) return;  // the stub's level over: nothing to record
    cl::listen_frame(l, {});
    if (l.server == nullptr || l.map_changed) return;
    played++;
    cl::record_listen_frame(r, l);
    bytes.insert(bytes.end(), r.ready.begin(), r.ready.end());
    r.ready.clear();
  };
  for (int i = 0; i < 3; i++) frame();
  CHECK(cl::listen_lobby(l, "addbot"));
  for (int i = 0; i < 8; i++) frame();
  cl::record_listen_end(r);
  bytes.insert(bytes.end(), r.ready.begin(), r.ready.end());
  cl::Demo d;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  CHECK(d.state.format == cl::DemoFormat::multiview);
  int frames = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) frames++;
  CHECK_MSG(played >= 8 && frames >= played, std::to_string(played) + " " + std::to_string(frames));
  CHECK(d.state.names.size() > 1 && !d.state.names[1].empty());
  CHECK(d.state.players.size() > 1 && d.state.players[1].present);
}

TEST(a_campaigns_next_map_with_nowhere_to_read_it_from_fails_with_a_reason) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  CHECK_MSG(
      cl::listen_start(l, stub, stub_map("first"), shooters_edge::net::listen_options(), error),
      error);
  for (int i = 0; i < 400 && l.failed.empty(); i++) cl::listen_frame(l, {});
  CHECK_MSG(l.failed.find("no files to read maps/") != std::string::npos, l.failed);
  CHECK(l.server == nullptr);
  CHECK(cl::listen_advance(l, 1, {}) == 0);  // nothing more runs
}

TEST(the_server_lines_say_which_game_a_map_starts) {
  cl::ListenOptions o = shooters_edge::net::listen_options();
  CHECK(!cl::wants_campaign(o));  // deathmatch 1 by default
  o.console.emplace_back("deathmatch 0");
  CHECK(cl::wants_campaign(o));
  o.console.emplace_back("fraglimit 10");
  CHECK(cl::wants_campaign(o));
  o.console.emplace_back("deathmatch 2");
  CHECK(!cl::wants_campaign(o));
}

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Classic remix's `cr_items q2` (Quake II's weapons in the campaign's slots) steps Quake II's hand,
// and the intermission still takes the weapon out of view, as it does for Quake's own.
TEST(the_intermission_hides_q2_s_weapon_held_in_the_campaign) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  opt.arsenal = pf::arsenal_lines(pf::remix_arsenal("q1", "q2")->arsenal);
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  CHECK(cl::listen_q2_arms(l));
  cl::ViewState shown;
  cl::HeldState held;
  const auto step = [&] {
    cl::frame_view(l, shown, 1, l.server->sv.time, 0.013);
    return cl::step_held(l, shown, held, {}, {}, l.server->sv.time, 0.013);
  };
  cl::listen_frame(l, {});
  CHECK(step().drawn);
  l.server->out.all = {30};  // the intermission
  cl::listen_frame(l, {});
  CHECK(l.campaign.end == cl::LevelEnd::intermission);
  CHECK(!step().drawn);
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// The rows the window has when the campaign changes map (`cr_items` changed during the last one)
// are the next map's server's, over the settings it carried.
TEST(a_campaign_s_next_map_runs_the_rows_the_window_has_then) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  opt.arsenal = pf::arsenal_lines(pf::kQ1Arsenal);
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  const auto row = [&] {
    const ge::console::Cvar* v = l.server->cvars.find("arsenal_weapon2");
    return v != nullptr ? v->value : std::string();
  };
  CHECK(row().starts_with("pellets"));
  l.opt.arsenal = pf::arsenal_lines(pf::remix_arsenal("q1", "q2")->arsenal);
  l.next = stub_map("second");
  for (int frames = 0; !l.map_changed && frames < 400; frames++) cl::listen_frame(l, {});
  CHECK(l.map_changed && l.map->name == "second");
  CHECK_MSG(row().starts_with("q2_shotgun"), row());
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Classic remix in a base game's campaign: while it wears the other game's weapons or monsters,
// which the packs' program cannot run (it has no spawn for Quake II's monsters: a map of them
// stood empty), the next map runs the engine's own campaign rules; with the remix's parts the
// game's own again, the packs' program comes back. A mod's rules or a mission pack keep theirs.
TEST(a_remix_campaign_s_next_map_runs_the_rules_that_wear_it) {
  ge::progs::Progs pack, own;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(pack, error), error);
  CHECK_MSG(sv::build_campaign_stub(own, error), error);
  cl::RemixFiles remix;
  remix.state.on = true;
  remix.state.other = "q2";
  remix.played = "q1";
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  opt.remix = &remix;
  opt.pack_campaign = &pack;
  opt.own_campaign = &own;
  CHECK(cl::campaign_program(opt) == &pack);
  CHECK_MSG(cl::listen_start(l, pack, stub_map("first"), opt, error), error);
  CHECK(cl::q1_campaign(l)->progs == &pack);
  const auto next_map = [&](const char* name) {
    l.next = stub_map(name);
    for (int frames = 0; !l.map_changed && frames < 400; frames++) cl::listen_frame(l, {});
    CHECK(l.map_changed && l.map->name == name);
    l.map_changed = false;
  };
  remix.monsters = "q2";  // cr_monsters q2, set during the map
  next_map("second");
  CHECK(cl::q1_campaign(l)->progs == &own && l.progs == &own);
  CHECK(l.failed.empty());
  remix.monsters = "";
  remix.worn = pf::remix_arsenal("q1", "q2");  // cr_items q2: the same
  CHECK(cl::campaign_program(l.opt) == &own);
  remix.worn = nullptr;
  CHECK(cl::campaign_program(l.opt) == &pack);
  remix.monsters = "q2";
  remix.mod_rules = true;
  CHECK(cl::campaign_program(l.opt) == &pack);
  remix.mod_rules = false;
  remix.pack = "hipnotic";
  CHECK(cl::campaign_program(l.opt) == &pack);
  remix.pack.clear();
  remix.state.on = false;
  CHECK(cl::campaign_program(l.opt) == &pack);
}
#endif

// v_gunkick is one setting wherever a shot kicks the view: on a map played here the program's
// punch moves the eye only while it is on (as a server's kicks and a recording's do).
TEST(the_program_s_punch_moves_the_view_only_with_v_gunkick) {
  ge::progs::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  l.server->sv.edicts[1].punchangle = {-2, 0, 0};  // a shot's kick, the view tipped up
  const auto pitch = [&](bool gun_kick) {
    cl::ViewState v;
    v.gun_kick = gun_kick;
    cl::frame_view(l, v, 1, l.server->sv.time, 0.013);
    return v.pose.pitch;
  };
  const double still = pitch(false), kicked = pitch(true);
  CHECK(kicked != still);
  CHECK(std::abs(std::abs(kicked - still) - 2 * ge::core::kPi / 180) < 1e-6);
}
