// Capture the flag on our Quake II server (games/shooters_edge/q2/server/q2_ctf.hpp): the sides and
// how a player comes to one, a flag taken, dropped, brought back, gone home by itself and captured,
// what each pays, the screens that show it, and the same maps played without the flags.
//
// ge:summary Tests Quake II's capture the flag: sides, flags, scoring, the bar, the menu, limits
// ge:keywords q2-ctf ctf capture flag return assist team-menu scoreboard capturelimit test
// ge:skill shooter
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/q2/defs/q2_limits.hpp"
#include "shooters_edge/q2/server/q2_ctf.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_screens.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using sv::CtfFlagAt;
using sv::CtfSide;

constexpr float kRedX = -900, kBlueX = 900;  // the flags' places on the hall's middle line

br::Entity entity(const char* classname, float x, float y, const char* angle = "0") {
  br::Entity e;
  e.pairs = {{"classname", classname},
             {"origin", std::to_string(x) + " " + std::to_string(y) + " 24"},
             {"angle", angle}};
  return e;
}

// A long hall: a base at each end, two deathmatch spots in the middle.
std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  for (const float x : {-300.f, 300.f}) {
    w.entities.push_back(entity("info_player_deathmatch", x, 180));
    w.entities.push_back(entity("info_player_deathmatch", x, -180));
  }
  for (const float y : {-200.f, -140.f, 140.f, 200.f}) {
    w.entities.push_back(entity("info_player_team1", -700, y));
    w.entities.push_back(entity("info_player_team2", 700, y, "180"));
  }
  w.entities.push_back(entity("item_flag_team1", kRedX, 0));
  w.entities.push_back(entity("item_flag_team2", kBlueX, 0));
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error));
  return map;
}

constexpr int kPlayers = 4;

struct Match {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

void load(Match& m) {
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  CHECK_MSG(m.r.start(map, error), error);
}

void run(Match& m, double seconds) {
  for (int i = 0; i < static_cast<int>(seconds / 0.013) + 1; i++) {
    sh::Packet packets[kPlayers];
    int n = 0;
    ++m.sequence;
    for (int c = 0; c < kPlayers; c++) {
      if (!m.s().clients[c].active) continue;
      packets[n].client = c;
      packets[n].sequence = m.sequence;
      sh::MoveCmd cmd;
      cmd.msec = 13;
      packets[n].cmds[0] = packets[n].cmds[1] = packets[n].cmds[2] = cmd;
      n++;
    }
    m.r.frame(packets, n);
  }
}

// Red: 0 and 1. Blue: 2 and 3.
std::unique_ptr<Match> match(const char* setting = "", gc::Q2Pack pack = gc::Q2Pack::ctf) {
  auto m = std::make_unique<Match>();
  sv::Q2ServerOptions o;
  o.pack = pack;
  m->r = sv::q2_runner(sv::make_q2_server(o));
  m->r.console("deathmatch 1");
  if (*setting != 0) m->r.console(setting);
  load(*m);
  const char* const names[kPlayers] = {"Ana", "Bea", "Cy", "Dan"};
  for (int i = 0; i < kPlayers; i++) {
    m->r.connect(i, names[i], false, false);
    if (m->s().ctf.on) m->r.client_command(i, i < 2 ? "team red" : "team blue");
  }
  run(*m, 0.1);
  return m;
}

// Onto the middle line at `x`, and a frame for what he touches there.
void step_to(Match& m, int i, float x, float y = 0) {
  int32_t* o = m.p(i).move.origin;
  o[0] = static_cast<int32_t>(x * 8);
  o[1] = static_cast<int32_t>(y * 8);
  o[2] = 24 * 8 + 1;
  run(m, 0.12);
}

CtfFlagAt flag(const Match& m, CtfSide side) { return m.s().ctf.flag[sv::ctf_index(side)]; }

bool heard(const Match& m, const std::string& part, sv::EventKind kind = sv::EventKind::print) {
  const auto& events = m.s().out.events;
  return std::any_of(events.begin(), events.end(), [&](const sv::NetEvent& e) {
    return e.kind == kind && e.text.find(part) != std::string::npos;
  });
}

void kill(Match& m, int slot, int killer) {
  m.p(slot).body.armour_count = 0;
  m.p(slot).invulnerable_until = 0;
  sv::fight_hurt(m.s(), slot, killer, {1, 0, 0}, 1000, 0, 0);
  CHECK(!m.p(slot).alive);
}

}  // namespace

