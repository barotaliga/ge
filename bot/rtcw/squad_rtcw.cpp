// ge:summary Return to Castle Wolfenstein's row for the standalone bots: join, class, move, talk
// ge:keywords sebot-rtcw squad-rtcw choose-class ask-side turn-towards rtcw_squad_line scores
// ge:skill bots net shooter
// ge:test tests/rtcw_sebot_test.cpp
#include "bot/rtcw/squad_rtcw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/rtcw/arsenal_rtcw.hpp"
#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "net/transport.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_packs.hpp"

namespace shooters_edge::net {

namespace {

namespace g3 = ge::gen3;
namespace gc = ge::classic;

struct Pace {
  int32_t move_ms = 8, loading_ms = 50;
  int32_t scores_ms = 4000, rules_ms = 1000;
  int32_t side_again_ms = 6000, side_apart_ms = 250;  // a slot after the other
  int32_t lies_ms = 6000;                             // waiting for a medic
  int32_t stuck_ms = 300, press_ms = 200;
  int32_t jammed_ms = 1500, aside_ms = 500;  // two in one doorway: each a step another way
};
constexpr Pace kPace;
constexpr float kFullKey = 400;    // the brain's axis with a key held
constexpr float kTurnRate = 0.4f;  // degrees a millisecond, a tool's hand
constexpr float kOnTarget = 3;     // degrees
constexpr int32_t kFewRounds = 8;  // in the magazine

const char* side_word(int32_t side) {
  constexpr const char* kWords[] = {"", "red", "blue"};
  return side == kRtcwSideAxis || side == kRtcwSideAllies ? kWords[side] : "";
}
int32_t side_named(std::string_view name) {
  if (g3::same_text(name, "red") || g3::same_text(name, "axis")) return kRtcwSideAxis;
  return g3::same_text(name, "blue") || g3::same_text(name, "allies") ? kRtcwSideAllies : 0;
}

// The class in a match's skin: `multi_axis/redengineer1`.
int32_t class_in(std::string_view skin) {
  constexpr std::pair<std::string_view, int32_t> kNames[] = {{"soldier", gc::kRtcwMpSoldier},
                                                             {"medic", gc::kRtcwMpMedic},
                                                             {"engineer", gc::kRtcwMpEngineer},
                                                             {"lieutenant", gc::kRtcwMpLieutenant}};
  for (const auto& [name, id] : kNames)
    if (skin.find(name) != std::string_view::npos) return id;
  return -1;
}

int8_t key(int units) {
  return int8_t(std::lround(std::clamp(float(units) / kFullKey, -1.f, 1.f) * 127));
}

float half_turn(float degrees) { return degrees - 360 * std::round(degrees / 360); }

class RtcwSquadClient final : public SquadClient {
 public:
  RtcwMpClientEnd end;
  std::unique_ptr<RtcwBotSeat> seat = std::make_unique<RtcwBotSeat>();
  gn::Transport* socket = nullptr;
  std::function<sh::MoveCmd()> brain;
  std::string wanted_team, refusal;
  std::vector<std::string> lines, middles;
  int64_t clock_us = 0;
  uint64_t snapshots = 0;
  int levels = 0;
  bool records = false;
  double round_trip = 0.1;

  int32_t snapshot_ms = 0, last_move_time = 0, moved_ms = -kPace.loading_ms;
  int32_t scores_asked = -kPace.scores_ms, rules_read = -kPace.rules_ms;
  int32_t in_since = -1, side_asked = 0;  // in this level; when it last asked for a side (0 never)

  // The hands.
  int32_t gun = 0;      // the weapon asked for
  sh::Vec3f view;       // the view last sent
  int32_t fell_ms = 0;  // 0: it stands
  sh::Vec3f walked_from;
  int32_t walked_ms = 0;

  int32_t now_ms() const { return int32_t(clock_us / 1000); }
  const std::string& text(int32_t n) const { return end.stream.game.strings[size_t(n)]; }
  std::string server_says(const char* key_name) const {
    return g3::info_get(text(g3::kCsServerInfo), key_name);
  }
  std::string player_says(int i, const char* key_name) const {
    return i < 0 || i >= kRtcwMaxClients ? "" : g3::info_get(text(kRtcwMatchPlayers + i), key_name);
  }
  int32_t side_at(int i) const { return g3::read_int(player_says(i, "t")); }

