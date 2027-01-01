// QuakeWorld's row for the squad (bot/q1/squad_q1.hpp).
//
// ge:summary QuakeWorld's row for the squad: the QuakeWorld client behind a bot's seat
// ge:keywords squad-q1 qw-squad-client client_start client_tick userinfos stats serverinfo
// ge:skill bots net shooter
#include "bot/q1/squad_q1.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/q1/mirror.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q1/bots/q1_maps.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/profiles/items.hpp"

namespace shooters_edge::net {

namespace {

namespace cs = shooters_edge::client;

class QwSquadClient final : public SquadClient {
 public:
  QwClientEnd c;
  ClientRecorder rec;

  void tick(int64_t now_us) override { client_tick(c, now_us); }
  void command(const std::string& line) override { client_command(c, line); }
  ClientStage stage() const override { return c.stage; }
  const std::string& refused() const override { return c.refused; }
  bool in_game() const override {
    return c.stage == ClientStage::active && c.playernum >= 0 && c.player_seen[c.playernum] &&
           c.models.size() >= 2;
  }
  std::string map_file() const override { return c.models.size() >= 2 ? c.models[1] : ""; }
  std::string gamedir() const override { return c.gamedir; }
  int level() const override { return c.spawncount; }
  int slot() const override { return c.playernum; }
  double now() const override { return c.now; }
  const std::vector<std::string>& prints() const override { return c.prints; }
  const std::vector<std::string>& centres() const override { return c.centerprints; }
  bool present(int i) const override { return i >= 0 && i < 32 && !c.userinfos[i].empty(); }
  std::string name_of(int i) const override {
    return present(i) ? info_get(c.userinfos[i], "name") : std::string();
  }
  std::string team_of(int i) const override {
    return present(i) ? info_get(c.userinfos[i], "team") : std::string();
  }
  bool spectator(int i) const override {
    return present(i) && !info_get(c.userinfos[i], "*spectator").empty();
  }
  int frags(int i) const override { return i >= 0 && i < 32 ? c.frags[i] : 0; }
  // The side the server seated it on (a mod that picks sides writes it into the user info), else
  // the one it asked for.
  std::string team() const override {
    // In a free for all each is a side of his own, whatever team names the players' infos carry.
    if (!info_get(c.serverinfo, "deathmatch").empty() &&
        std::atoi(info_get(c.serverinfo, "deathmatch").c_str()) != 0 &&
        std::atoi(info_get(c.serverinfo, "teamplay").c_str()) == 0)
      return c.cfg.name;
    const std::string seated = present(c.playernum) ? team_of(c.playernum) : std::string();
    return seated.empty() ? c.cfg.team : seated;
  }
  int health() const override { return c.stats[cs::kStatHealth]; }
  int armour() const override { return c.stats[cs::kStatArmour]; }
  std::string weapon() const override {
    return shooters_edge::profiles::q1_weapon_name(c.stats[cs::kStatActiveWeapon], "-");
  }
  double latency() const override { return c.latency_avg; }
  // The server's `sv_antilag` 1 or 2 rewinds hitscan.
  bool rewound() const override {
    const std::string antilag = info_get(c.serverinfo, "sv_antilag");
    return !antilag.empty() && antilag != "0";
  }
  // The deathmatch modes that leave weapons lying: 2, 3 (duels and 2on2) and 5.
  bool weapons_stay() const override { return q1_weapons_stay(c.serverinfo); }
  // A lobby's warmup says "Standby" in the server's info.
  bool lobby_waits() const override { return info_get(c.serverinfo, "status") == "Standby"; }
  float yaw() const override { return c.set_angles[1]; }
  std::unique_ptr<SquadMirror> mirror() const override {
    auto m = std::make_unique<ClientMirror>();
    m->c = &c;
    return m;
  }
  std::vector<uint8_t> recording() override {
    if (c.record == nullptr) return {};
    record_stop(rec);
    c.record = nullptr;
    return rec.bytes;
  }
};

std::unique_ptr<SquadClient> join(const SeatJoin& j) {
  auto q = std::make_unique<QwSquadClient>();
  ClientConfig cc;
  cc.name = j.name;
  cc.team = j.team;
  cc.topcolor = cc.bottomcolor = j.colour;
  cc.extra_info.emplace_back(ge::classic::protocol::kInfoBotKey, "1");
  if (!j.password.empty()) cc.extra_info.emplace_back("password", j.password);
  cc.qport = j.qport;
  cc.seed = j.seed;
  cc.files = {"skins/base.pcx"};  // a bot needs no skin: never wait on its download
  cc.read_file = j.read_file;
  cc.brain = [brain = j.brain](int) { return brain(); };
  client_start(q->c, *j.transport, j.server, cc, 0);
  if (j.record) {
    record_start(q->rec, false);
    q->c.record = &q->rec;
  }
  return q;
}

const ge::shooterbots::BotArsenal& arsenal() { return bots::first_arsenal(); }
const ge::shooterbots::MapBook& book() { return bots::quake_maps(); }

void coop_nav(ge::shooterbots::NavSettings& set) { set = ge::shooterbots::campaign_nav_settings(); }

const SquadGame kQ1{
    .id = "q1",
    .name = "QuakeWorld",
    .port = 27500,
    .arsenal = &arsenal,
    .book = &book,
    .start_class = "info_player_deathmatch",
    .coop_nav = &coop_nav,
    .leave = "drop",
    .nav_move = nullptr,
    .content = "q1",
    .join = &join,
};

}  // namespace

const SquadGame& squad_q1() { return kQ1; }

const QwClientEnd* qw_client_of(const SquadClient& c) {
  const auto* q = dynamic_cast<const QwSquadClient*>(&c);
  return q != nullptr ? &q->c : nullptr;
}

}  // namespace shooters_edge::net