TEST(a_newcomer_watches_and_picks_a_side_from_the_menu) {
  auto m = std::make_unique<Match>();
  sv::Q2ServerOptions o;
  o.pack = gc::Q2Pack::ctf;
  m->r = sv::q2_runner(sv::make_q2_server(o));
  m->r.console("deathmatch 1");
  load(*m);
  CHECK(m->s().ctf.on);
  m->r.connect(0, "Ana", false, false);
  run(*m, 0.1);
  CHECK(m->s().clients[0].spectator);
  CHECK(m->p(0).screen == sv::kScreenMenu);
  CHECK(m->p(0).layout.find("> Join Red Team <") != std::string::npos);
  m->r.client_command(0, "invnext");
  CHECK(m->p(0).layout.find("> Join Blue Team <") != std::string::npos);
  m->r.client_command(0, "invuse");
  CHECK(m->p(0).ctf.side == CtfSide::blue);
  CHECK(!m->s().clients[0].spectator && m->p(0).alive);
  CHECK(m->p(0).screen == sv::kScreenNone);
  CHECK(m->p(0).move.origin[0] == 700 * 8);  // his first life starts at his base
  CHECK(heard(*m, "Ana joined the BLUE team.\n"));
  kill(*m, 0, -1);
  m->r.client_command(0, "observer");
  CHECK(m->s().clients[0].spectator && m->p(0).ctf.side == CtfSide::none);
}

TEST(bots_and_dmflags_131072_seat_a_newcomer_on_the_smaller_side_at_once) {
  auto m = match("dmflags 131072");
  CHECK(sv::ctf_players(m->s(), CtfSide::red) == 2 && sv::ctf_players(m->s(), CtfSide::blue) == 2);
  m->r.client_command(1, "team blue");
  CHECK(sv::ctf_players(m->s(), CtfSide::blue) == 3);
  m->r.connect(5, "Eve", false, false);
  CHECK(m->p(5).ctf.side == CtfSide::red);
  m->r.console("dmflags 0");
  m->r.connect(6, "Bot", false, true);
  CHECK(m->p(6).ctf.side == CtfSide::red);
}

TEST(a_side_wears_its_colour_and_its_names_stand_apart) {
  auto m = match();
  m->r.user_info(0, "skin", "female/jezebel");
  m->r.user_info(2, "skin", "cyborg/oni911");
  run(*m, 0.1);
  CHECK(sv::info_value(m->s().clients[0].userinfo, "skin") == "female/ctf_r");
  CHECK(sv::info_value(m->s().clients[2].userinfo, "skin") == "male/ctf_b");
  CHECK(m->s().world.names_apart);
}

TEST(a_flag_taken_and_brought_home_scores_for_the_side) {
  auto m = match();
  step_to(*m, 0, kBlueX);
  CHECK(m->p(0).ctf.carries == CtfSide::blue);
  CHECK(flag(*m, CtfSide::blue) == CtfFlagAt::carried);
  CHECK(heard(*m, "Ana got the BLUE flag!\n"));
  CHECK(heard(*m, "ctf/flagtk.wav", sv::EventKind::sound));
  CHECK((m->s().world.entities[1].effects & 0x00080000) != 0);  // the blue flag's light
  CHECK(m->s().world.entities[1].worn_model > 0);
  CHECK(m->p(0).frags == 0);
  step_to(*m, 0, kRedX);
  CHECK(m->p(0).ctf.carries == CtfSide::none);
  CHECK(m->s().ctf.captures[0] == 1 && m->s().ctf.captures[1] == 0);
  CHECK(m->p(0).frags == 15 && m->p(1).frags == 10 && m->p(2).frags == 0);
  CHECK(flag(*m, CtfSide::blue) == CtfFlagAt::home);
  CHECK(heard(*m, "Ana captured the BLUE flag!\n"));
  CHECK(m->s().world.entities[1].worn_model == 0);
}