  void send(const gn::Address& to, std::span<const uint8_t> data) {
    gn::transport_send(*socket, to, data.data(), data.size(), clock_us);
  }

  void take_scores(std::string_view command) {
    constexpr size_t kHead = 4, kEach = 8;  // `scores n axis allies`, then a player's numbers
    const std::vector<std::string_view> words = g3::split_words(command);
    for (size_t at = kHead; at + kEach <= words.size(); at += kEach)
      if (const int32_t who = g3::read_int(words[at]); who >= 0 && who < kRtcwMaxClients)
        seat->scores[size_t(who)] = g3::read_int(words[at + 1]);
  }

  void take(const g3::ClientEvent& e) {
    using Kind = g3::ClientEvent::Kind;
    if (e.kind == Kind::game_state) {
      ++levels;
      in_since = -1;
      side_asked = gun = fell_ms = 0;
      rules_read = now_ms() - kPace.rules_ms;
      seat->scores = {};
    } else if (e.kind == Kind::command) {
      if (e.text.starts_with("scores ")) take_scores(e.text);
      std::string line = rtcw_squad_line(e.text);
      if (line.empty()) return;
      if (e.text.starts_with("cp ")) {
        // Work that takes a while is told over and over: once is enough.
        std::string middle = line.substr(0, line.size() - 1);
        if (!middles.empty() && middles.back() == middle) return;
        middles.push_back(std::move(middle));
      }
      lines.push_back(std::move(line));
    } else if (e.kind == Kind::printed) {
      if (!e.text.empty()) lines.push_back(g3::clean_text(e.text) + "\n");
    } else if (e.kind == Kind::refused || e.kind == Kind::dropped) {
      refusal = g3::clean_text(e.text);
    }
  }

  void tick(int64_t now_us) override {
    clock_us = now_us;
    const int32_t now = now_ms();
    std::array<uint8_t, 16384> datagram;
    gn::Address from;
    for (int size = 0; (size = gn::transport_receive(*socket, datagram.data(), datagram.size(),
                                                     from, now_us)) > 0;)
      g3::client_receive(end, from, std::span<const uint8_t>(datagram).first(size_t(size)), now);
    g3::client_frame(end, now);
    for (const g3::ClientEvent& e : std::exchange(end.events, {})) take(e);
    end.notes.clear();
    if (end.snapshots != snapshots) {
      snapshots = end.snapshots;
      snapshot_ms = now;
      constexpr int32_t kUnmeasured = 999;
      if (end.ping_ms < kUnmeasured) round_trip += 0.1 * (end.ping_ms * 0.001 - round_trip);
    }
    seat->server_time = std::max(end.stream.newest.server_time + now - snapshot_ms, last_move_time);
    if (end.stage == g3::ClientStage::active) in_the_level(now);
    const bool loading = end.stage != g3::ClientStage::active;
    if (end.stage < g3::ClientStage::primed ||
        now - moved_ms < (loading ? kPace.loading_ms : kPace.move_ms))
      return;
    moved_ms = now;
    const RtcwCommand move = next_move(now);
    last_move_time = move.server_time;
    g3::client_move(end, move, now);
  }

  void in_the_level(int32_t now) {
    if (in_since < 0) in_since = now;
    if (slot() >= sh::kMaxClients) {
      refusal = "the server has over " + std::to_string(sh::kMaxClients) +
                " places taken and the bots count no further; next: join with fewer players there";
      g3::client_disconnect(end, now);
      return;
    }
    if (now - rules_read >= kPace.rules_ms) {
      rules_read = now;
      seat->told = rtcw_told(end.stream.game.strings);
    }
    if (now - scores_asked >= kPace.scores_ms) {
      scores_asked = now;
      g3::client_command(end, "score");
    }
    ask_side(now);
  }

