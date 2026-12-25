// CLASSIC REMIX CHANGED WHILE A MAP IS PLAYED. Most cr_ settings apply at once; a few wait for the
// next map, because what they swap is laid down as a map starts:
//
// - **At once**: the players' figure (`cr_player`: the world drawn is read again behind the game),
//   their movement (`cr_physics`, and over a mod with `cr_over_mods`), the sounds, the announcer,
//   the awards, the blood on the view, the hit beep, the menu and the crosshair; `cr_enabled` for
//   these.
// - **From the next map**: the items and their balance (`cr_items*`), the monsters (`cr_monsters`)
//   and the mission packs (`cr_expansions`), which are the map's own things; the bots that joined
//   it (`cr_bots`); the players' boxes (`cr_player_collision`: a player standing where only his
//   old box fits would be stuck).
//
// `live_remix` is the remix a map is played with after a change: the settings its start took for
// the parts that wait, the settings now for the rest. The window wears that (main_calls.cpp's
// `remix_sync`), the running server is given the lines that differ (`listen_remix`), and the
// console says which of the settings changed wait (`remix_waits_line`).
//
// ge:summary Classic remix changed during a map: what applies at once, what waits, server lines
// ge:keywords remix live-settings live_remix remix_waits_line listen_remix changed_lines mid-map
// ge:keywords cr_physics cr_sounds cr_player cr_enabled next-map waits
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_remix_live_test.cpp
#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/remix.hpp"

namespace shooters_edge::client {

struct Listen;

// The cr_ settings the map played started with (`taken`) and those last looked at (`seen`): the
// player's own, and apart from them the ones a server joined or a demo tells (`theirs`), so his own
// map goes on as it was once theirs is left.
struct RemixPlayed {
  struct Side {
    RemixSettings taken, seen;
    bool began = false;  // a map was started with them: only then does one wait for the next
  };
  Side own, told;
  RemixSettings hosted;  // the player's own as the server program he hosts was last told them
  bool theirs = false;   // whose the window last wore
  Side& of(bool whose) { return whose ? told : own; }
  bool current(const RemixSettings& now, bool whose) const {
    return whose == theirs && now == (whose ? told : own).seen;
  }
  // Whether the player asked for something else since: a server's settings put on as he joins, and
  // his own coming back as he leaves, are no wish of his.
  bool asked_anew(const RemixSettings& now, bool whose) const {
    return !whose && remix_parts(own.seen) != remix_parts(now);
  }
  void take(const RemixSettings& now, bool whose, bool starting) {
    if (starting) of(whose).taken = now, of(whose).began = true;
    of(whose).seen = now;
    theirs = whose;
  }
};

// The remix a map started with `taken` is played with once the settings are `now`.
RemixSettings live_remix(const RemixSettings& taken, const RemixSettings& now);

// The console's line for the settings that changed from `was` to `now` and wait for the next map,
// the map played with `taken`: "" when each of them applied at once.
std::string remix_waits_line(const RemixSettings& taken, const RemixSettings& was,
                             const RemixSettings& now);

// The server lines that take a running match from the remix lines `had` to `has`, each setting by
// its last line in either. One a line of `own` sets (the match's own settings, which come after the
// remix's) is left as it is; one `has` no longer sets goes back to `value_of`'s answer, and a
// server info key told no more is told empty.
std::vector<std::string> changed_lines(
    std::span<const std::string> had, std::span<const std::string> has,
    std::span<const std::string> own,
    const std::function<std::string(const std::string& name)>& value_of);

// The settings the lines `has` set that those of `had` did not: their values are the match's own
// until the lines run.
std::vector<std::string> settings_first_set(std::span<const std::string> had,
                                            std::span<const std::string> has);

// The remix lines the listen's options hold for the rules it plays: the worn arsenal and physics
// (over a mod's own rules, `cr_over_mods`' physics alone), then the server info that tells them.
std::vector<std::string> listen_remix_lines(const Listen& l);

// The lines that take a running server of a game whose matches are its own server's (Quake III
// Arena) from the physics `had` to those `r` now names; the rest of its remix waits for a map
// (remix.hpp's `own_server_remix`).
std::vector<std::string> own_server_changes(const RemixFiles& r, const profiles::RemixPhysics* had);

// The lines that take the server played from the remix it has to the one the options now hold, a
// setting no longer worn put back as it was; the options' remix is what it has from here on.
std::vector<std::string> listen_remix_moves(Listen& l);

// The match or campaign played given the remix its options now hold, as far as it has changed since
// the map started or the last call; the match keeps it for its next maps.
void listen_remix(Listen& l);

}  // namespace shooters_edge::client
