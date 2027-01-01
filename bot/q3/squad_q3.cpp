// Quake III Arena's row for the squad (bot/q3/squad_q3.hpp).
//
// ge:summary Quake III Arena's row for the squad: the Quake III Arena client behind a bot's seat
// ge:keywords squad-q3 q3-squad-client q3_client_receive q3_client_frame server-commands scores
// ge:skill bots net shooter
#include "bot/q3/squad_q3.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/q3/arena_q3.hpp"
#include "bot/q3/mirror.hpp"
#include "net/transport.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q3/bots/q3_arsenal.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_hand.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
namespace cp = ge::classic::protocol;

constexpr int32_t kMoveGapMs = 8;         // 125 moves a second at most, as the game's own client
constexpr int32_t kLoadingGapMs = 50;     // while the level loads: the server hears the client
constexpr int32_t kScoresEveryMs = 4000;  // a glance at the scoreboard
constexpr int32_t kSideAgainMs = 6000;    // a side asked again while not seated on it (the server
                                          // refuses a change within 5 s of the last)
constexpr int kFullPush = 400;            // the squad's axis at a full key
constexpr char kNameMark = '\x19';        // sets a speaker's name off from what he says

int8_t axis(int units) {
  return static_cast<int8_t>(std::clamp(units * 127 / kFullPush, -127, 127));
}

// Colours (`^` and a character) and name marks out.
std::string plain(std::string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      i++;
      continue;
    }
    if (text[i] == kNameMark) continue;
    out += text[i];
  }
  return out;
}

// The words of a server command after its first: the quoted text, quotes off.
std::string_view said_part(std::string_view line, size_t from) {
  std::string_view rest = line.substr(std::min(from, line.size()));
  while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
  if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"')
    rest = rest.substr(1, rest.size() - 2);
  return rest;
}

const char* side_name(int team) {
  return team == gc::kQ3TeamRed ? "red" : team == gc::kQ3TeamBlue ? "blue" : "";
}

class Q3SquadClient final : public SquadClient {
 public:
  Q3ClientEnd end;
  gn::Transport* socket = nullptr;
  int64_t now_us = 0;
  std::vector<std::string> said;     // every line, in order
  std::vector<std::string> centred;  // every centre print, colours off, lines kept
  std::string team_name;             // as it joined
  std::string refusal;
  std::function<sh::MoveCmd()> brain;
  gc::Q3WeaponHand hand;
  int levels = 0;
  int32_t move_ms = -1000000, move_time = 0, snapshot_ms = 0, scores_ms = -1000000;
  uint64_t snapshots_seen = 0;
  int32_t server_time = 0;  // the server time now, by this client's clock
  double latency_s = 0.1;
  int side_asked = -1;      // the level whose side was last asked for
  int32_t side_ask_ms = 0;  // when it was last asked for: asked again while the server has not
                            // seated it (a side asked too soon after joining is refused)
  std::array<int32_t, 64> scores{};
  bool scores_told = false;
  bool recording_kept = false;
  Q3ClientConfig joined;  // how it joined, kept for a join again with what a refusal asked for
  gn::Address server;
  std::string version_asked;  // the client version a Rocket Arena server's refusal named
  Ra3Door door;

  int32_t ms() const { return static_cast<int32_t>(now_us / 1000); }
  const std::string& config(int i) const { return end.stream.game.strings[static_cast<size_t>(i)]; }
  std::string server_info(const char* key) const {
    return cp::info_get(config(kQ3CsServerInfo), key);
  }
  const std::string& player_info(int i) const { return config(server::kQ3CsPlayers + i); }
  int side_of(int i) const { return std::atoi(cp::info_get(player_info(i), "t").c_str()); }
  bool team_game() const { return std::atoi(server_info("g_gametype").c_str()) >= gc::kQ3GameTeam; }

  void hear(const std::string& command) {
    const std::string line = q3_squad_line(command);
    if (!line.empty()) said.push_back(line);
    if (command.compare(0, 3, "cp ") == 0) centred.push_back(plain(said_part(command, 3)));
    if (command.compare(0, 7, "scores ") == 0) read_scores(command);
    door.hear(command);
  }

  void read_scores(const std::string& line) {
    std::vector<int32_t> n;
    for (size_t at = 7; at < line.size();) {
      char* stop = nullptr;
      const long v = std::strtol(line.c_str() + at, &stop, 10);
      if (stop == line.c_str() + at) break;
      n.push_back(static_cast<int32_t>(v));
      at = static_cast<size_t>(stop - line.c_str());
    }
    if (n.size() < 3) return;
    const int32_t listed = n[0];
    for (int32_t k = 0; k < listed && 3 + static_cast<size_t>(k) * 14 + 1 < n.size(); k++) {
      const int32_t slot = n[3 + static_cast<size_t>(k) * 14];
      if (slot >= 0 && slot < 64)
        scores[static_cast<size_t>(slot)] = n[3 + static_cast<size_t>(k) * 14 + 1];
    }
    scores_told = true;
  }

