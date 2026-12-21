// QuakeWorld's flags as its client is sent them (ctf_q1.hpp).
//
// ge:summary QuakeWorld's flags off the server's info, the user infos, the mod's words and frames
// ge:keywords qw q1 ctf capture-the-flag teamplay flag-carrier dropped-flag ctf-view
// ge:skill bots net
// ge:test tests/bot_q1_ctf_test.cpp
#include "bot/q1/ctf_q1.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr std::string_view kFlagModel = "progs/flag.mdl";
constexpr float kAtBase = 64;  // a flag drawn this near its base stands home, units
// A player's effects while he carries a flag: red's, then blue's.
constexpr int kCarriesFlag[2] = {16, 32};

float apart(sh::Vec3f a, sh::Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

const ClientFrame* newest(const QwClientEnd& c) {
  if (c.valid_frame < 0) return nullptr;
  const ClientFrame& f = c.ring[c.valid_frame & 63];
  return f.valid && f.sequence == static_cast<uint32_t>(c.valid_frame) ? &f : nullptr;
}

int slot_named(const QwClientEnd& c, const std::string& name) {
  for (int p = 0; p < 32; p++)
    if (!c.userinfos[p].empty() && info_get(c.userinfos[p], "name") == name) return p;
  return -1;
}

// One announcement applied: `flags` by side (red, blue).
void apply_heard(const QwClientEnd& c, const Q1CtfHeard& h, sb::CtfFlag (&flags)[2]) {
  sb::CtfFlag& f = flags[h.side - 1];
  const int who = slot_named(c, h.name);
  switch (h.kind) {
    case Q1CtfHeard::Kind::got:
      f.state = sb::CtfFlagState::carried;
      f.carrier = who >= 0 ? who + 1 : -1;
      f.at_known = who >= 0 && c.player_seen[who];
      if (f.at_known) f.at = c.players[who].origin;
      break;
    case Q1CtfHeard::Kind::lost:
      f.state = sb::CtfFlagState::dropped;
      f.carrier = -1;
      // It falls where its carrier fell, or was last seen.
      f.at_known = who >= 0 && c.player_seen[who];
      if (f.at_known) f.at = c.players[who].origin;
      break;
    case Q1CtfHeard::Kind::returned:
    case Q1CtfHeard::Kind::captured:
      f.state = sb::CtfFlagState::home;
      f.carrier = -1;
      f.at = f.base;
      f.at_known = true;
      break;
  }
}

}  // namespace

bool q1_ctf_on(const std::string& serverinfo) {
  return (std::atoi(info_get(serverinfo, "teamplay").c_str()) & 256) != 0;
}

int q1_ctf_side(const std::string& userinfo) {
  const std::string team = info_get(userinfo, "team");
  return team == "red" ? 1 : team == "blue" ? 2 : 0;
}

bool q1_ctf_hear(const std::string& line, Q1CtfHeard& out) {
  static constexpr struct {
    std::string_view words;
    Q1CtfHeard::Kind kind;
  } kWords[] = {{" got the ", Q1CtfHeard::Kind::got},
                {" lost the ", Q1CtfHeard::Kind::lost},
                {" returned the ", Q1CtfHeard::Kind::returned},
                {" captured the ", Q1CtfHeard::Kind::captured}};
  for (const auto& w : kWords) {
    const size_t at = line.find(w.words);
    if (at == std::string::npos || at == 0) continue;
    const std::string_view rest = std::string_view(line).substr(at + w.words.size());
    const int side = rest.starts_with("RED flag!") ? 1 : rest.starts_with("BLUE flag!") ? 2 : 0;
    if (side == 0) continue;
    out.name = line.substr(0, at);
    out.kind = w.kind;
    out.side = side;
    return true;
  }
  return false;
}

void q1_read_ctf(const QwClientEnd& c, Q1Ctf& r, sb::CtfView& v) {
  const int side_joined =
      c.playernum >= 0 && c.playernum < 32 ? q1_ctf_side(c.userinfos[c.playernum]) : 0;
  const bool on = r.have_bases && q1_ctf_on(c.serverinfo) && side_joined != 0;
  const int own = on ? side_joined - 1 : 0;
  const bool was_on = v.on;
  sb::CtfFlag flags[2];
  for (int side = 0; side < 2; side++) {
    sb::CtfFlag& f = flags[side];
    const sb::CtfFlag& was = side == own ? v.ours : v.theirs;
    f = was_on ? was : sb::CtfFlag{};
    f.base = r.bases[static_cast<size_t>(side)];
    if (!was_on) f.at = f.base;
  }

  // The mod's words, a line at a time; the gold letters are read as plain ones.
  if (r.prints_read > c.prints.size()) r.prints_read = 0;
  for (; r.prints_read < c.prints.size(); r.prints_read++) {
    for (const char ch : c.prints[r.prints_read]) {
      if (ch == '\n') {
        Q1CtfHeard h;
        if (on && q1_ctf_hear(r.line, h)) apply_heard(c, h, flags);
        r.line.clear();
      } else {
        r.line += static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);
      }
    }
  }
  if (!on) {
    v.on = false;
    return;
  }

  // What the frame shows wins over what was said: a flag drawn stands home at its base or lies
  // dropped (a carried one is drawn on its carrier, whose effects say which he holds).
  if (const ClientFrame* fr = newest(c)) {
    for (const EntityState& e : fr->ents) {
      if (e.modelindex <= 0 || static_cast<size_t>(e.modelindex) >= c.models.size() ||
          c.models[static_cast<size_t>(e.modelindex)] != kFlagModel)
        continue;
      sb::CtfFlag& f = flags[e.skin == 0 ? 0 : 1];
      f.at = e.origin;
      f.at_known = true;
      f.carrier = -1;
      f.state =
          apart(e.origin, f.base) < kAtBase ? sb::CtfFlagState::home : sb::CtfFlagState::dropped;
    }
  }
  for (int p = 0; p < 32; p++) {
    if (!c.player_seen[p] || c.userinfos[p].empty()) continue;
    for (int side = 0; side < 2; side++) {
      if ((c.players[p].effects & kCarriesFlag[side]) == 0) continue;
      sb::CtfFlag& f = flags[side];
      f.state = sb::CtfFlagState::carried;
      f.carrier = p + 1;
      f.at = c.players[p].origin;
      f.at_known = true;
    }
  }
  for (sb::CtfFlag& f : flags)
    if (f.state == sb::CtfFlagState::carried && f.carrier > 0 && !c.player_seen[f.carrier - 1])
      f.at_known = false;
  v.ours = flags[own];
  v.theirs = flags[1 - own];
  v.on = true;
}

}  // namespace shooters_edge::net
