// The scripted recording's world and its writing.
//
// ge:summary The scripted Quake III Arena recording: its world by the snapshot, its blocks
// ge:keywords q3 demo fixture script snapshots delta-base lost-message
// ge:skill shooter replay net testing
// ge:test tests/shooters_edge_q3_demo_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"

#include <map>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

namespace shooters_edge::client {

namespace {

using net::Q3EntityState;
using net::Q3PlayerState;

constexpr int kItems = 4, kFirstItem = 70, kOther = 1, kFirstRocket = 100;
constexpr int kPlayers = 544;  // the first player's config string
constexpr int kFirstDeath = 200, kEventStays = 6;
constexpr size_t kLevelStart = 21;  // the string that says when the level began
constexpr int kRocketEvery = 20, kRocketLife = 12;
// Kinds and paths by their numbers on the wire (the rules name them).
constexpr int kKindPlayer = 1, kKindItem = 2, kKindMissile = 3;
constexpr int kPathInterpolate = 1, kPathLinear = 2;

// The vendored functions, so the script's floats are the same bits on every machine.
float cos_of(float x) { return float(ge::core::libm::cos(double(x))); }
float sin_of(float x) { return float(ge::core::libm::sin(double(x))); }

// One snapshot's world.
struct Frame {
  int32_t server_time = 0;
  Q3PlayerState player = {};
  std::vector<Q3EntityState> entities;  // rising numbers
};

Q3EntityState item(int i) {
  Q3EntityState e = {};
  e.number = kFirstItem + i;
  e.type = kKindItem;
  e.model = 10 + i;
  e.pos.base[0] = float(-256 + 512 * (i & 1));
  e.pos.base[1] = float(-256 + 512 * (i >> 1));
  e.pos.base[2] = 16.0f;
  e.origin[0] = e.pos.base[0], e.origin[1] = e.pos.base[1], e.origin[2] = e.pos.base[2];
  return e;
}

Frame frame_at(const Q3DemoScript& s, int k) {
  Frame f;
  f.server_time = 10000 + k * s.step_ms;
  const float turn = float(k) * 0.05f;
  Q3PlayerState& p = f.player;
  p.command_time = f.server_time - 8;
  p.origin[0] = 300.0f * cos_of(turn);
  p.origin[1] = 300.0f * sin_of(turn);
  p.origin[2] = 24.125f;
  p.velocity[0] = 0.0f - 300.0f * sin_of(turn);  // never a negative zero: the wire has none
  p.velocity[1] = 300.0f * cos_of(turn);
  p.view_angles[1] = float((k * 3 + 90) % 360);
  p.view_height = 26;
  p.gravity = 800;
  p.speed = 320;
  p.ground_entity = net::kQ3EntityWorld;
  p.bob_cycle = (k * 13) & 255;
  p.weapon = 2 + (k / 60) % 4;
  p.stats[0] = 100 - (k / 25) * 5;  // health, falling in steps
  p.ammo[p.weapon] = 50 - k % 50;
  p.persistant[0] = k / 80;  // the score
  if (k >= 100 && k < 140) p.powerups[1] = 10000 + 140 * s.step_ms;

  Q3EntityState other = {};
  other.number = kOther;
  other.type = kKindPlayer;
  other.client = 1;
  other.pos.kind = kPathInterpolate;
  other.pos.base[0] = float(-400 + 4 * (k % 200));
  other.pos.base[1] = 64.5f;
  other.pos.base[2] = 24.0f;
  other.apos.kind = kPathInterpolate;
  other.apos.base[1] = 0.0f;
  other.legs_anim = 22 | ((k / 40) & 1) * 128;
  other.torso_anim = 11;
  other.weapon = 5;
  other.ground_entity = net::kQ3EntityWorld;
  f.entities.push_back(other);
  for (int i = 0; i < kItems; i++) {
    // An item is gone for a while after the player passes: left out of the snapshot.
    if (i == 2 && k % 90 >= 45 && k % 90 < 75) continue;
    f.entities.push_back(item(i));
  }
  for (int born = (k / kRocketEvery) * kRocketEvery; born >= 0 && k - born < kRocketLife;
       born -= kRocketEvery) {
    if (born == 0) break;
    Q3EntityState rocket = {};
    rocket.number = kFirstRocket + (born / kRocketEvery) % 8;
    rocket.type = kKindMissile;
    rocket.weapon = 5;
    rocket.pos.kind = kPathLinear;
    rocket.pos.time = 10000 + born * s.step_ms;
    const float aim = float(born) * 0.05f;
    rocket.pos.base[0] = 300.0f * cos_of(aim);
    rocket.pos.base[1] = 300.0f * sin_of(aim);
    rocket.pos.base[2] = 50.0f;
    rocket.pos.delta[0] = -900.0f * cos_of(aim);
    rocket.pos.delta[1] = -900.0f * sin_of(aim);
    rocket.other_entity = 0;
    f.entities.push_back(rocket);
  }
  for (size_t i = 0; i < s.deaths.size(); i++) {  // an entity that is only its event, a while
    const Q3DemoScript::Death& d = s.deaths[i];
    if (k < d.snapshot || k >= d.snapshot + kEventStays) continue;
    Q3EntityState told = {};
    told.number = kFirstDeath + int(i);
    told.type = int(ge::classic::kQ3KindEvents) + int(ge::classic::kQ3EvObituary);
    told.event_parm = d.means;
    told.other_entity = d.victim;
    told.other_entity2 = d.killer;
    f.entities.push_back(told);
  }
  return f;
}

}  // namespace

std::vector<uint8_t> write_q3_demo(const Q3DemoScript& s) {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);