TEST(no_capture_while_the_own_flag_is_away) {
  auto m = match();
  step_to(*m, 0, kBlueX);
  step_to(*m, 2, kRedX);
  CHECK(m->p(0).ctf.carries == CtfSide::blue && m->p(2).ctf.carries == CtfSide::red);
  step_to(*m, 0, kRedX);
  step_to(*m, 2, kBlueX);
  CHECK(m->s().ctf.captures[0] == 0 && m->s().ctf.captures[1] == 0);
  CHECK(m->p(0).ctf.carries == CtfSide::blue);
}

TEST(a_fallen_flag_is_returned_by_its_side_and_the_return_counts_towards_a_capture) {
  auto m = match();
  step_to(*m, 2, kRedX);  // Cy has red's flag
  step_to(*m, 2, 0);
  step_to(*m, 0, kBlueX);  // Ana has blue's
  kill(*m, 2, 1);
  CHECK(m->p(1).frags == 3);  // the frag, and two for the carrier
  CHECK(flag(*m, CtfSide::red) == CtfFlagAt::dropped);
  CHECK(heard(*m, "Cy lost the RED flag!\n"));
  run(*m, 1.5);
  const auto drop =
      std::find_if(std::begin(m->s().drops), std::end(m->s().drops),
                   [](const sv::Q2Drop& d) { return d.live && sv::ctf_flag_item(d.item); });
  CHECK(drop != std::end(m->s().drops));
  step_to(*m, 1, drop->origin.x, drop->origin.y);
  CHECK(flag(*m, CtfSide::red) == CtfFlagAt::home);
  CHECK(heard(*m, "Bea returned the RED flag!\n"));
  CHECK(m->p(1).frags == 4);
  step_to(*m, 0, kRedX);
  CHECK(m->s().ctf.captures[0] == 1);
  CHECK(m->p(1).frags == 4 + 10 + 1 + 2);  // his side's ten and both assists
}

TEST(a_fallen_flag_goes_home_by_itself_after_30_s) {
  auto m = match();
  step_to(*m, 2, kRedX);
  step_to(*m, 2, 0);
  m->r.client_command(2, "observer");
  CHECK(flag(*m, CtfSide::red) == CtfFlagAt::dropped);
  run(*m, 28);
  CHECK(flag(*m, CtfSide::red) == CtfFlagAt::dropped);
  run(*m, 3);
  CHECK(flag(*m, CtfSide::red) == CtfFlagAt::home);
  CHECK(heard(*m, "The RED flag has returned!\n"));
}

TEST(a_carrier_who_leaves_leaves_the_flag) {
  auto m = match();
  step_to(*m, 2, kRedX);
  m->r.drop(2);
  run(*m, 0.2);
  CHECK(flag(*m, CtfSide::red) != CtfFlagAt::carried);
}

TEST(a_kill_by_the_own_flag_pays_one_more) {
  auto m = match();
  step_to(*m, 0, kRedX, 80);
  step_to(*m, 2, kRedX, 160);
  kill(*m, 2, 0);
  CHECK(m->p(0).frags == 2);
  CHECK(heard(*m, "Ana defends the RED flag.\n"));
}

