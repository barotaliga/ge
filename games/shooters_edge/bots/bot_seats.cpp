// The bots in a game's seats: bot_seats.hpp's header says what they do.
//
// ge:summary The bots in a game's seats: its own or a guest game's minds, seated, their packets
// ge:keywords bot-seats bot_seats_add bot_seats_enter bot_seats_packets
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#include "shooters_edge/bots/bot_seats.hpp"

#include "shooters_edge/bots/bot_module.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#endif

namespace shooters_edge::bots {

namespace {

constexpr float kDegrees = 360.0f / 65536;

// The arsenal the match's players are read by: its game module's, else Quake's (a program's rules
// in a build that keeps Quake's rules without its module; a strict build without Quake has no
// such rules, so the first built game's arsenal stands in).
const BotArsenal& match_arsenal(const sv::RulesRunner& rules) {
  if (const BotModule* bm = bot_module_of(rules); bm != nullptr) return bm->arsenal(rules);
#if SE_BUILT_Q1
  return first_arsenal();
#else
  return bot_modules().front()->arsenal(rules);
#endif
}

// The module whose bots play the match as guests (`cr_bots`): named by the seats, able to, and
// not the match's own game; null when none.
const BotModule* guest_module(const BotSeats& b, const BotModule* own) {
  if (b.guest_game.empty() || !b.guest_files.read) return nullptr;
  for (const BotModule* m : bot_modules())
    if (m != own && m->guest != nullptr && b.guest_game == m->id) return m;
  return nullptr;
}

// A bot connected in `slot` under `call`'s name, its player info given through its game's row.
void seat(const sv::RulesRunner& rules, int slot, const BotCall& call) {
  const BotModule* mod = bot_module_of(rules);
  if (mod != nullptr && mod->seat != nullptr && !call.info.empty())
    return mod->seat(rules, slot, call);
  rules.connect(slot, call.name, false, true);
}

}  // namespace

bool bot_seats_call(const sv::RulesRunner& rules, std::string_view words, BotCall& out,
                    std::string& error) {
  out = BotCall{};
  if (const BotModule* mod = bot_module_of(rules); mod != nullptr && mod->call != nullptr)
    return mod->call(rules, words, out, error);
  while (!words.empty() && words.front() == ' ') words.remove_prefix(1);
  while (!words.empty() && words.back() == ' ') words.remove_suffix(1);
  if (words.empty()) return true;
  for (const AimSkill k : {AimSkill::novice, AimSkill::average, AimSkill::expert})
    if (words == ge::shooterbots::aim_skill_name(k)) {
      out.skill = k;
      return true;
    }
  error = "unknown skill \"" + std::string(words) + "\" (use novice, average or expert)";
  return false;
}

void bot_seats_open(BotSeats& b, const ge::server::ServerConfig& config) { b.seed = config.seed; }

int bot_seats_count(const BotSeats& b) {
  int n = 0;
  for (const auto& m : b.bots) n += m ? 1 : 0;
  return n;
}

int bot_seats_add(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& map, AimSkill skill,
                  uint32_t taken, std::string& error) {
  BotCall call;
  call.skill = skill;
  return bot_seats_add(b, rules, map, call, taken, error);
}

int bot_seats_add(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& /*map*/,
                  const BotCall& call, uint32_t taken, std::string& error) {
  const sv::RulesCommon& s = *rules;
  int slot = -1;
  for (int i = 1; i < sh::kMaxClients && i < s.sv.set.maxclients; i++)
    if (!b.bots[static_cast<size_t>(i)] && !s.clients[i].active &&
        (((b.held | taken) >> i) & 1u) == 0) {
      slot = i;
      break;
    }
  const BotModule* own = bot_module_of(rules);
  if (slot < 0) {
    error = own != nullptr && own->full != nullptr ? own->full : "The server is full.";
    return -1;
  }
  auto m = std::make_unique<SeatBot>();
  m->skill = call.skill;
  m->call = call;
  const BotModule* guest = guest_module(b, own);
  // A guest brain picks its own roster name when none was asked for; anything else gets the next
  // numbered name before its brain is made.
  const bool guest_names = guest != nullptr && (own == nullptr || own->brain == nullptr);
  bool numbered = false;
  if (m->call.name.empty() && !guest_names) {
    m->call.name = "bot" + std::to_string(b.named + 1);
    numbered = true;
  }
  bool own_tried = false;
  if (own != nullptr && own->brain != nullptr) {
    own_tried = true;
    std::string refused;
    m->brain = own->brain(rules, slot, m->call, refused);
    if (!m->brain && !refused.empty()) {  // its game turns away a bot without its own mind
      error = refused;
      return -1;
    }
  }
  if (!m->brain && guest != nullptr)
    m->brain = guest->guest(rules, slot, m->call, match_arsenal(rules), b.guest_files);
  if (!m->brain && b.stand_in) m->brain = b.stand_in(rules, slot);
  if (!m->brain) {
    error = own_tried
                ? "The game's own bots need its bot files, which these packs lack."
                : "Bots are a program of their own, sebot, that joins the server as a player.";
    return -1;
  }
  if (m->call.name.empty()) {
    m->call.name = "bot" + std::to_string(b.named + 1);
    numbered = true;
  }
  if (numbered) ++b.named;
  m->name = m->call.name;
  seat(rules, slot, m->call);
  b.bots[static_cast<size_t>(slot)] = std::move(m);
  return slot;
}

int bot_seats_last(const BotSeats& b) {
  for (int i = sh::kMaxClients - 1; i > 0; i--)
    if (b.bots[static_cast<size_t>(i)]) return i;
  return -1;
}

void bot_seats_forget(BotSeats& b, int slot) {
  if (slot > 0 && slot < sh::kMaxClients) b.bots[static_cast<size_t>(slot)].reset();
}

void bot_seats_connect(BotSeats& b, const sv::RulesRunner& rules) {
  for (int i = 1; i < sh::kMaxClients; i++)
    if (b.bots[static_cast<size_t>(i)]) seat(rules, i, b.bots[static_cast<size_t>(i)]->call);
}

void bot_seats_enter(BotSeats& b, const sv::RulesRunner& rules, const sv::MapSpec& /*map*/,
                     bool reconnect, std::vector<int>& gone, std::string& /*error*/) {
  gone.clear();
  if (reconnect) bot_seats_connect(b, rules);
}

bool bot_seats_wanted(const sv::RulesRunner& rules) {
  const BotModule* mod = bot_module_of(rules);
  return mod != nullptr && mod->wanted != nullptr && mod->wanted(rules);
}

void bot_seats_wish(const sv::RulesRunner& rules, BotWish& out) {
  out = BotWish{};
  const BotModule* mod = bot_module_of(rules);
  if (mod != nullptr && mod->wish != nullptr) mod->wish(rules, out);
}

bool bot_seats_match(const sv::RulesRunner& rules) {
  const ge::console::Cvar* dm = rules->cvars.find("deathmatch");
  return dm != nullptr ? dm->number != 0 : bot_module_of(rules) != nullptr;
}

void bot_seats_packets(BotSeats& b, const sv::RulesRunner& rules, int msec,
                       std::vector<sh::Packet>& out) {
  const sv::RulesCommon& s = *rules;
  const BotModule* bm = bot_module_of(rules);
  for (int i = 1; i < sh::kMaxClients; i++) {
    if (!b.bots[static_cast<size_t>(i)] || !s.clients[i].active) continue;
    SeatBot& m = *b.bots[static_cast<size_t>(i)];
    m.cmds[0] = m.cmds[1];
    m.cmds[1] = m.cmds[2];
    const sh::Vec3f view = s.sv.edicts[static_cast<size_t>(i) + 1].v_angle;
    const SeatView v =
        bm != nullptr && bm->seat_view != nullptr ? bm->seat_view(rules, i) : SeatView{};
    // Its mind: the whole view it wants, the rules' delta taken off where the rules keep one.
    m.cmds[2] = m.brain->think(rules, i, msec, v.forced ? &view : nullptr);
    if (!v.takes_view && v.delta != nullptr) {
      m.cmds[2].angles.x -= static_cast<float>(v.delta[0]) * kDegrees;
      m.cmds[2].angles.y -= static_cast<float>(v.delta[1]) * kDegrees;
      m.cmds[2].angles.z -= static_cast<float>(v.delta[2]) * kDegrees;
    }
    sh::Packet p;
    p.client = i;
    p.sequence = ++m.sequence;
    for (int k = 0; k < 3; k++) p.cmds[k] = m.cmds[k];
    out.push_back(p);
  }
}

}  // namespace shooters_edge::bots
