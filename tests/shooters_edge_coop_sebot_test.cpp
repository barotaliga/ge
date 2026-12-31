// Tests: a sebot client as a co-op campaign's companion (bot/squad/team.hpp's `coop`). Our
// dedicated coop server (games/q1/net/qw_coop_game.hpp) runs the campaign on the fixture halls with
// a start and coop starts, a visitor joins as the person, and a sebot client of `--coop=escort`
// joins beside him: it takes him for its leader, keeps at his shoulder and shoots the rifleman
// that comes for him; helpers plan their way through. And the window's
// campaign: single player turned cooperative for a companion, its coop door opened for a sebot
// client (client/listen/listen.hpp's `listen_coop_port`), the window's player its leader, the game
// single player again once it leaves; a recording of the campaign takes the companion in.
//
// ge:summary Tests: a sebot client as a co-op campaign's companion at the person's shoulder
// ge:keywords test coop co-op sebot companion escort leader dedicated-coop campaign
// ge:skill bots testing
// test-links: bot_company
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "bot/squad/company.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "quakec/entity_text.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/games/q1/client/q1_campaign.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_coop_game.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace se = shooters_edge::net;
namespace gn = ge::net;
namespace gs = ge::server;

constexpr uint16_t kPort = 27500, kClientPort = 27001;

const ge::quakec::Progs& campaign_mod() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(sv::campaign_mod(out, error), error);
    return out;
  }();
  return p;
}

// The fixture halls with a start in the hall and three coop starts beside it; with `army`, a
// rifleman at the hall's east end facing them.
std::vector<uint8_t> halls_bytes(bool army) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  const auto add = [&f](const char* classname, const char* at, const char* angle) {
    ge::bsp::Entity e;
    e.pairs = {{"classname", classname}, {"origin", at}, {"angle", angle}};
    f.entities.push_back(e);
  };
  add("info_player_start", "128 192 40", "0");
  add("info_player_coop", "192 192 40", "0");
  add("info_player_coop", "128 256 40", "0");
  add("info_player_coop", "192 256 40", "0");
  if (army) add("monster_army", "440 192 24", "180");
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(f, ge::bsp::Family::v29, &out, &error), error);
  return out;
}

const std::vector<uint8_t>& coop_halls() {
  static const std::vector<uint8_t> bsp = halls_bytes(false);
  return bsp;
}

const std::vector<uint8_t>& army_halls() {
  static const std::vector<uint8_t> bsp = halls_bytes(true);
  return bsp;
}

std::unique_ptr<cl::LoadedMap> halls_supply(const std::string& name) {
  std::string error;
  return cl::map_from_bytes(coop_halls(), name, error);
}

std::unique_ptr<cl::LoadedMap> army_supply(const std::string& name) {
  std::string error;
  return cl::map_from_bytes(army_halls(), name, error);
}

// Our dedicated coop server on the halls (or the rifleman's), a visitor on node 1 as the person,
// and `count` sebot companions of `coop` on node 2.
struct DedicatedRig {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port, visitor_port;
  std::unique_ptr<se::CoopGame> g;
  se::QwClientEnd visitor;
  se::Beside bots;
  int64_t now = 0;
  std::string error;

  DedicatedRig(const std::string& coop, int count, bool army) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
    gn::open_sim_transport(visitor_port, net, gn::sim_address(1, kClientPort));
    gs::ServerConfig c;
    c.hostname = "coop sebot";
    c.map = "halls";
    c.seed = 7;
    c.rules["sv_coop"] = "1";
    c.rules["skill"] = "1";
    g = se::coop_open(c, error, &campaign_mod(), army ? &army_supply : &halls_supply);
    CHECK_MSG(g != nullptr, error);
    if (!g) return;
    CHECK_MSG(se::coop_serve(*g, port, error), error);
    se::ClientConfig cc;
    cc.name = "visitor";
    se::client_start(visitor, visitor_port, gn::sim_address(0, kPort), cc, 0);
    for (int f = 0; f < 400 && visitor.stage != se::ClientStage::active; f++) run(1);
    CHECK_MSG(visitor.stage == se::ClientStage::active, visitor.refused);
    se::BesideConfig bc;
    bc.game = &se::squad_q1();
    bc.net = &net;
    bc.server = gn::sim_address(0, kPort);
    bc.sides = {{"", 4, count}};
    bc.first_node = 2;
    bc.coop = coop;
    bc.read_file = [army](const std::string&, const std::string& path) {
      return path == "maps/halls.bsp" ? (army ? army_halls() : coop_halls())
                                      : std::vector<uint8_t>{};
    };
    CHECK_MSG(se::beside_start(bots, bc, error), error);
    for (int f = 0; f < 2000 && se::beside_on_map(bots) < count; f++) run(1);
    CHECK(se::beside_on_map(bots) == count);
  }
  ~DedicatedRig() { se::beside_stop(bots); }
  bool up() const { return g != nullptr && !bots.sides.empty(); }
  void run(int n) {
    for (int f = 0; f < n; f++) {
      now += static_cast<int64_t>(sv::kCampaignStep * 1e6);
      gn::sim_advance(net, now);
      se::client_tick(visitor, now);
      se::coop_net_frame(*g, now);
      se::beside_tick(bots, now);
    }
  }
};

}  // namespace