TEST(the_bar_shows_both_flags_the_captures_and_the_players_own_side) {
  auto m = match();
  step_to(*m, 0, kBlueX);
  const auto& w = m->s().world;
  const auto picture = [&](int slot, int stat) {
    return w.images[size_t(w.clients[slot].numbers.stats[size_t(stat)])];
  };
  CHECK(picture(0, 17) == "i_ctf1" && picture(0, 19) == "i_ctf2t");
  CHECK(picture(0, 22) == "i_ctfj" && w.clients[0].numbers.stats[23] == 0);
  CHECK(picture(2, 23) == "i_ctfj" && w.clients[2].numbers.stats[22] == 0);
  step_to(*m, 0, kRedX);
  CHECK(w.clients[2].numbers.stats[18] == 1 && w.clients[2].numbers.stats[20] == 0);
  const std::string board = sv::ctf_scoreboard(m->s());
  CHECK_MSG(board.find("ctf 0 42 0 15 ") != std::string::npos, board);
  CHECK_MSG(board.find("ctf 160 42 2 0 ") != std::string::npos, board);
  CHECK(board.size() <= 1024);
}

TEST(who_is_looked_at_is_named) {
  auto m = match();
  step_to(*m, 0, -200);
  step_to(*m, 2, 0);  // straight ahead of him
  run(*m, 0.5);
  const auto& stats = m->s().world.clients[0].numbers.stats;
  CHECK(stats[27] == gc::protocol::kQ2Cs.general + 2);
  m->r.client_command(0, "id");
  run(*m, 0.5);
  CHECK(stats[27] == 0);
}

TEST(a_mate_is_never_hurt_and_dmflags_262144_spares_his_armour_too) {
  for (const bool spares : {false, true}) {
    auto m = match(spares ? "dmflags 262144" : "");
    for (const int i : {1, 2}) {
      m->p(i).body.armour = sv::SqArmour::body;
      m->p(i).body.armour_count = 100;
      sv::fight_hurt(m->s(), i, 0, {1, 0, 0}, 30, 0, 0);
    }
    CHECK(m->p(1).health == 100);
    CHECK((m->p(1).body.armour_count == 100) == spares);
    CHECK(m->p(2).body.armour_count < 100 && m->p(2).health < 100);
  }
}

TEST(capturelimit_ends_the_level) {
  auto m = match("capturelimit 1");
  step_to(*m, 0, kBlueX);
  CHECK(m->s().intermission_at <= 0);
  step_to(*m, 0, kRedX);
  run(*m, 0.2);
  CHECK(m->s().intermission_at > 0);
  CHECK(heard(*m, "Capturelimit hit.\n"));
}

TEST(sides_go_on_to_the_next_map_and_captures_do_not) {
  auto m = match();
  step_to(*m, 0, kBlueX);
  step_to(*m, 0, kRedX);
  step_to(*m, 0, kBlueX);
  load(*m);
  run(*m, 0.1);
  CHECK(m->p(0).ctf.side == CtfSide::red && m->p(2).ctf.side == CtfSide::blue);
  CHECK(m->s().ctf.captures[0] == 0 && m->p(0).ctf.carries == CtfSide::none);
  CHECK(!m->s().clients[0].spectator);
  // `ctf` waits for the map: then the same players at plain deathmatch, the flags left out.
  m->r.console("ctf 0");
  CHECK(m->s().ctf.on);
  load(*m);
  run(*m, 0.1);
  CHECK(!m->s().ctf.on && m->p(0).ctf.side == CtfSide::none);
  CHECK(!m->s().clients[0].spectator && m->p(0).alive);
  step_to(*m, 0, kBlueX);
  CHECK(m->p(0).ctf.carries == CtfSide::none);
  m->r.console("ctf 1");
  load(*m);
  CHECK(m->s().clients[0].spectator);  // to pick again
}

TEST(the_base_game_knows_nothing_of_flags) {
  auto m = match("", gc::Q2Pack::base);
  CHECK(!m->s().ctf.on && !m->s().clients[0].spectator);
  CHECK(!m->s().world.names_apart);
  step_to(*m, 0, kBlueX);
  CHECK(m->p(0).ctf.carries == CtfSide::none);
}
