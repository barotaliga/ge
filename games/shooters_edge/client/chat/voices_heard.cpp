// Who is heard and who is muted: the lists and the choice put to the voices (voices_heard.hpp).
//
// ge:summary Muted players and whose voice is heard, off the ignore lists and cl_voice_from
// ge:keywords voices-heard drop_voices muted_places friend_named listen_roster mute voice-from
// ge:skill shooter net
// ge:test tests/shooters_edge_voices_heard_test.cpp
#include "shooters_edge/client/chat/voices_heard.hpp"

#include <algorithm>
#include <string>

#include "core/search_words.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace con = ge::console;
namespace sh = ge::shooter;

namespace {

// A name as it is compared: no colours, accents or capitals, as JOIN A GAME keeps friends.
std::string letters_of(std::string_view name) {
  return ge::core::plain_letters(ge::classic::plain_text(name));
}

std::string friends_of(const QwIgnore& g) {
  if (g.con == nullptr) return {};
  const con::Cvar* v = g.con->cvars().find("sb_friends");
  return v != nullptr ? v->value : std::string();
}

// The voices `from` lets in of `voices`, with `mates(k)` the teams' answer for place `k`.
template <class Mates>
void keep_let_in(std::vector<DemoVoice>& voices, uint32_t muted, const QwIgnore& g,
                 const sh::VoiceFromSettings& from, const con::ChatRoster& r, Mates&& mates) {
  if (voices.empty() || (from.from == 0 && muted == 0)) return;
  const bool by_friends = from.from == static_cast<int>(sh::VoiceFrom::friends);
  const std::string friends = by_friends ? friends_of(g) : std::string();
  std::erase_if(voices, [&](const DemoVoice& v) {
    if (v.sender < 0 || v.sender >= con::kChatPlaces) return from.from != 0;
    const auto k = static_cast<size_t>(v.sender);
    sh::VoiceTalker t;
    t.self = v.sender == r.me;
    t.muted = (muted >> k & 1u) != 0;
    t.team_mate = mates(v.sender);
    t.friendly = by_friends && friend_named(friends, r.names[k]);
    return !sh::voice_let_in(from, t);
  });
}

// Mates by the roster alone: who watches with who watches, else the same team in a team game.
bool roster_mates(const con::ChatRoster& r, int k) {
  if (r.me < 0 || r.me >= con::kChatPlaces) return false;
  const auto a = static_cast<size_t>(r.me), b = static_cast<size_t>(k);
  if (r.spectator[a] || r.spectator[b]) return r.spectator[a] && r.spectator[b];
  return r.teams_play && !r.teams[a].empty() && r.teams[a] == r.teams[b];
}

}  // namespace

uint32_t muted_places(QwIgnore& g, const con::ChatRoster& r) {
  con::chat_ignored(g.lists, r, {});  // a place another player took is let off first
  uint32_t out = 0;
  for (int i = 0; i < con::kChatPlaces; ++i) {
    const auto k = static_cast<size_t>(i);
    if (i == r.me || r.names[k].empty()) continue;
    bool muted = g.lists.ignored[k];
    if (!muted && !g.lists.nicks.empty()) {
      const std::string name = ge::classic::plain_text(r.names[k]);
      muted = std::ranges::any_of(g.lists.nicks, [&](const auto& f) { return f.match == name; });
    }
    if (!muted && r.teams_play && !r.spectator[k] && !r.teams[k].empty())
      muted = std::ranges::find(g.lists.teams, r.teams[k]) != g.lists.teams.end();
    if (muted) out |= 1u << k;
  }
  return out;
}

bool friend_named(std::string_view friends, std::string_view name) {
  const std::string wanted = letters_of(name);
  if (wanted.empty()) return false;
  while (!friends.empty()) {
    const size_t end = std::min(friends.find(';'), friends.size());
    std::string_view one = friends.substr(0, end);
    while (one.starts_with(' ')) one.remove_prefix(1);
    while (one.ends_with(' ')) one.remove_suffix(1);
    if (!one.empty() && ge::core::plain_letters(one) == wanted) return true;
    friends.remove_prefix(std::min(end + 1, friends.size()));
  }
  return false;
}

void drop_voices(QwIgnore& g, const sh::VoiceFromSettings& from, DemoState& s) {
  const con::ChatRoster r = roster_of(s);
  s.muted = muted_places(g, r);
  const auto told = s.module != nullptr ? s.module->team_mates : nullptr;
  keep_let_in(s.voice, s.muted, g, from, r, [&](int k) {
    const bool watching =
        r.me >= 0 && r.me < con::kChatPlaces &&
        (r.spectator[static_cast<size_t>(r.me)] || r.spectator[static_cast<size_t>(k)]);
    return told != nullptr && !watching ? told(s, r.me, k) : roster_mates(r, k);
  });
}

void drop_voices(QwIgnore& g, const sh::VoiceFromSettings& from, Listen& l) {
  const con::ChatRoster r = listen_roster(l);
  l.muted = muted_places(g, r);
  keep_let_in(l.voices, l.muted, g, from, r, [&](int k) { return roster_mates(r, k); });
}

con::ChatRoster listen_roster(const Listen& l) {
  con::ChatRoster r;
  if (l.server == nullptr || !l.match) return r;
  const server::RulesCommon& s = *l.server;
  for (size_t k = 0; k < r.names.size() && k < static_cast<size_t>(sh::kMaxClients); ++k) {
    const server::ClientInfo& c = s.clients[k];
    if (!c.active) continue;
    r.names[k] = server::info_value(c.userinfo, "name");
    r.teams[k] = server::info_value(c.userinfo, "team");
    r.spectator[k] = c.spectator || !server::info_value(c.userinfo, "*spectator").empty();
  }
  r.me = 0;
  const con::Cvar* tp = s.cvars.find("teamplay");
  r.teams_play = tp != nullptr && tp->on();
  return r;
}

}  // namespace shooters_edge::client