  void tick(int64_t t_us) override {
    now_us = t_us;
    const int32_t now = ms();
    uint8_t bytes[16384];
    gn::Address from;
    for (;;) {
      const int size = gn::transport_receive(*socket, bytes, sizeof bytes, from, now_us);
      if (size <= 0) break;
      q3_client_receive(end, from, std::span<const uint8_t>(bytes, static_cast<size_t>(size)), now);
    }
    q3_client_frame(end, now);
    for (const Q3ClientEvent& e : end.events) {
      switch (e.kind) {
        case Q3ClientEvent::Kind::game_state:
          levels++;
          scores_told = false;
          hand = {};
          door.level();
          door.on = server_info("gamename") == "arena" &&
                    server_info("g_version").compare(0, 4, "RA3 ") == 0;
          break;
        case Q3ClientEvent::Kind::command:
          hear(e.text);
          break;
        case Q3ClientEvent::Kind::printed:
          if (!e.text.empty()) said.push_back(plain(e.text));
          break;
        case Q3ClientEvent::Kind::refused:
        case Q3ClientEvent::Kind::dropped:
          refusal = plain(e.text);
          break;
        default:
          break;
      }
    }
    end.events.clear();
    end.notes.clear();
    rejoin_with_version();
    if (end.snapshots != snapshots_seen) {
      snapshots_seen = end.snapshots;
      snapshot_ms = now;
      if (end.ping_ms < 999) latency_s += (end.ping_ms * 0.001 - latency_s) * 0.1;
    }
    server_time = std::max(end.stream.newest.server_time + (now - snapshot_ms), move_time);
    if (end.stage == Q3ClientStage::active) {
      // A team game's side, asked for at each level and again while it is not where it asked.
      const int me = slot();
      const bool seated = me >= 0 && present(me) && side_name(side_of(me)) == team_name;
      if (team_game() && (team_name == "red" || team_name == "blue") &&
          (side_asked != levels || (!seated && now - side_ask_ms >= kSideAgainMs))) {
        side_asked = levels;
        side_ask_ms = now;
        q3_client_command(end, "team " + team_name);
      }
      // A Rocket Arena server's door: start, then the scrambled joins keyed by its own `ec`.
      if (door.on && me >= 0) {
        door.clan = !team_name.empty();
        door.slot = me;
        door.key = std::atoi(cp::info_get(player_info(me), "ec").c_str());
        if (const std::string say = door.next(now); !say.empty()) q3_client_command(end, say);
      }
      if (now - scores_ms >= kScoresEveryMs) {
        scores_ms = now;
        q3_client_command(end, "score");
      }
    }
    const int32_t gap = end.stage == Q3ClientStage::active ? kMoveGapMs : kLoadingGapMs;
    if (end.stage >= Q3ClientStage::primed && now - move_ms >= gap) {
      move_ms = now;
      const Q3Command m = move(now);
      move_time = m.server_time;
      q3_client_move(end, m, now);
    }
  }
  // A Rocket Arena server refuses a client that does not name the mod's client version and names
  // its own: join again, once, saying it.
  void rejoin_with_version() {
    if (!version_asked.empty() || end.stage >= Q3ClientStage::connected) return;
    version_asked = ra3_version_of_refusal(refusal);
    if (version_asked.empty()) return;
    cp::info_set(joined.info, "cg_version", version_asked);
    refusal.clear();
    q3_client_start(end, joined, [this](const gn::Address& to, std::span<const uint8_t> d) {
      gn::transport_send(*socket, to, d.data(), d.size(), now_us);
    });
    q3_client_connect(end, server, ms());
  }
  void command(const std::string& line) override { q3_client_command(end, line); }
  ClientStage stage() const override {
    switch (end.stage) {
      case Q3ClientStage::idle:
        return ClientStage::dropped;
      case Q3ClientStage::asking:
        return ClientStage::challenge;
      case Q3ClientStage::connecting:
        return ClientStage::connect;
      case Q3ClientStage::connected:
      case Q3ClientStage::primed:
        return ClientStage::signon;
      case Q3ClientStage::active:
        return ClientStage::active;
    }
    return ClientStage::dropped;
  }
  const std::string& refused() const override { return refusal; }
  bool in_game() const override {
    return end.stage == Q3ClientStage::active && end.stream.newest.valid && end.stream.has_game &&
           !server_info("mapname").empty();
  }
  std::string map_file() const override {
    const std::string name = server_info("mapname");
    return name.empty() ? std::string() : "maps/" + name + ".bsp";
  }
  std::string gamedir() const override { return cp::info_get(config(kQ3CsSystemInfo), "fs_game"); }
  int level() const override { return levels; }
  int slot() const override { return end.stream.has_game ? end.stream.game.client : -1; }
  double now() const override { return static_cast<double>(server_time) * 0.001; }
  const std::vector<std::string>& prints() const override { return said; }
  const std::vector<std::string>& centres() const override { return centred; }
  bool present(int i) const override { return i >= 0 && i < 64 && !player_info(i).empty(); }
  std::string name_of(int i) const override {
    return present(i) ? plain(cp::info_get(player_info(i), "n")) : std::string();
  }
  std::string team_of(int i) const override {
    if (!present(i)) return {};
    if (door.on) return arena_side(i);
    return side_name(side_of(i));
  }
  // On a Rocket Arena 3 server: the player's arena and its team there, as its info says (a team's
  // number comes keyed, the same for everyone on it), so a clan arena's side are friends and a
  // duel's two players are not.
  std::string arena_side(int i) const {
    const std::string& info = player_info(i);
    return "arena " + cp::info_get(info, "a") + " team " + cp::info_get(info, "t");
  }
  bool spectator(int i) const override { return present(i) && side_of(i) == gc::kQ3TeamSpectator; }
  int frags(int i) const override {
    if (i == slot()) return end.stream.newest.player.persistant[gc::kQ3PersScore];
    return i >= 0 && i < 64 ? scores[static_cast<size_t>(i)] : 0;
  }
  // Its side in a team game; in any other its squad's name, which no player's side matches.
  std::string team() const override {
    const int me = slot();
    if (door.on && me >= 0 && present(me)) return arena_side(me);
    return team_game() && me >= 0 && present(me) ? team_of(me) : team_name;
  }
  int health() const override { return end.stream.newest.player.stats[gc::kQ3StatHealth]; }
  int armour() const override { return q3_player_of(end.stream).stats[gc::kQ3StatArmor]; }
  std::string weapon() const override {
    const int32_t w = end.stream.newest.player.weapon;
    return w > gc::kQ3WeaponNone && w < gc::kQ3WeaponCount ? std::string(gc::q3_arm(w).name)
                                                           : std::string("-");
  }
  double latency() const override { return latency_s; }
  bool rewound() const override {
    const std::string v = server_info("sv_antilag");
    return !v.empty() && v != "0";
  }
  bool lobby_waits() const override { return false; }
  float yaw() const override { return end.stream.newest.player.view_angles[1]; }
  std::unique_ptr<SquadMirror> mirror() const override {
    auto m = std::make_unique<Q3ClientMirror>();
    m->c = &end;
    m->server_time = &server_time;
    m->scores = &scores;
    return m;
  }
  std::vector<uint8_t> recording() override {
    if (!recording_kept) return {};
    q3_client_record_stop(end);
    recording_kept = false;
    return std::exchange(end.recording.bytes, {});
  }

