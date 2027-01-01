// Quake II's row for the squad (bot/q2/squad_q2.hpp).
//
// ge:summary Quake II's row for the squad: the Quake II client behind a bot's seat
// ge:keywords squad-q2 q2-squad-client q2_client_tick news prints delta-angles use-weapon
// ge:skill bots net shooter
#include "bot/q2/squad_q2.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/q2/arena_q2.hpp"
#include "bot/q2/ctf_q2.hpp"
#include "bot/q2/mirror.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"

namespace shooters_edge::net {

namespace {

namespace dc = shooters_edge::client;
namespace sv2 = shooters_edge::server;

constexpr uint8_t kQ2ButtonUse = 2;  // Quake II's use button in a move's buttons byte
constexpr int kStatFrags = 14;

float angle16(int16_t v) { return static_cast<float>(v) * (360.0f / 65536.0f); }

std::string lower(std::string s) {
  for (char& ch : s)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  return s;
}

std::string side_name(int side) { return side == 1 ? "red" : side == 2 ? "blue" : ""; }

class Q2SquadClient final : public SquadClient {
 public:
  Q2ClientEnd c;
  dc::Demo d;                     // what the server sent, read as it comes (`cfg.into`)
  std::vector<std::string> said;  // every print, in order
  std::string team_name;          // as it joined
  std::string pending;            // a weapon's `use` the brain asked for, sent next tick
  std::function<sh::MoveCmd()> brain;
  std::vector<std::string> centred;  // every centre print, in order
  Ra2Door door;                      // Rocket Arena 2's menus walked (arena_q2.hpp)
  int door_level = -1;

  const dc::DemoState& st() const { return d.state; }

  void tick(int64_t now_us) override {
    c.news.started.clear();  // the mirror read the last tick's sounds
    c.news.effects.clear();
    c.news.stopped.clear();
    c.news.voice.clear();
    if (!pending.empty()) q2_client_command(c, std::exchange(pending, std::string()));
    ask_side(now_us);
    ask_inventory(now_us);
    q2_client_tick(c, now_us);
    for (dc::DemoPrint& p : c.news.prints) said.push_back(std::move(p.text));
    c.news.prints.clear();
    if (!c.news.centre.empty()) centred.push_back(std::exchange(c.news.centre, std::string()));
    if (st().levels != door_level) {  // a new level: the door again, if the server plays arena
      door_level = st().levels;
      door.level();
      door.on = st().game == "arena";
    }
    if (c.stage == ClientStage::active) {
      const std::string key = door.next(st().status_bar, static_cast<int32_t>(now_us / 1000));
      if (!key.empty()) q2_client_command(c, key);
    }
  }
  void command(const std::string& line) override {
    if (line == "disconnect")
      q2_client_stop(c);  // said out of the reliable queue, three times: a goodbye that arrives
    else
      q2_client_command(c, line);
  }
  ClientStage stage() const override { return c.stage; }
  const std::string& refused() const override { return c.refused; }
  bool in_game() const override {
    return c.stage == ClientStage::active && st().player >= 0 && !st().map.empty() &&
           static_cast<size_t>(st().player) < st().players.size() &&
           st().players[static_cast<size_t>(st().player)].present && st().models.size() >= 2;
  }
  std::string map_file() const override {
    return st().map.empty() ? std::string() : "maps/" + st().map + ".bsp";
  }
  std::string gamedir() const override { return st().game; }
  int level() const override { return st().levels; }
  int slot() const override { return st().player; }
  double now() const override { return c.now; }
  const std::vector<std::string>& prints() const override { return said; }
  const std::vector<std::string>& centres() const override { return centred; }
  bool present(int i) const override {
    return i >= 0 && i < 32 && !st().names[static_cast<size_t>(i)].empty();
  }
  std::string name_of(int i) const override {
    return present(i) ? st().names[static_cast<size_t>(i)] : std::string();
  }
  // A team is a look: the slot's model and skin; in capture the flag the side its skin shows.
  std::string team_of(int i) const override {
    if (!present(i)) return {};
    const std::string& look = st().looks[static_cast<size_t>(i)];
    if (q2_ctf_on(st())) return side_name(q2_ctf_side_of_look(look));
    return lower(look);
  }
  bool spectator(int) const override { return false; }
  int frags(int i) const override {
    if (i < 0 || i >= 32) return 0;
    if (st().scores_told) return st().frags[static_cast<size_t>(i)];
    return i == st().player ? st().q2_stats[kStatFrags] : 0;
  }
  std::string team() const override {
    return q2_ctf_on(st()) ? side_name(q2_ctf_side(st())) : team_name;
  }