TEST(a_sebot_companion_takes_the_person_for_its_leader_and_keeps_at_his_shoulder) {
  DedicatedRig r("escort", 1, false);
  if (!r.up()) return;
  const sv::RulesCommon& s = *r.g->campaign.server;
  const auto& seat = *r.bots.sides[0]->seats[0];
  const int me = seat.c->slot();
  // The person stands at the start; the companion comes to his shoulder and stays there.
  int near = 0, samples = 0;
  for (int t = 0; t < 30; t++) {
    r.run(25);
    if (seat.fighter == nullptr || me < 0) continue;
    const ge::shooter::Vec3f p = s.sv.edicts[1].origin;  // slot 0: the visitor
    const ge::shooter::Vec3f q = s.sv.edicts[static_cast<size_t>(me) + 1].origin;
    const float dx = p.x - q.x, dy = p.y - q.y;
    near += dx * dx + dy * dy < 400.0f * 400.0f ? 1 : 0;
    samples++;
  }
  CHECK(seat.fighter != nullptr);
  if (seat.fighter == nullptr) return;
  CHECK_MSG(seat.fighter->escort.leader == 0,
            "its leader is slot " + std::to_string(seat.fighter->escort.leader));
  int64_t escorted = 0;  // commands its escort chose a mode for
  for (int64_t n : seat.fighter->escort.stats.commands) escorted += n;
  CHECK_MSG(escorted > 500, std::to_string(escorted) + " commands as an escort");
  CHECK_MSG(samples > 0 && near * 10 >= samples * 8,
            std::to_string(near) + " of " + std::to_string(samples) + " samples near the person");
}

// A monster the companion sees from what its client is sent (its kind by its model, down by its
// death frames): the rifleman facing the person is its foe, and it is shot down.
TEST(a_sebot_companion_shoots_the_monster_that_comes_for_the_person) {
  DedicatedRig r("escort", 1, true);
  if (!r.up()) return;
  const sv::RulesCommon& s = *r.g->campaign.server;
  int army = -1;
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++)
    if (!s.sv.edicts[static_cast<size_t>(e)].free &&
        s.sv.edicts[static_cast<size_t>(e)].solid == ge::shooter::kSolidSlidebox)
      army = e;
  CHECK(army > 0);
  if (army <= 0) return;
  const auto& seat = *r.bots.sides[0]->seats[0];
  bool foe = false;
  for (int t = 0;
       t < 120 && s.sv.edicts[static_cast<size_t>(army)].solid == ge::shooter::kSolidSlidebox;
       t++) {
    r.run(10);
    foe = foe || (seat.fighter != nullptr && seat.fighter->escort.threat == army);
  }
  CHECK_MSG(foe, "the companion never took the rifleman for a threat");
  CHECK_MSG(s.sv.edicts[static_cast<size_t>(army)].solid != ge::shooter::kSolidSlidebox,
            "the rifleman still stands");
}

// The window's campaign on the halls, its port on the company's network (bot/squad/company.hpp).
struct WindowRig {
  cl::SearchPath files;
  se::Company company;
  cl::Listen l;
  bool up = false;