  void ask_side(int32_t now) {
    const int32_t me = slot();
    if (me < 0 || !end.stream.newest.valid || now - in_since < (me % 8) * kPace.side_apart_ms)
      return;
    std::array<int32_t, 4> heads{};
    std::array<std::array<int32_t, 4>, 4> played{};
    for (int i = 0; i < kRtcwMaxClients; ++i) {
      if (i == me || !present(i)) continue;
      const int32_t side = std::clamp(side_at(i), 0, 3);
      ++heads[size_t(side)];
      if (const int32_t c = class_in(player_says(i, "model")); c >= 0)
        ++played[size_t(side)][size_t(c)];
    }
    int32_t side = side_named(wanted_team);
    const int32_t sits = side_at(me);
    if (sits == kRtcwSideAxis || sits == kRtcwSideAllies)
      if (side == 0 || side == sits) return;
    if (side_asked != 0 && now - side_asked < kPace.side_again_ms) return;
    side_asked = now;
    if (side == 0)
      side = heads[kRtcwSideAllies] <= heads[kRtcwSideAxis] ? kRtcwSideAllies : kRtcwSideAxis;
    // The first of these the side has not got as many of as it wants by then.
    constexpr int32_t kOrder[] = {gc::kRtcwMpEngineer, gc::kRtcwMpMedic,   gc::kRtcwMpLieutenant,
                                  gc::kRtcwMpEngineer, gc::kRtcwMpSoldier, gc::kRtcwMpMedic};
    int32_t play_as = gc::kRtcwMpSoldier;
    std::array<int32_t, 4> filled{};
    for (const int32_t c : kOrder)
      if (++filled[size_t(c)] > played[size_t(side)][size_t(c)]) {
        play_as = c;
        break;
      }
    constexpr int32_t kHeavy[] = {gc::kRtcwMpGunVenom, gc::kRtcwMpGunPanzerfaust,
                                  gc::kRtcwMpGunMp40, gc::kRtcwMpGunFlamethrower};
    const int32_t light = side == kRtcwSideAxis ? gc::kRtcwMpGunMp40 : gc::kRtcwMpGunThompson;
    const int32_t with =
        play_as == gc::kRtcwMpSoldier ? kHeavy[size_t(me) % std::size(kHeavy)] : light;
    g3::client_command(end, std::string("team ") + side_word(side) + " " + std::to_string(play_as) +
                                " " + std::to_string(with) + " 0 0 0");
  }

