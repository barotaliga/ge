// ANOTHER GAME'S MONSTERS IN A CAMPAIGN LEVEL, for the `campaign-play` lab's hosts (solo_q1.hpp,
// solo_q2.hpp): the level's entity text as classic remix's `cr_monsters` rewrites it
// (client/remix/remix.hpp's `remix_monsters`), each guest made as hard as the one it replaces or
// not (`cr_monsters_match`). So a level played with guests is the one a player would get, and its
// deaths are set against the same level's at home.
//
// `SoloHurt` is what a level took off him: a level passed without a death still says how hard it
// was.
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary A campaign level's monsters swapped by classic remix for the lab that plays levels
// ge:keywords lab campaign-play solo-host cr_monsters cr_monsters_match remix guests balance
// ge:skill labs shooterbots
// ge:test tests/shooters_edge_monster_might_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "shooterbots/solo_level.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace shooters_edge::labs {

struct SoloGuests {
  std::string game;   // whose monsters: q1, q2 or rtcw; empty, the level's own
  bool match = true;  // as hard as those they replace
  int swapped = 0;    // on the last level read

  // `entities` of a level of game `played`, its monsters made `game`'s.
  bool dress(std::string& entities, const std::string& played, std::string& error) {
    swapped = 0;
    if (game.empty() || game == played) return true;
    client::RemixReport report;
    std::string out;
    if (!client::remix_monsters(entities, played, game, out, &report, error, nullptr, match))
      return false;
    for (const client::RemixSwap& s : report.swaps) swapped += s.count;
    entities = std::move(out);
    return true;
  }
};

// What the level took off him in all, armour and health together, deaths and all: seen at every
// look. What he was before a save is not hurt, nor is the health over a hundred that wears off by
// ones.
struct SoloHurt {
  double taken = 0;

  // What each sort of monster did: the seconds it was after him in plain sight, and what it took.
  struct Foe {
    double seen_s = 0, took = 0;
  };
  std::map<std::string, Foe, std::less<>> foes;

  // `v` as the game's `look` filled it; `by`: the thing whose blow last hurt him.
  void see(const ge::shooterbots::SoloView& v, int32_t by) {
    const float now = std::max(v.me.health, 0.0f) + v.me.armour;
    const float lost = was_ - now;
    const double went = v.now - at_;
    at_ = v.now;
    for (const ge::shooterbots::SoloThing& t : v.things) {
      if (t.kind != ge::shooterbots::SoloKind::foe) continue;
      if (const auto at = names_.find(t.id); at == names_.end() || at->second != t.sort)
        names_[t.id] = std::string(t.sort);
      if (t.awake && alive_ && went > 0 && went < 1 && v.clear(t.middle(), t.id))
        foes[names_[t.id]].seen_s += went;
    }
    if (alive_ && lost > 0 && !(lost == 1 && was_ > 100)) {
      taken += lost;
      if (const auto who = names_.find(by); who != names_.end()) foes[who->second].took += lost;
    }
    was_ = now;
    alive_ = !v.me.dead;
  }

 private:
  std::map<int32_t, std::string> names_;
  double at_ = 0;
  float was_ = 0;
  bool alive_ = false;
};

}  // namespace shooters_edge::labs