  WindowRig() {
    std::string error;
    std::vector<uint8_t> pak;
    CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", coop_halls()}}, &pak, &error), error);
    CHECK(cl::add_archive(files, "pak0.pak", pak, error));
    cl::ListenOptions opt = se::listen_options();
    opt.console = {"deathmatch 0"};
    se::company_open(company, se::squad_q1(), files, opt);
    std::unique_ptr<cl::LoadedMap> map = halls_supply("halls");
    CHECK(map != nullptr);
    if (!map) return;
    CHECK_MSG(cl::listen_start(l, campaign_mod(), std::move(map), opt, error), error);
    up = l.campaign_host != nullptr && l.server != nullptr;
  }
  ~WindowRig() {
    while (se::company_remove(company)) {
    }
    if (up) cl::listen_stop(l);
  }
  void run(int n) {
    for (int f = 0; f < n && l.server != nullptr; f++) se::company_frame(company, l, {});
  }
};

TEST(the_window_s_campaign_opens_its_coop_door_for_a_sebot_companion) {
  WindowRig w;
  if (!w.up) return;
  cl::Listen& l = w.l;
  const sv::QcServer& q = *sv::qc_of(cl::q1_campaign(l)->server);
  const int coop_global = q.q.layout->g.coop;
  const std::string alone = cl::listen_save_problem(l);
  std::string error;
  CHECK_MSG(se::company_add(w.company, l, "expert", "escort", error), error);
  CHECK(l.door != nullptr && l.companion_coop);
  CHECK(l.server->cvars.find("coop")->on() && !l.server->cvars.find("deathmatch")->on());
  CHECK(se::company_wait(w.company, l));
  w.run(400);
  if (coop_global >= 0) CHECK(ge::quakec::global_float(q.q.vm, coop_global) == 1.0f);
  const se::BotSeat* seat = se::company_seat(w.company, 0);
  CHECK(seat != nullptr && seat->fighter != nullptr && seat->fighter->escort.leader == 0);
  CHECK(cl::listen_save_problem(l).find("companion") != std::string::npos);  // no saving now
  CHECK(se::company_remove(w.company));  // it says goodbye: the game is single player again
  for (int f = 0; f < 200 && l.companion_coop; f++) w.run(1);
  CHECK(!l.companion_coop && !l.server->cvars.find("coop")->on());
  if (coop_global >= 0) CHECK(ge::quakec::global_float(q.q.vm, coop_global) == 0.0f);
  CHECK(cl::listen_save_problem(l) == alone);
  CHECK(!l.prints.empty() && l.prints.back() == "You play alone again.\n");
}

// `record` in the window's campaign, then a companion: the recording is a multiview one, and the
// companion comes into it named, with his own frames, so a viewer can follow his view.
TEST(a_campaign_s_recording_takes_in_a_sebot_companion_named_and_followed) {
  WindowRig w;
  if (!w.up) return;
  cl::Listen& l = w.l;
  cl::ListenRecorder r;
  cl::record_listen_begin(r, l, 0);
  std::vector<uint8_t> bytes;
  int played = 0;
  const auto frame = [&] {
    if (l.server == nullptr || l.map_changed) return;
    w.run(1);
    if (l.server == nullptr || l.map_changed) return;
    played++;
    cl::record_listen_frame(r, l);
    bytes.insert(bytes.end(), r.ready.begin(), r.ready.end());
    r.ready.clear();
  };
  for (int i = 0; i < 3; i++) frame();
  std::string error;
  CHECK_MSG(se::company_add(w.company, l, "expert", "escort", error), error);
  for (int i = 0; i < 3000 && se::company_on_map(w.company) < 1; i++) frame();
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

TEST(a_sebot_helper_works_the_level_s_way_through_among_the_people) {
  DedicatedRig r("helper", 2, false);
  if (!r.up()) return;
  r.run(750);
  // Each one a helper of the party: its way through planned, the visitor its people, no new
  // start asked for on a map it can walk.
  for (const auto& side : r.bots.sides)
    for (const auto& seat : side->seats) {
      CHECK(seat->work != nullptr);
      if (seat->work == nullptr) continue;
      CHECK_MSG(seat->work->way.stats.plans > 10,
                std::to_string(seat->work->way.stats.plans) + " plans");
      CHECK(seat->work->strand.kills == 0);
      CHECK(seat->fighter != nullptr && seat->fighter->escort.leader < 0);
    }
}
