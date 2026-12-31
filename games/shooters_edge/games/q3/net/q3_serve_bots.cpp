// ge:summary Quake III Arena's bots on the dedicated server: seated in the served match's slots
// ge:keywords q3 dedicated-bots addbot bot_minplayers serve-bots borrowed-rules
// ge:skill bots net shooter
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#include "shooters_edge/games/q3/net/q3_serve_bots.hpp"

#include <memory>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/bots/command_pace.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/server/q3_bot_roster.hpp"
#include "shooters_edge/games/q3/server/q3_brain.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace shooters_edge::net {
namespace {

namespace sv = shooters_edge::server;
namespace sh = ge::shooter;

sv::Q3Server& rules_of(const Q3ServeBots& b) { return *sv::q3_of(b.rules); }

// The slots a client of the network holds or is coming into: no bot takes one.
uint32_t clients_held(const Q3Serve& serve) {
  uint32_t held = 0;
  const Q3ServerEnd& end = serve.host.end;
  for (size_t n = 0; n < end.slots.size() && n < 32; n++)
    if (end.slots[n].state >= Q3SlotState::connected) held |= 1u << n;
  return held;
}

// The served level as the bots' nav reads it: the map is the level's own, lent for as long as
// the level plays.
void read_level(Q3ServeBots& b, const Q3Serve& serve) {
  b.map = {};
  b.map.name = serve.map_name;
  b.map.entities = serve.entities;
  if (serve.sight.map != nullptr)
    b.map.brushes =
        std::shared_ptr<const ge::bsp::Map>(std::shared_ptr<const void>(), serve.sight.map);
}

void forget(Q3ServeBots& b, Q3Serve& serve, int slot) {
  bots::bot_seats_forget(b.seats, slot);
  serve.host.end.bots &= ~(uint64_t{1} << slot);
}

// A level or a restart: the bots let in again, their nav made again for another map.
void rejoin(Q3ServeBots& b, Q3Serve& serve, bool restart) {
  if (!restart) read_level(b, serve);
  sv::q3_borrowed_level(rules_of(b), b.map.brushes, b.map.name, restart);
  if (bots::bot_seats_count(b.seats) == 0) return;
  std::vector<int> gone;
  std::string error;
  bots::bot_seats_enter(b.seats, b.rules, b.map, true, gone, error);
  if (gone.empty()) return;
  b.said.push_back("The bots leave: " + error);
  for (const int slot : gone) {
    b.rules.drop(slot);
    serve.host.end.bots &= ~(uint64_t{1} << slot);
  }
}

}  // namespace

void q3_serve_bots_open(Q3ServeBots& b, Q3Serve& serve, const ge::console::Cvars& settings,
                        std::function<bool(std::string_view path, std::string& bytes)> read,
                        sv::Q3FileList list, std::string folder) {
  sv::Q3ServerOptions opt;
  opt.folder = std::move(folder);
  opt.clients_take_view = true;
  opt.read = std::move(read);
  opt.list = std::move(list);
  b.rules = sv::q3_runner(sv::q3_borrowed_server(*serve.game, opt, settings));
  Q3ServeBots* bp = &b;
  Q3Serve* sp = &serve;
  serve.rejoin = [bp, sp](bool restart) { rejoin(*bp, *sp, restart); };
  serve.bots_hear = [bp] { sv::q3_brain_hear(rules_of(*bp)); };
  // Each bot's command runs as the clients' do, and is kept for the broadcast and recordings.
  rules_of(b).hand_over = [bp, sp](int slot, const ge::classic::Q3Command& cmd) {
    q3_serve_command(*sp, slot, cmd, bp->commands);
  };
}

bool q3_serve_bots_add(Q3ServeBots& b, Q3Serve& serve, std::string_view words, std::string& why) {
  if (!serve.running || b.map.brushes == nullptr) {
    why = "No level is playing for a bot to join.";
    return false;
  }
  bots::BotCall call;
  if (!bots::bot_seats_call(b.rules, words, call, why)) return false;
  if (call.later) return true;  // held back: the rules' wish seats it at its time
  const int slot = bots::bot_seats_add(b.seats, b.rules, b.map, call, clients_held(serve), why);
  if (slot < 0) return false;
  serve.host.end.bots |= uint64_t{1} << slot;
  if (size_t(slot) < serve.command_time.size()) serve.command_time[size_t(slot)] = -1;
  sv::q3_borrowed_after(rules_of(b));
  return true;
}

bool q3_serve_bots_drop(Q3ServeBots& b, Q3Serve& serve, int slot) {
  if (slot <= 0 || slot >= sh::kMaxClients || !b.seats.bots[size_t(slot)]) return false;
  b.rules.drop(slot);
  forget(b, serve, slot);
  return true;
}

int q3_serve_bots_named(const Q3ServeBots& b, const Q3Serve& serve, std::string_view name) {
  const std::string wanted = ge::gen3::clean_text(name);
  for (int slot = 1; slot < sh::kMaxClients; slot++) {
    if (!b.seats.bots[size_t(slot)]) continue;
    const std::string held = ge::gen3::info_get(serve.game->user_info[slot], "name");
    if (ge::gen3::same_word(ge::gen3::clean_text(held), wanted)) return slot;
  }
  return -1;
}

std::vector<std::string> q3_serve_bots_list(const Q3ServeBots& b) {
  return sv::q3_bot_list(sv::q3_roster_of(rules_of(b)));
}

void q3_serve_bots_before(Q3ServeBots& b, Q3Serve& serve, int64_t now_us) {
  const int64_t passed_us = b.last_us < 0 ? 0 : now_us - b.last_us;
  b.last_us = now_us;
  if (!serve.running || bots::bot_seats_count(b.seats) == 0) {
    b.residual_us = 0;
    return;
  }
  constexpr int64_t kStepUs = int64_t(bots::kPilotMsec) * 1000;
  b.residual_us += passed_us;
  std::vector<sh::Packet> packets;
  while (b.residual_us >= kStepUs) {
    b.residual_us -= kStepUs;
    packets.clear();
    bots::bot_seats_packets(b.seats, b.rules, bots::kPilotMsec, packets);
    sv::q3_borrowed_hand_in(rules_of(b), serve.time, packets.data(), int(packets.size()));
  }
}

void q3_serve_bots_after(Q3ServeBots& b, Q3Serve& serve) {
  if (!serve.running) return;
  sv::Q3Server& s = rules_of(b);
  sv::q3_borrowed_after(s);
  for (int slot = 1; slot < sh::kMaxClients; slot++)  // a bot the match let go on its own
    if (b.seats.bots[size_t(slot)] &&
        serve.game->clients[slot].pers.connected == sv::Q3Connected::no)
      q3_serve_bots_drop(b, serve, slot);
  if (b.map.brushes == nullptr || !bots::bot_seats_wanted(b.rules)) return;
  bots::BotWish wish;
  bots::bot_seats_wish(b.rules, wish);
  for (const int slot : wish.remove) q3_serve_bots_drop(b, serve, slot);
  for (const std::string& words : wish.add)
    if (std::string why; !q3_serve_bots_add(b, serve, words, why))
      for (size_t at = 0; at < why.size();) {  // the game's own words, a line each
        const size_t stop = std::min(why.find('\n', at), why.size());
        if (stop > at) b.said.push_back(why.substr(at, stop - at));
        at = stop + 1;
      }
}

}  // namespace shooters_edge::net
