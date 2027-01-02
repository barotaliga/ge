// The player a hub's Settings page shows on one of Wolfenstein's maps (`ClientModule::
// still_player`, client/tv/still_scene.hpp): a soldier hurt a little, a machine pistol in his hands
// and a clip half shot. He is written as a recording of one moment and played back, so his hand,
// his bar and his sights come from the same code as a recorded match's. A match's map shows him as
// a match does, his side and his class with him; any other as the campaign does.
//
// ge:summary Wolfenstein's player stood still for the hub's Settings page, one moment played back
// ge:keywords rtcw still_player still-scene rtcw_still_player settings preview hub
// ge:skill net shooter
// ge:test tests/rtcw_still_player_test.cpp
#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gen3/server_message.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

void rtcw_still_player(DemoState& s);  // rtcw_module.cpp's row

namespace {

namespace g3 = ge::gen3;
namespace gc = ge::classic;

constexpr int32_t kNowMs = 60'000;  // a minute into the level
constexpr int32_t kEyes = 40;       // above his middle
constexpr int32_t kAllies = 2;
constexpr size_t kKeptSide = 3;  // in what a player keeps through a death

net::RtcwPlayerState soldier(const DemoState& s, bool match) {
  net::RtcwPlayerState p;
  p.command_time = kNowMs;
  p.ground_entity = gc::kRtcwEntityWorld;
  p.view_height = kEyes;
  p.origin[0] = s.eye.x, p.origin[1] = s.eye.y, p.origin[2] = s.eye.z - float(kEyes);
  p.view_angles[0] = s.angles.x, p.view_angles[1] = s.angles.y;
  p.weapon = match ? int32_t{gc::kRtcwMpWeaponThompson} : int32_t{gc::kRtcwWeaponThompson};
  p.weapons[0] = int32_t(1U << uint32_t(p.weapon));
  const int32_t clip =
      match ? gc::rtcw_mp_weapon(p.weapon).clip_of : gc::rtcw_sp_clip_slot(p.weapon);
  const int32_t kept =
      match ? gc::rtcw_mp_weapon(p.weapon).ammo_of : gc::rtcw_sp_ammo_slot(p.weapon);
  p.ammo_clip[size_t(clip)] = 17;
  p.ammo[size_t(kept)] = 90;
  p.sprint_time = gc::kRtcwSprintFull;
  p.stats[gc::kRtcwStatHealth] = 87;
  p.stats[gc::kRtcwStatMaxHealth] = 100;
  p.stats[gc::kRtcwStatArmor] = match ? 0 : 62;  // a match has none
  if (match) p.persistant[kKeptSide] = kAllies;
  return p;
}

// One message as the server sent it, `told` between its two ends.
template <class Told>
void send(std::vector<uint8_t>& file, int32_t sequence, Told&& told) {
  std::vector<uint8_t> room(size_t(net::kRtcwWireLimits.message_bytes));
  g3::BitWriter w{room};
  w.write_long(0);
  told(w);
  w.write_byte(g3::kSvcEnd);
  rtcw_demo_append(file, sequence, std::span<const uint8_t>(room).first(w.size()));
}

template <class R>
std::vector<uint8_t> one_moment(const DemoState& s, gc::RtcwRelease release) {
  const bool match = release == gc::RtcwRelease::kMulti;
  net::RtcwGameState<R> level;
  level.client = 0;
  level.strings[0] = "\\mapname\\" + s.map + "\\protocol\\" +
                     std::to_string(gc::rtcw_protocol(release)) + "\\g_gametype\\" +
                     (match ? "5\\timelimit\\10" : "2");
  constexpr size_t kFirstSoldier = 544;
  const size_t line = match ? size_t(gc::rtcw_mp_text(kFirstSoldier)) : kFirstSoldier;
  level.strings[line] = "n\\player\\t\\" + std::to_string(match ? kAllies : 0);
  std::vector<uint8_t> file;
  send(file, 1, [&](g3::BitWriter& w) { net::rtcw_write_game_state<R>(w, level); });
  const net::RtcwPlayerState own = soldier(s, match);
  const uint8_t areas[] = {0xfe};
  const net::RtcwSnapshotOut<R> now = {own.command_time, 0, areas, &own, {}};
  send(file, 2,
       [&](g3::BitWriter& w) { net::rtcw_write_snapshot<R>(w, now, nullptr, 0, level.baselines); });
  rtcw_demo_end(file);
  return file;
}

}  // namespace

void rtcw_still_player(DemoState& s) {
  const bool match = s.map.starts_with("mp_");
  const auto release = match ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;
  Demo d;
  d.bytes = match ? one_moment<net::RtcwMpRecords>(s, release)
                  : one_moment<net::RtcwSpRecords>(s, release);
  rtcw_play_begin(d, release);
  std::string error;
  if (rtcw_play_next(d, error) != DemoRead::frame) return;
  // He stands where the page put him, to the last bit.
  d.state.eye = s.eye;
  d.state.angles = s.angles;
  d.state.kick = {};
  d.state.map = s.map;
  s = std::move(d.state);
}

}  // namespace shooters_edge::client