  // The squad's move made the game's.
  Q3Command move(int32_t now) {
    const Q3Snapshot& snap = end.stream.newest;
    Q3Command out{};
    out.server_time = std::max(snap.server_time + (now - snapshot_ms), move_time + 1);
    const bool in = end.stage == Q3ClientStage::active && snap.valid;
    const sh::MoveCmd m = in && brain ? brain() : sh::MoveCmd{};
    const gc::Q3PlayerState ps = q3_player_of(end.stream);
    if (in) {
      gc::q3_hand_look(hand, ps, true);
      if (m.impulse > gc::kQ3WeaponNone && m.impulse < gc::kQ3WeaponCount)
        gc::q3_hand_pick(hand, ps, m.impulse);
    }
    // The server adds the turn it holds for the player: send the view less that turn.
    const float view[3] = {m.angles.x, m.angles.y, m.angles.z};
    for (int k = 0; k < 3; k++)
      out.angles[k] = (gc::q3_angle_to_short(view[k]) - (in ? ps.delta_angles[k] : 0)) & 65535;
    out.forward_move = axis(m.forward);
    out.right_move = axis(m.side);
    out.up_move = (m.buttons & sh::kButtonJump) != 0 ? int8_t{127} : axis(m.up);
    if ((m.buttons & sh::kButtonAttack) != 0) out.buttons |= gc::kQ3ButtonAttack;
    if ((m.buttons & sh::kButtonUse) != 0) out.buttons |= gc::kQ3ButtonUseHoldable;
    if (out.buttons != 0 || out.forward_move != 0 || out.right_move != 0 || out.up_move != 0)
      out.buttons |= gc::kQ3ButtonAny;
    out.weapon = static_cast<uint8_t>(hand.wanted > 0 ? hand.wanted : ps.weapon);
    return out;
  }
};

