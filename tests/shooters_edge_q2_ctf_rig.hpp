// The capture the flag tests' match: a long hall with a base at each end, two reds and two blues.
//
// ge:summary A capture the flag match in a hall for tests: two a side, moved, run and killed
// ge:keywords q2-ctf q2-techs test rig hall match
// ge:skill shooter
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/server/q2_ctf.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace ctf_rig {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

inline constexpr float kRedX = -900, kBlueX = 900;  // the flags' places on the hall's middle line
inline constexpr float kWallX = 1008;

inline br::Entity entity(const char* classname, float x, float y, const char* angle = "0") {
  br::Entity e;
  e.pairs = {{"classname", classname},
             {"origin", std::to_string(x) + " " + std::to_string(y) + " 24"},
             {"angle", angle}};
  return e;
}

// A long hall: a base at each end, two deathmatch spots in the middle, a wall behind blue's base.
inline std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  const float wall_lo[3] = {kWallX, -256, 0}, wall_hi[3] = {kWallX + 16, 256, 512};
  w.models[0].push_back(br::box_brush(wall_lo, wall_hi, sh::kSqSolid, "world/wall"));
  for (const float x : {-300.f, 300.f}) {
    w.entities.push_back(entity("info_player_deathmatch", x, 180));
    w.entities.push_back(entity("info_player_deathmatch", x, -180));
  }
  for (const float y : {-200.f, -140.f, 140.f, 200.f}) {
    w.entities.push_back(entity("info_player_team1", -700, y));
    w.entities.push_back(entity("info_player_team2", 700, y, "180"));
  }
  w.entities.push_back(entity("item_flag_team1", kRedX, 0));
  w.entities.push_back(entity("item_flag_team2", kBlueX, 0));
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error));
  return map;
}

inline constexpr int kPlayers = 4;

struct Match {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  uint8_t buttons[kPlayers] = {};  // what each holds down
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

inline void load(Match& m) {
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  CHECK_MSG(m.r.start(map, error), error);
}

inline void run(Match& m, double seconds) {
  for (int i = 0; i < static_cast<int>(seconds / 0.013) + 1; i++) {
    sh::Packet packets[kPlayers];
    int n = 0;
    ++m.sequence;
    for (int c = 0; c < kPlayers; c++) {
      if (!m.s().clients[c].active) continue;
      packets[n].client = c;
      packets[n].sequence = m.sequence;
      sh::MoveCmd cmd;
      cmd.msec = 13;
      cmd.buttons = m.buttons[c];
      packets[n].cmds[0] = packets[n].cmds[1] = packets[n].cmds[2] = cmd;
      n++;
    }
    m.r.frame(packets, n);
  }
}

// The flags alone, no techs to run into.
inline constexpr const char* kNoTechs = "dmflags 524288";

// Red: 0 and 1. Blue: 2 and 3.
inline std::unique_ptr<Match> match(const char* setting = kNoTechs,
                                    gc::Q2Pack pack = gc::Q2Pack::ctf) {
  auto m = std::make_unique<Match>();
  sv::Q2ServerOptions o;
  o.pack = pack;
  m->r = sv::q2_runner(sv::make_q2_server(o));
  m->r.console("deathmatch 1");
  for (std::string_view rest = setting; !rest.empty();) {  // settings apart by `;`
    const size_t end = std::min(rest.find(';'), rest.size());
    m->r.console(std::string(rest.substr(0, end)));
    rest.remove_prefix(std::min(end + 1, rest.size()));
  }
  load(*m);
  const char* const names[kPlayers] = {"Ana", "Bea", "Cy", "Dan"};
  for (int i = 0; i < kPlayers; i++) {
    m->r.connect(i, names[i], false, false);
    if (m->s().ctf.on) m->r.client_command(i, i < 2 ? "team red" : "team blue");
  }
  run(*m, 0.1);
  return m;
}

// Onto the middle line at `x`, and a frame for what he touches there.
inline void step_to(Match& m, int i, float x, float y = 0) {
  int32_t* o = m.p(i).move.origin;
  o[0] = static_cast<int32_t>(x * 8);
  o[1] = static_cast<int32_t>(y * 8);
  o[2] = 24 * 8 + 1;
  run(m, 0.12);
}

// The last one in, whom no later one's arrival on his spot has killed.
inline constexpr int kLast = kPlayers - 1;

inline bool heard(const Match& m, const std::string& part,
                  sv::EventKind kind = sv::EventKind::print) {
  const auto& events = m.s().out.events;
  return std::any_of(events.begin(), events.end(), [&](const sv::NetEvent& e) {
    return e.kind == kind && e.text.find(part) != std::string::npos;
  });
}

inline void kill(Match& m, int slot, int killer) {
  m.p(slot).body.armour_count = 0;
  m.p(slot).invulnerable_until = 0;
  sv::fight_hurt(m.s(), slot, killer, {1, 0, 0}, 1000, 0, 0);
  CHECK(!m.p(slot).alive);
}

}  // namespace ctf_rig
