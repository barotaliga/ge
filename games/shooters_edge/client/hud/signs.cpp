// What each game's players are up to, for the signs over their heads (client/hud/signs.hpp): read
// off a recording or a joined game, off the window's own server, and off what was said.
//
// ge:summary What a match's players are up to, for the signs over their heads
// ge:keywords demo_signs listen_signs note_calls hear_calls carrier-mark player-signs
// ge:skill shooter render
// ge:test tests/shooters_edge_signs_test.cpp
#include "shooters_edge/client/hud/signs.hpp"

#include <algorithm>
#include <limits>
#include <string_view>

#include "shooter/body_boxes.hpp"
#include "shooters_edge/client/chat/chat_ignore.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kEyes = "progs/eyes.mdl";  // Quake's figure of an unseen player
constexpr int kChatLevel = 3;
// A Quake II player's crouching frames: standing, walking, shooting and hurt
// (games/q2/defs/q2_poses.hpp's kCrouchStand to kCrouchPain). His box is not sent, so they tell how
// high his head is.
constexpr int kFirstCrouch = 135, kLastCrouch = 172;

bool eyes_alone(std::span<const std::string> models, int index) {
  return index > 0 && size_t(index) < models.size() && models[size_t(index)] == kEyes;
}

// A team mate: the same side in a team game (app/classic_models.hpp's `side_of` says the same for
// the skins, behind the GPU).
bool team_mate(bool teamplay, std::string_view mine, std::string_view theirs) {
  return teamplay && !mine.empty() && mine == theirs;
}

}  // namespace

void demo_signs(const DemoState& s, std::vector<SignedPlayer>& out) {
  out.clear();
  // A single-player demo's effect bits and user info are its game's own; Quake III Arena's players
  // wear their signs in its own drawing.
  if (s.format == DemoFormat::single || s.format == DemoFormat::q3) return;
  bool teamplay = false;
  for (const auto& [key, value] : s.serverinfo)
    if (key == "teamplay") teamplay = !value.empty() && value != "0";
  const std::string mine =
      s.player >= 0 && size_t(s.player) < s.teams.size() ? s.teams[size_t(s.player)] : "";
  for (size_t k = 0; k < s.players.size() && k < s.called_s.size(); k++) {
    const DemoEntity& e = s.players[k];
    if (!e.present || s.spectator[k]) continue;
    SignedPlayer p;
    p.entity = int(k) + 1;
    p.effects = e.effects;
    p.dead = e.dead;
    p.ally = team_mate(teamplay, mine, s.teams[k]);
    p.unseen = eyes_alone(s.models, e.model);
    p.facts.called_s = s.called_s[k];
    p.facts.typing = s.typing[k];
    p.facts.heard_s = s.heard_s[k];
    if (s.format == DemoFormat::q2 && e.frame >= kFirstCrouch && e.frame <= kLastCrouch)
      p.top = sh::kQ2Body.crouch_top;
    out.push_back(std::move(p));
  }
}

void listen_signs(const Listen& l, std::vector<SignedPlayer>& out) {
  out.clear();
  if (l.server == nullptr || l.campaign_host != nullptr) return;
  const server::RulesCommon& s = *l.server;
  const ge::console::Cvar* tp = s.cvars.find("teamplay");
  const bool teamplay = tp != nullptr && tp->on();
  const int me = player_state(l).entity;
  const auto info = [&s](int entity, std::string_view key) {
    return entity >= 1 && size_t(entity) <= std::size(s.clients)
               ? std::string(
                     server::info_value(s.clients[size_t(entity - 1)].userinfo, std::string(key)))
               : std::string();
  };
  const std::string mine = info(me, "team");
  const int clients = std::min(s.sv.num_edicts - 1, int(sh::kMaxClients));
  for (int e = 1; e <= clients; e++) {
    const sh::Edict& ed = s.sv.edicts[size_t(e)];
    if (ed.free || ed.modelindex <= 0) continue;
    SignedPlayer p;
    p.entity = e;
    p.effects = size_t(e) < s.world.entities.size() && program_vm(l) == nullptr
                    ? s.world.entities[size_t(e)].effects
                    : int(field_named(l, e, "effects"));
    if (ed.maxs.z > ed.mins.z) p.top = ed.maxs.z;
    p.dead = field_named(l, e, "health") <= 0;
    p.ally = team_mate(teamplay, mine, info(e, "team"));
    p.unseen = eyes_alone(s.models, ed.modelindex);
    const std::string chat = info(e, "chat");
    p.facts.typing = !chat.empty() && chat != "0";
    p.name = info(e, "name");
    out.push_back(std::move(p));
  }
}

void note_calls(DemoState& s, std::span<const DemoPrint> prints) {
  for (const DemoPrint& p : prints) {
    if (p.level != kChatLevel) continue;
    const ge::console::ChatLine line = chat_line_of(s, p);
    if (line.kind != ge::console::ChatKind::everyone && line.kind != ge::console::ChatKind::team)
      continue;
    if (line.place >= 0 && size_t(line.place) < s.called_s.size())
      s.called_s[size_t(line.place)] = s.time;
  }
}

void hear_calls(HeardCalls& h, std::span<const std::string> prints, std::span<const int> levels,
                double now_s, std::vector<SignedPlayer>& players) {
  if (!h.begun || h.seen > prints.size()) {  // a new game: what was said before is no call now
    h.begun = true;
    h.seen = prints.size();
    h.called.fill(-std::numeric_limits<double>::infinity());
  }
  for (; h.seen < prints.size(); h.seen++) {
    if (h.seen >= levels.size() || levels[h.seen] != kChatLevel) continue;
    const std::string_view line = prints[h.seen];
    const SignedPlayer* who = nullptr;  // the longest name that begins the line
    for (const SignedPlayer& p : players) {
      const std::string_view name = p.name;
      if (name.empty() || (who != nullptr && who->name.size() >= name.size())) continue;
      const bool all = line.starts_with(name) && line.substr(name.size()).starts_with(": ");
      const bool team = line.starts_with('(') && line.substr(1).starts_with(name) &&
                        line.substr(1 + name.size()).starts_with("): ");
      if (all || team) who = &p;
    }
    if (who != nullptr && who->entity >= 1 && size_t(who->entity) <= h.called.size())
      h.called[size_t(who->entity) - 1] = now_s;
  }
  for (SignedPlayer& p : players)
    if (p.entity >= 1 && size_t(p.entity) <= h.called.size())
      p.facts.called_s = h.called[size_t(p.entity) - 1];
}

}  // namespace shooters_edge::client