  // The view turned to `at` at a hand's speed; true once it is on it.
  bool turn_towards(sh::Vec3f at, int32_t took_ms) {
    const gc::RtcwPlayerState& ps = seat->me;
    const sh::Vec3f eyes{ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
    const sh::Vec3f aim = g3::to_angles(at - eyes);
    const float most = kTurnRate * float(std::clamp(took_ms, 1, 100));
    const float up = half_turn(aim.x - view.x), round = half_turn(aim.y - view.y);
    view.x = half_turn(view.x + std::clamp(up, -most, most));
    view.y = half_turn(view.y + std::clamp(round, -most, most));
    return std::max(std::abs(up), std::abs(round)) - most < kOnTarget;
  }

  // How long it has been walking and still in the same place, ms.
  int32_t held_up(const RtcwCommand& move, int32_t now) {
    const gc::RtcwPlayerState& ps = seat->me;
    const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
    constexpr float kSame = 12;
    if ((move.forward_move == 0 && move.right_move == 0) || sh::length(at - walked_from) > kSame) {
      walked_from = at;
      walked_ms = now;
    }
    return now - walked_ms;
  }

  // What is ahead lets a body through only at a stoop (the nav's body is a head lower than this
  // game's).
  bool low_ahead(const RtcwCommand& move) const {
    const auto level = seat->level.lock();
    if (!level || (move.forward_move == 0 && move.right_move == 0)) return false;
    constexpr float kHalf = 18, kFeet = 24, kStep = 18, kStands = 48, kStoops = 24, kAhead = 28;
    const sh::ViewAxes look = sh::angle_vectors({0, view.y, 0});
    sh::Vec3f way = look.forward * float(move.forward_move) + look.right * float(move.right_move);
    sh::normalize(way);
    const gc::RtcwPlayerState& ps = seat->me;
    const float from[3] = {ps.origin[0], ps.origin[1], ps.origin[2]};
    const float to[3] = {from[0] + way.x * kAhead, from[1] + way.y * kAhead, from[2]};
    const float lo[3] = {-kHalf, -kHalf, kStep - kFeet};
    const auto clear = [&](float top) {
      const float hi[3] = {kHalf, kHalf, top};
      const ge::bsp::Trace met = level->trace(from, to, lo, hi, gc::kRtcwMaskPlayerSolid);
      return !met.start_solid && met.fraction == 1;
    };
    return !clear(kStands) && clear(kStoops);
  }

  void play(RtcwCommand& move, int32_t now, int32_t took_ms) {
    const sh::MoveCmd m = brain ? brain() : sh::MoveCmd{};
    const gc::RtcwPlayerState& ps = seat->me;
    if (!rtcw_plays(ps)) return;
    const bool attacks = (m.buttons & sh::kButtonAttack) != 0;
    if (m.impulse > 0)
      if (const int32_t w = bots::rtcw_gun_for(ps, m.impulse); w != 0) gun = w;
    if (!bots::rtcw_bot_has(ps, gun)) gun = 0;
    if (gun == 0) gun = bots::rtcw_job_of(ps.weapon) != 0 ? ps.weapon : best_gun(ps);
    int32_t buttons = 0, tool = 0;

    RtcwHands hands;
    const RtcwWorkView v{
        .end = &end, .me = &ps, .rules = &seat->told.rules, .now = seat->server_time};
    const bool works = rtcw_work_hands(seat->work, v, hands) && !(hands.yields && attacks);
    if (works) {
      tool = hands.weapon;
      const bool on = tool == 0 && !hands.uses ? true : turn_towards(hands.looks_at, took_ms);
      if (on && hands.fires) buttons |= gc::kRtcwButtonAttack;
      if (on && hands.uses) buttons |= gc::kRtcwButtonActivate;
      if (hands.ducks) move.up_move = -127;
    } else {
      view = m.angles;
      const bool jumps = (m.buttons & sh::kButtonJump) != 0;
      move.forward_move = key(m.forward);
      move.right_move = key(m.side);
      move.up_move = jumps ? int8_t{127} : key(m.up);
      if (low_ahead(move)) move.up_move = -127;
      if (attacks) buttons |= gc::kRtcwButtonAttack;
      if ((m.buttons & sh::kButtonUse) != 0) buttons |= gc::kRtcwButtonActivate;
      const int32_t held = held_up(move, now);
      if (held > kPace.stuck_ms) {
        if (now / kPace.press_ms % 2 == 0) buttons |= gc::kRtcwButtonActivate;
        if (const auto pane = rtcw_pane_at(seat->work, v)) {
          if (turn_towards(*pane, took_ms)) buttons |= gc::kRtcwButtonAttack;
        } else if (held > kPace.jammed_ms && rtcw_work_barred(seat->work, v)) {
          walked_ms = now;
        } else if (const int32_t steps = held / kPace.aside_ms;
                   held > kPace.jammed_ms && steps % 2 == 0) {
          const float turn = float((slot() * 3 + steps) % 8) * 45;
          const sh::Vec3f way = sh::angle_vectors({0, turn, 0}).forward;
          move.forward_move = int8_t(127 * way.x);
          move.right_move = int8_t(127 * way.y);
        }
      }
      const int32_t clip = ps.ammo_clip[gc::rtcw_mp_weapon(ps.weapon).clip_of];
      const int32_t kept = ps.ammo[gc::rtcw_mp_weapon(ps.weapon).ammo_of];
      if (!attacks && bots::rtcw_job_of(ps.weapon) > 1 && clip < kFewRounds && kept > 0)
        move.weapon_buttons |= gc::kRtcwWeaponReload;
    }
    if (ps.persistant[gc::rtcw_player_look(RtcwRelease::kMulti).gun_kept] != 0)
      move.forward_move = move.right_move = move.up_move = 0;
    move.buttons = uint8_t(buttons);
    move.weapon = uint8_t(tool != 0 ? tool : gun);
  }

  static int32_t best_gun(const gc::RtcwPlayerState& ps) {
    int32_t best = ps.weapon;
    for (const bots::RtcwBotGun& g : bots::rtcw_bot_guns())
      if (const int32_t w = bots::rtcw_gun_for(ps, g.number);
          w != 0 && (g.number == 1 || bots::rtcw_bot_rounds(ps, w, 0) > 0))
        best = w;
    return best;
  }

  RtcwCommand next_move(int32_t now) {
    const auto& snap = end.stream.newest;
    RtcwCommand move{};
    move.server_time = std::max(snap.server_time + now - snapshot_ms, last_move_time + 1);
    const int32_t took = move.server_time - last_move_time;
    const bool in = end.stage == g3::ClientStage::active && snap.valid;
    if (in) play(move, now, took);
    const gc::RtcwPlayerState& ps = in ? snap.player : gc::RtcwPlayerState{};
    const int32_t side = rtcw_side_of(ps);
    const bool fallen = in && ps.stats[gc::kRtcwStatHealth] <= 0 &&
                        (side == kRtcwSideAxis || side == kRtcwSideAllies);
    if (!fallen) fell_ms = 0;
    if (fallen && fell_ms == 0) fell_ms = now;
    if (fallen && now - fell_ms > kPace.lies_ms) move.up_move = 127;
    const float turned[3] = {view.x, view.y, view.z};
    for (size_t k = 0; k < 3; ++k)
      move.angles[k] = (gc::rtcw_angle_to_short(turned[k]) - ps.delta_angles[k]) & 65535;
    if (move.weapon == 0) move.weapon = uint8_t(ps.weapon);
    const bool any = move.buttons != 0 || move.weapon_buttons != 0 || move.forward_move != 0 ||
                     move.right_move != 0 || move.up_move != 0;
    if (any) move.buttons = uint8_t(move.buttons | gc::kRtcwButtonAny);
    return move;
  }

  void command(const std::string& line) override { g3::client_command(end, line); }
  ClientStage stage() const override {
    constexpr std::pair<g3::ClientStage, ClientStage> kSame[] = {
        {g3::ClientStage::asking, ClientStage::challenge},
        {g3::ClientStage::connecting, ClientStage::connect},
        {g3::ClientStage::connected, ClientStage::signon},
        {g3::ClientStage::primed, ClientStage::signon},
        {g3::ClientStage::active, ClientStage::active}};
    for (const auto& [ours, squads] : kSame)
      if (end.stage == ours) return squads;
    return ClientStage::dropped;
  }
  const std::string& refused() const override { return refusal; }
  bool in_game() const override {
    return end.stage == g3::ClientStage::active && end.stream.has_game && end.stream.newest.valid &&
           !server_says("mapname").empty();
  }
  std::string map_file() const override {
    const std::string map = server_says("mapname");
    return map.empty() ? map : "maps/" + map + ".bsp";
  }
  std::string gamedir() const override { return g3::info_get(text(g3::kCsSystemInfo), "fs_game"); }
  int level() const override { return levels; }
  int slot() const override { return end.stream.has_game ? end.stream.game.client : -1; }
  double now() const override { return seat->server_time * 0.001; }
  const std::vector<std::string>& prints() const override { return lines; }
  const std::vector<std::string>& centres() const override { return middles; }
  bool present(int i) const override {
    return i >= 0 && i < kRtcwMaxClients && !text(kRtcwMatchPlayers + i).empty();
  }
  std::string name_of(int i) const override { return g3::clean_text(player_says(i, "n")); }
  std::string team_of(int i) const override { return side_word(side_at(i)); }
  bool spectator(int i) const override { return present(i) && side_at(i) == kRtcwSideWatching; }
  int frags(int i) const override {
    if (i == slot()) return end.stream.newest.player.persistant[0];
    return i >= 0 && i < kRtcwMaxClients ? seat->scores[size_t(i)] : 0;
  }
  std::string team() const override {
    const std::string sits = team_of(slot());
    return sits.empty() ? side_word(side_named(wanted_team)) : sits;
  }
  int health() const override {
    const auto& ps = end.stream.newest.player;
    return rtcw_plays(ps) ? ps.stats[gc::kRtcwStatHealth] : 0;
  }
  int armour() const override { return end.stream.newest.player.stats[gc::kRtcwStatArmor]; }
  std::string weapon() const override {
    const int job = bots::rtcw_job_of(end.stream.newest.player.weapon);
    return job == 0 ? "-" : bots::rtcw_bot_guns()[size_t(job - 1)].name;
  }
  double latency() const override { return round_trip; }
  bool rewound() const override { return g3::read_int(server_says("g_antilag")) != 0; }
  bool lobby_waits() const override { return false; }
  float yaw() const override { return end.stream.newest.player.view_angles[1]; }
  std::unique_ptr<SquadMirror> mirror() const override {
    auto m = std::make_unique<RtcwClientMirror>();
    m->end = &end;
    m->seat = seat.get();
    return m;
  }
  std::vector<uint8_t> recording() override {
    if (!std::exchange(records, false)) return {};
    g3::client_record_stop(end);
    return std::exchange(end.recording.bytes, {});
  }
};

std::unique_ptr<SquadClient> join(const SeatJoin& j) {
  auto client = std::make_unique<RtcwSquadClient>();
  RtcwSquadClient& c = *client;
  c.socket = j.transport;
  c.brain = j.brain;
  c.wanted_team = j.team;
  g3::ClientConfig config;
  config.qport = j.qport;
  const std::pair<const char*, std::string> kInfo[] = {{"name", j.name},
                                                       {"rate", "25000"},
                                                       {"snaps", "20"},
                                                       {"model", "multi"},
                                                       {"head", "default"},
                                                       {"color", std::to_string(j.colour)},
                                                       {"sex", "male"},
                                                       {"handicap", "100"},
                                                       {"cl_anonymous", "0"},
                                                       {"cg_autoactivate", "1"},
                                                       {"cg_autoReload", "1"},
                                                       {"cg_predictItems", "1"},
                                                       {gc::protocol::kInfoBotKey, "1"}};
  for (const auto& [name, value] : kInfo) g3::packet_info_set(config.info, name, value);
  if (j.packs)
    config.packs_for = [packs = j.packs](std::string_view system, g3::PackList& mine) {
      if (const ge::vfs::SearchPath* files = packs(g3::info_get(system, "fs_game"))) {
        mine.packs = g3::packs_mounted(kRtcwPackGame, *files);
        g3::packs_want(mine.packs, *files, "");
      }
    };
  g3::client_start(c.end, config, [&c](const gn::Address& to, std::span<const uint8_t> data) {
    c.send(to, data);
  });
  if (j.record) {
    c.records = true;
    g3::client_record(c.end);
  }
  g3::client_connect(c.end, j.server, 0);
  return client;
}

// The ground and the air the nav plans with: the kit's own of this generation, at a run's speed.
bool nav_move(const SquadClient& /*c*/, sh::MoveSettings& out) {
  out = ge::shooterbots::q2_nav_move(0);
  out.maxspeed = float(gc::kRtcwDefaultSpeed) * gc::kRtcwRunSpeedScale;
  out.friction = 6;
  out.water_waist = 1;
  out.water_eyes = 26;
  return true;
}

const SquadGame kRow{
    .id = "rtcw",
    .name = "Return to Castle Wolfenstein",
    .port = 27960,
    .arsenal = &bots::rtcw_arsenal,
    .book = &bots::built_map_book,
    .start_class = "team_CTF_redspawn",
    .nav_move = &nav_move,
    .content = "rtcw",
    .join = &join,
};

}  // namespace

const SquadGame& squad_rtcw() { return kRow; }

const RtcwMpClientEnd* rtcw_client_of(const SquadClient& c) {
  const auto* own = dynamic_cast<const RtcwSquadClient*>(&c);
  return own == nullptr ? nullptr : &own->end;
}
const RtcwBotSeat* rtcw_seat_of(const SquadClient& c) {
  const auto* own = dynamic_cast<const RtcwSquadClient*>(&c);
  return own == nullptr ? nullptr : own->seat.get();
}

std::string rtcw_squad_line(std::string_view command) {
  const std::vector<std::string_view> words = g3::split_words(command);
  if (words.size() < 2) return {};
  const std::string_view kind = words[0];
  const bool side = kind == "tchat";
  if (!side && kind != "chat" && kind != "print" && kind != "cp") return {};
  std::string said = g3::clean_text(words[1]);
  // The marks round the words the screen has in other languages.
  for (const std::string_view mark : {"[lof]", "[lon]"})
    for (size_t at = 0; (at = said.find(mark)) != std::string::npos;) said.erase(at, mark.size());
  if (said.empty()) return {};
  // `(name) (place): words`: where the speaker stands is left out.
  const size_t name = said.find(')'), talk = said.find(": ");
  if (side && said[0] == '(' && name != std::string::npos && talk != std::string::npos &&
      name < talk)
    said.erase(name + 1, talk - name - 1);
  return said + "\n";
}

}  // namespace shooters_edge::net
