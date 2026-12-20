// Quake II's flags as its client is sent them (ctf_q2.hpp).
//
// ge:summary Quake II's flags off the server's info, the flag stats, the players' effects and items
// ge:keywords q2 ctf capture-the-flag flag-stat carrier ef-flag dropped-flag ctf-view
// ge:skill bots net
// ge:test tests/bot_q2_ctf_test.cpp
#include "bot/q2/ctf_q2.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace shooters_edge::net {

namespace dc = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr std::string_view kBaseClass[2] = {"item_flag_team1", "item_flag_team2"};
constexpr std::string_view kFlagModel[2] = {"players/male/flag1.md2", "players/male/flag2.md2"};
constexpr std::string_view kFlagPicture[2] = {"i_ctf1", "i_ctf2"};
constexpr int kFlagEffect[2] = {0x00040000, 0x00080000};
constexpr int kStatFlagPicture[2] = {17, 19};
constexpr int kStatCarriedPicture = 21;  // the flag the client itself holds, blinking
constexpr int kStatJoined[2] = {22, 23};
constexpr float kAwayFromBase = 64;  // a flag drawn this far from its base lies dropped, units

float apart(sh::Vec3f a, sh::Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

std::string_view picture(const dc::DemoState& st, int stat) {
  const int i = st.q2_stats[static_cast<size_t>(stat)];
  return i > 0 && static_cast<size_t>(i) < st.images.size()
             ? std::string_view(st.images[static_cast<size_t>(i)])
             : std::string_view();
}

std::string_view model(const dc::DemoState& st, int index) {
  return index > 0 && static_cast<size_t>(index) < st.models.size()
             ? std::string_view(st.models[static_cast<size_t>(index)])
             : std::string_view();
}

}  // namespace

bool q2_ctf_bases(const ge::brush::Map& map, std::array<sh::Vec3f, 2>& out) {
  bool found[2] = {false, false};
  for (const ge::brush::Entity& e : map.entities)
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

bool q2_ctf_on(const dc::DemoState& st) {
  // A client is sent no server info: the mod's flag pictures on the picture list say it plays.
  for (const std::string& name : st.images)
    if (name == kFlagPicture[0] || name == kFlagPicture[1]) return true;
  return false;
}

int q2_ctf_side(const dc::DemoState& st) {
  for (int side = 0; side < 2; side++)
    if (st.q2_stats[static_cast<size_t>(kStatJoined[side])] != 0) return side + 1;
  return 0;
}

int q2_ctf_side_of_look(const std::string& look) {
  const size_t slash = look.rfind('/');
  const std::string_view skin =
      slash == std::string::npos ? std::string_view() : std::string_view(look).substr(slash + 1);
  return skin == "ctf_r" ? 1 : skin == "ctf_b" ? 2 : 0;
}

void q2_read_ctf(const dc::DemoState& st, const std::array<sh::Vec3f, 2>& bases, bool have_bases,
                 sb::CtfView& v) {
  const int side_joined = q2_ctf_side(st);
  if (!have_bases || !q2_ctf_on(st) || side_joined == 0) {
    v.on = false;
    return;
  }
  const int own = side_joined - 1;
  const bool was_on = v.on;
  sb::CtfFlag flags[2];
  for (int side = 0; side < 2; side++) {
    sb::CtfFlag& f = flags[side];
    const sb::CtfFlag& was = side == own ? v.ours : v.theirs;
    f.base = bases[static_cast<size_t>(side)];
    const std::string_view pic = picture(st, kStatFlagPicture[side]);
    const std::string_view home = kFlagPicture[side];
    if (pic.empty())
      f.state = was_on ? was.state : sb::CtfFlagState::home;  // blinking after a capture
    else if (pic.size() == home.size() + 1 && pic.substr(0, home.size()) == home)
      f.state = pic.back() == 'd'   ? sb::CtfFlagState::dropped
                : pic.back() == 't' ? sb::CtfFlagState::carried
                                    : sb::CtfFlagState::home;
    else
      f.state = sb::CtfFlagState::home;
    f.at = f.state == sb::CtfFlagState::home ? f.base : was.at;
    f.at_known = f.state == sb::CtfFlagState::home;
  }
  for (size_t n = 1; n < st.entities.size(); n++) {
    const dc::DemoEntity& e = st.entities[n];
    if (!e.present) continue;
    for (int side = 0; side < 2; side++) {
      sb::CtfFlag& f = flags[side];
      if (f.state == sb::CtfFlagState::carried && (e.effects & kFlagEffect[side]) != 0) {
        f.carrier = static_cast<int32_t>(n);
        f.at = e.origin;
        f.at_known = true;
      }
      if (f.state == sb::CtfFlagState::dropped && model(st, e.model) == kFlagModel[side] &&
          apart(e.origin, f.base) > kAwayFromBase) {
        f.at = e.origin;
        f.at_known = true;
      }
    }
  }
  // The client's own carrying: its own entity may not be sent with the flag's effect, but the
  // mod blinks the flag it holds on its status bar (`kStatCarriedPicture`). A carrier not seen
  // in this frame stays the one known while the flag stays carried.
  const int theirs = 1 - own;
  if (flags[theirs].state == sb::CtfFlagState::carried &&
      picture(st, kStatCarriedPicture) == kFlagPicture[theirs])
    flags[theirs].carrier = st.player + 1;
  for (int side = 0; side < 2; side++) {
    sb::CtfFlag& f = flags[side];
    const sb::CtfFlag& was = side == own ? v.ours : v.theirs;
    if (f.state == sb::CtfFlagState::carried && f.carrier < 0 && was_on &&
        was.state == sb::CtfFlagState::carried)
      f.carrier = was.carrier;
  }
  for (sb::CtfFlag& f : flags)  // a dropped flag never seen yet: looked for at its base
    if (f.state == sb::CtfFlagState::dropped && !f.at_known && f.at.x == 0 && f.at.y == 0 &&
        f.at.z == 0)
      f.at = f.base;
  v.ours = flags[own];
  v.theirs = flags[1 - own];
  v.on = true;
}

}  // namespace shooters_edge::net