  // Capture the flag's side ("red", "blue"), asked for with the mod's `team` command and again
  // while it is not seated there (the mod opens its menu to a player who has none).
  static constexpr int64_t kSideAgain_us = 6'000'000;
  int64_t side_at = -kSideAgain_us;
  void ask_side(int64_t now_us) {
    if (c.stage != ClientStage::active || !q2_ctf_on(st())) return;
    if (team_name != "red" && team_name != "blue") return;
    if (side_name(q2_ctf_side(st())) == team_name || now_us - side_at < kSideAgain_us) return;
    side_at = now_us;
    q2_client_command(c, "team " + team_name);
  }
  int health() const override { return st().stats[dc::kStatHealth]; }
  int armour() const override { return st().stats[dc::kStatArmour]; }
  std::string weapon() const override {
    const int g = st().stats[dc::kStatWeapon];
    const int row = g > 0 && static_cast<size_t>(g) < st().models.size()
                        ? q2_row_of_view_model(st().models[static_cast<size_t>(g)])
                        : -1;
    return row >= 0 ? std::string(sv2::kSqWeapons[row].name) : std::string("-");
  }
  double latency() const override { return c.latency; }
  // Its `dmflags` 4 (weapons stay), where the server tells its players.
  bool weapons_stay() const override {
    for (const auto& [k, v] : st().serverinfo)
      if (k == "dmflags") return (std::atoi(v.c_str()) & 4) != 0;
    return false;
  }
  bool rewound() const override {
    for (const auto& [k, v] : st().serverinfo)
      if (k == "sv_antilag") return !v.empty() && v != "0";
    return false;
  }
  bool lobby_waits() const override { return lower(d.match_status) == "standby"; }
  float yaw() const override { return st().angles.y; }
  std::unique_ptr<SquadMirror> mirror() const override {
    auto m = std::make_unique<Q2ClientMirror>();
    m->c = &c;
    return m;
  }
  // Not kept on Quake II yet: the client reads into the squad's recording, its bytes dropped.
  std::vector<uint8_t> recording() override { return {}; }

  // A stock server tells what the player carries only in the inventory it sends when the
  // inventory is opened: opened every few seconds and shut on the next tick (the second `inven`
  // sends nothing), so the bot knows the weapons it picked up. Our server tells it all anyway.
  static constexpr int64_t kInventoryEvery_us = 2'000'000;
  int64_t inventory_at = 0;
  bool inventory_open = false;
  void ask_inventory(int64_t now_us) {
    if (d.arsenal_told || !in_game()) return;
    if (inventory_open || now_us - inventory_at >= kInventoryEvery_us) {
      q2_client_command(c, "inven");
      if (!inventory_open) inventory_at = now_us;
      inventory_open = !inventory_open;
    }
  }

