// Quake III Arena's flags as its client is sent them (ctf_q3.hpp).
//
// ge:summary Quake III Arena's flags off the server's info, flag status, players and items
// ge:keywords q3 ctf capture-the-flag flag-status carrier dropped-flag ctf-view
// ge:skill bots net
// ge:test tests/bot_q3_ctf_test.cpp
#include "bot/q3/ctf_q3.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr std::string_view kBaseClass[2] = {"team_CTF_redflag", "team_CTF_blueflag"};
constexpr int32_t kFlagPower[2] = {gc::kQ3PowerRedFlag, gc::kQ3PowerBlueFlag};
constexpr float kAwayFromBase = 64;  // a flag item this far from its base lies dropped, units

// An info string's value of `key` ("" none).
std::string info_value(const std::string& info, const std::string& key) {
  const std::string k = "\\" + key + "\\";
  const size_t at = info.find(k);
  if (at == std::string::npos) return {};
  const size_t from = at + k.size();
  return info.substr(from, info.find('\\', from) - from);
}

// The item row of each flag (red's, blue's) in the game's table.
std::array<int32_t, 2> flag_rows() {
  std::array<int32_t, 2> rows{-1, -1};
  const std::span<const gc::Q3Item> items = gc::q3_items();
  for (size_t i = 1; i < items.size(); i++)
    for (int side = 0; side < 2; side++)
      if (items[i].class_name == kBaseClass[side]) rows[side] = static_cast<int32_t>(i);
  return rows;
}

float apart(sh::Vec3f a, sh::Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

}  // namespace

bool q3_ctf_bases(const ge::bsp::Map& map, std::array<sh::Vec3f, 2>& out) {
  bool found[2] = {false, false};
  for (const ge::bsp::Entity& e : map.entities)
    for (int side = 0; side < 2; side++) {
      if (found[side] || e.get("classname") != kBaseClass[side]) continue;
      sh::Vec3f p;
      if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &p.x, &p.y, &p.z) == 3) {
        out[static_cast<size_t>(side)] = p;
        found[side] = true;
      }
    }
  return found[0] && found[1];
}

void q3_read_ctf(const Q3ServerStream& st, int32_t now_ms, const std::array<sh::Vec3f, 2>& bases,
                 bool have_bases, sb::CtfView& v) {
  v.on = false;
  if (!st.has_game || !have_bases) return;
  const std::vector<std::string>& cs = st.game.strings;
  if (std::atoi(info_value(cs[server::kQ3CsServerInfo], "g_gametype").c_str()) !=
      gc::kQ3GameCaptureTheFlag)
    return;
  const int32_t me = st.game.client;
  if (me < 0 || me >= gc::kQ3MaxClients) return;
  const int team = std::atoi(
      info_value(cs[static_cast<size_t>(server::kQ3CsPlayers) + static_cast<size_t>(me)], "t")
          .c_str());
  if (team != gc::kQ3TeamRed && team != gc::kQ3TeamBlue) return;
  const int own = team == gc::kQ3TeamRed ? 0 : 1;
  const std::string& status = cs[server::kQ3CsFlagStatus];
  const std::array<int32_t, 2> rows = flag_rows();
  const Q3Snapshot& snap = st.newest;

  sb::CtfFlag flags[2];
  for (int side = 0; side < 2; side++) {
    sb::CtfFlag& f = flags[side];
    const sb::CtfFlag& was = side == own ? v.ours : v.theirs;
    f.base = bases[static_cast<size_t>(side)];
    const char c =
        static_cast<size_t>(side) < status.size() ? status[static_cast<size_t>(side)] : '0';
    f.state = c == '1'   ? sb::CtfFlagState::carried
              : c == '2' ? sb::CtfFlagState::dropped
                         : sb::CtfFlagState::home;
    f.at = f.state == sb::CtfFlagState::home ? f.base : was.at;
    f.at_known = f.state == sb::CtfFlagState::home;
    if (f.state != sb::CtfFlagState::carried) continue;
    // Its carrier: the client's own player, else a player of the snapshot with the flag's power.
    if (snap.valid && snap.player.powerups[kFlagPower[side]] != 0) {
      f.carrier = me + 1;
      f.at = gc::q3_vec(snap.player.origin);
      f.at_known = true;
    }
  }
  if (snap.valid)
    for (int i = 0; i < snap.entity_count; i++) {
      const gc::Q3EntityState& e = st.entity(snap, i);
      for (int side = 0; side < 2; side++) {
        sb::CtfFlag& f = flags[side];
        if (f.state == sb::CtfFlagState::carried && e.type == gc::kQ3KindPlayer && e.number != me &&
            (e.powerups & (1 << kFlagPower[side])) != 0) {
          f.carrier = e.number + 1;
          f.at = gc::q3_at(e.pos, now_ms);
          f.at_known = true;
        }
        if (f.state == sb::CtfFlagState::dropped && e.type == gc::kQ3KindItem &&
            e.model == rows[static_cast<size_t>(side)] && (e.flags & gc::kQ3EfNoDraw) == 0) {
          const sh::Vec3f at = gc::q3_at(e.pos, now_ms);
          if (apart(at, f.base) > kAwayFromBase) {
            f.at = at;
            f.at_known = true;
          }
        }
      }
    }
  // A dropped flag never seen yet: looked for at its base's way out, not at the origin.
  for (sb::CtfFlag& f : flags)
    if (f.state == sb::CtfFlagState::dropped && !f.at_known && f.at.x == 0 && f.at.y == 0 &&
        f.at.z == 0)
      f.at = f.base;
  v.ours = flags[own];
  v.theirs = flags[1 - own];
  v.on = true;
}

}  // namespace shooters_edge::net
