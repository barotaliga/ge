// A GAME'S COMPANIONS ON ITS OWN RULES: bots seated beside the window's player in a single-player
// or co-op game that runs on the rules themselves (a game module's, `ClientModule::companions`),
// which the match path (q1/net/qw_game.cpp) owns once `addbot` is typed outside deathmatch. The
// shared code asks through this face; the module's own party plays them (Quake II's:
// q2/client/q2_party.hpp).
//
// ge:summary A game's companions on its own rules: the face the match path seats them through
// ge:keywords companions addbot removebot coop party client-module companion-seats
// ge:skill shooter bots
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooter/client.hpp"
#include "shooterbots/aim.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::client {

class Companions {
 public:
  virtual ~Companions() = default;
  // How many are seated.
  virtual int size() const = 0;
  // One of `skill` seated on `rules` (playing `map`) in the lowest slot free on them and outside
  // `held` (a bit a slot taken elsewhere): its slot, or -1 with `error`.
  virtual int add(const server::RulesRunner& rules, const server::MapSpec& map,
                  ge::shooterbots::AimSkill skill, uint32_t held, std::string& error,
                  bool helper) = 0;
  // The highest one's slot, or -1 when none is seated.
  virtual int last() const = 0;
  // The one in `slot` forgotten (the caller drops its player).
  virtual void forget(int slot) = 0;
  // The name the one in `slot` plays under.
  virtual const std::string& name(int slot) const = 0;
  // A map entered on `rules`: each made afresh on it, connected again first when `reconnect`. A
  // map none can walk empties the party, said in `error`, the slots it held in `gone`.
  virtual void enter(const server::RulesRunner& rules, const server::MapSpec& map, bool reconnect,
                     std::vector<int>& gone, std::string& error) = 0;
  // Their packets for the next frame (each `msec` long), appended to `out`.
  virtual void packets(const server::RulesRunner& rules, int msec,
                       std::vector<ge::shooter::Packet>& out) = 0;

  bool turned_coop = false;  // the game was single player until the first one came
};

}  // namespace shooters_edge::client