  // The squad's move made Quake II's.
  sh::MoveCmd move() {
    sh::MoveCmd m = brain ? brain() : sh::MoveCmd{};
    // The server turns the view it is sent by its delta angles: send the view less that turn.
    if (d.last_frame >= 0) {
      const dc::Q2View& v = d.views[static_cast<size_t>(d.last_frame & 15)];
      m.angles =
          m.angles - sh::Vec3f{angle16(v.delta[0]), angle16(v.delta[1]), angle16(v.delta[2])};
    }
    if (m.impulse >= 1 && m.impulse <= sv2::kSqWeaponCount)
      pending = std::string("use ") + sv2::kSqWeapons[m.impulse - 1].name;
    m.impulse = 0;
    if ((m.buttons & sh::kButtonJump) != 0) {
      m.up = std::max<int16_t>(m.up, ge::classic::kSqJumpUp);
      m.buttons = static_cast<uint8_t>(m.buttons & ~sh::kButtonJump);
    }
    if ((m.buttons & sh::kButtonUse) != 0)
      m.buttons = static_cast<uint8_t>((m.buttons & ~sh::kButtonUse) | kQ2ButtonUse);
    return m;
  }
};

std::unique_ptr<SquadClient> join(const SeatJoin& j) {
  auto q = std::make_unique<Q2SquadClient>();
  Q2SquadClient* self = q.get();
  Q2ClientConfig cc;
  cc.name = j.name;
  cc.password = j.password;
  // A team that names a look is worn; any other plays deathmatch in the stock look.
  const bool look = j.team.find('/') != std::string::npos;
  if (look) cc.skin = j.team;
  q->team_name = look ? lower(j.team) : j.team;
  cc.bot = true;
  cc.qport = j.qport;
  cc.hand = 2;  // the gun centred, as who plays to win holds it: a shot goes where the view is
  cc.seed = j.seed;
  cc.fetch = false;
  cc.ask_arsenal = true;
  cc.ask_scores = true;
  cc.ask_match = true;  // the lobby's warmup, for its `ready` (lobby_waits)
  cc.ask_feel = true;
  cc.into = &q->d;
  if (j.read_file)
    cc.read_file = [self, read = j.read_file](const std::string& path) {
      return read(self->d.state.game, path);
    };
  q->brain = j.brain;
  cc.brain = [self](int) { return self->move(); };
  q2_client_start(q->c, *j.transport, j.server, cc, 0);
  return q;
}

const ge::shooterbots::BotArsenal& arsenal() { return bots::q2_arsenal(); }
const ge::shooterbots::MapBook& book() { return bots::built_map_book(); }

bool nav_move(const SquadClient& c, sh::MoveSettings& out) {
  const auto* q = dynamic_cast<const Q2SquadClient*>(&c);
  if (q == nullptr) return false;
  const auto& d = q->d;
  out = ge::shooterbots::q2_nav_move(d.state.air_accelerate);
  if (d.last_frame >= 0)
    if (const int pull = d.views[static_cast<size_t>(d.last_frame & 15)].gravity; pull > 0)
      out.gravity = static_cast<float>(pull);
  return true;
}

// Quake II's lifts: a plat raised without the bot (it came onto it at an edge, the plat rose
// alone) is waited for out from under it, as standing in its field holds it up for good (q2dm1's
// tall plat held a bot under it for the rest of a match).
void fighter_setup(ge::shooterbots::Fighter& f) {
  f.bot.pilot.pilot.set.under_plat = true;
  // A lift that comes down into a pool is waited for beside its shaft, up for air (q2dm2's quad:
  // he swam about under it, was pushed down by it and drowned).
  f.bot.pilot.pilot.set.swim_waits = true;
}

void coop_nav(ge::shooterbots::NavSettings& set) {
  set = ge::shooterbots::q2_campaign_nav_settings();
}

const SquadGame kQ2{
    .id = "q2",
    .name = "Quake II",
    .port = 27910,
    .arsenal = &arsenal,
    .book = &book,
    .start_class = "info_player_deathmatch",
    .coop_nav = &coop_nav,
    .leave = "disconnect",
    .nav_move = &nav_move,
    .content = "q2",
    .join = &join,
    .fighter_setup = &fighter_setup,
    .features = "+noroute",
};

}  // namespace

const SquadGame& squad_q2() { return kQ2; }

const Q2ClientEnd* q2_client_of(const SquadClient& c) {
  const auto* q = dynamic_cast<const Q2SquadClient*>(&c);
  return q != nullptr ? &q->c : nullptr;
}

}  // namespace shooters_edge::net