  net::Q3GameState game;
  game.command_sequence = 3;
  game.strings[net::kQ3CsServerInfo] =
      "\\sv_hostname\\a scripted server\\mapname\\" + s.map +
      (s.protocol != 0 ? "\\protocol\\" + std::to_string(s.protocol) : std::string()) +
      "\\g_gametype\\" + (s.seats ? "3" : "0");
  game.strings[net::kQ3CsSystemInfo] = "\\sv_serverid\\1234567\\sv_pure\\0";
  if (s.level_start > 0) game.strings[kLevelStart] = std::to_string(s.level_start);
  game.strings[3] = "The scripted arena";
  game.strings[32] = "models/items/one.md3";
  for (int i = 0; i < kItems; i++) game.baselines[size_t(kFirstItem) + size_t(i)] = item(i);
  if (s.seats) {
    game.strings[size_t(kPlayers)] = "n\\Runner\\t\\1\\model\\sarge";
    game.strings[size_t(kPlayers) + 1] = "n\\Walker\\t\\2\\model\\visor";
  }
  game.client = 0;
  game.checksum_feed = 0x51C0FFEE;

  int32_t sequence = s.first_message;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    net::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }

  std::map<int32_t, Frame> received;  // the snapshots the recording client got, by sequence
  int32_t command = game.command_sequence;
  for (int k = 0; k < s.snapshots; k++, sequence++) {
    const Frame f = frame_at(s, k);
    const bool lost = s.lose_every > 0 && k > 0 && k % s.lose_every == 0;
    const bool whole = k == 0 || (s.whole_every > 0 && k % s.whole_every == 0);
    // The base: the newest snapshot the client held when the server wrote this one, which is two
    // messages back (its acknowledgement rode a command) or, past a loss, older.
    const Frame* base = nullptr;
    int back = 0;
    for (int b = 2; b <= 6 && !whole && !base; b++)
      if (received.count(sequence - b)) base = &received[sequence - b], back = b;

    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    if (k % 40 == 10)
      net::q3_write_server_command(w, ++command,
                                   "print \"snapshot " + std::to_string(k) + " reached\\n\"");
    if (k % 40 == 30)
      net::q3_write_server_command(w, ++command, "cs 3 \"The scripted arena, later\"");
    for (const auto& [at, line] : s.commands)
      if (at == k) net::q3_write_server_command(w, ++command, line);
    const uint8_t areas[2] = {uint8_t(k & 1 ? 0xFE : 0xFC), 0xFF};
    net::Q3SnapshotOut to{f.server_time, 0, areas, &f.player, f.entities};
    net::Q3SnapshotOut from;
    if (base) from = {base->server_time, 0, areas, &base->player, base->entities};
    net::q3_write_snapshot(w, to, base ? &from : nullptr, back, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    if (lost) continue;  // the server sent it; the client never got it
    received[sequence] = f;
    received.erase(sequence - 8);
    q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  q3_demo_end(file);
  return file;
}

std::vector<uint8_t> q3_sample_recording() {
  Q3DemoScript s;
  s.snapshots = 20;
  s.seats = true;
  return write_q3_demo(s);
}

}  // namespace shooters_edge::client