std::unique_ptr<SquadClient> join(const SeatJoin& j) {
  auto q = std::make_unique<Q3SquadClient>();
  q->socket = j.transport;
  q->team_name = j.team;
  q->brain = j.brain;
  Q3ClientConfig cc;
  cc.qport = j.qport;
  std::string info;
  cp::info_set(info, "name", j.name);
  cp::info_set(info, "rate", "25000");
  cp::info_set(info, "snaps", "20");
  cp::info_set(info, "model", "sarge");
  cp::info_set(info, "headmodel", "sarge");
  cp::info_set(info, "handicap", "100");
  cp::info_set(info, "color1", std::to_string(j.colour));
  cp::info_set(info, "color2", "5");
  if (!j.password.empty()) cp::info_set(info, "password", j.password);
  cp::info_set(info, cp::kInfoBotKey, "1");
  if (j.team == "red" || j.team == "blue") cp::info_set(info, "teampref", j.team);
  cc.info = info;
  // A server that checks packs is shown the player's own of the folder it plays (Team Arena's, a
  // mod's over the base game's), as the game's client shows them.
  if (j.packs)
    cc.packs_for = [packs = j.packs](std::string_view system, ge::gen3::PackList& mine) {
      const ge::vfs::SearchPath* files = packs(cp::info_get(std::string(system), "fs_game"));
      if (files == nullptr) return;
      mine.packs = q3_packs_mounted(*files);
      ge::gen3::packs_want(mine.packs, *files, "");
    };
  Q3SquadClient* self = q.get();
  q3_client_start(q->end, cc, [self](const gn::Address& to, std::span<const uint8_t> d) {
    gn::transport_send(*self->socket, to, d.data(), d.size(), self->now_us);
  });
  if (j.record) {
    q3_client_record(q->end);
    q->recording_kept = true;
  }
  q->joined = cc;
  q->server = j.server;
  q3_client_connect(q->end, j.server, 0);
  return q;
}

const ge::shooterbots::BotArsenal& arsenal() { return bots::q3_arsenal(); }
const ge::shooterbots::MapBook& book() { return bots::built_map_book(); }

// The game's ground and air as the nav plans with it: Quake II's (its friction, a jump's flight
// barely steered, its swim and water jump) at the game's own top speed and friction.
bool nav_move(const SquadClient&, sh::MoveSettings& out) {
  out = ge::shooterbots::q2_nav_move(0);
  out.maxspeed = static_cast<float>(gc::kQ3DefaultSpeed);
  out.friction = gc::kQ3Friction;
  out.water_waist = 1;  // its water levels read at its own heights (its eyes 26 up)
  out.water_eyes = 26;
  return true;
}

const SquadGame kQ3{
    .id = "q3",
    .name = "Quake III Arena",
    .port = 27960,
    .arsenal = &arsenal,
    .book = &book,
    .start_class = "info_player_deathmatch",
    .nav_move = &nav_move,
    .content = "q3",
    .join = &join,
};

}  // namespace

const SquadGame& squad_q3() { return kQ3; }

const Q3ClientEnd* q3_client_of(const SquadClient& c) {
  const auto* q = dynamic_cast<const Q3SquadClient*>(&c);
  return q != nullptr ? &q->end : nullptr;
}

std::string q3_squad_line(const std::string& command) {
  const std::string_view line = command;
  const auto starts = [&](std::string_view word) {
    return line.size() > word.size() && line.compare(0, word.size(), word) == 0 &&
           line[word.size()] == ' ';
  };
  if (starts("print") || starts("cp")) {
    std::string text = plain(said_part(line, line.find(' ')));
    while (!text.empty() && (text.back() == '\n' || text.back() == ' ')) text.pop_back();
    return text.empty() ? std::string() : text + "\n";
  }
  if (starts("chat")) return plain(said_part(line, 5)) + "\n";
  if (starts("tchat")) {
    // "(name) (place): words" with marks and colours: the place left out.
    const std::string text = plain(said_part(line, 6));
    const size_t close = text.find(')');
    const size_t colon = text.find(": ", close == std::string::npos ? 0 : close);
    if (text.empty() || text[0] != '(' || close == std::string::npos || colon == std::string::npos)
      return text + "\n";
    return text.substr(0, close + 1) + text.substr(colon) + "\n";
  }
  return {};
}

}  // namespace shooters_edge::net
