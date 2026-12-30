// A MAP'S DOORS, BUTTONS AND PLATS SAID IN ANOTHER GAME'S WORDS: classic remix plays one game's map
// by another game's rules, and the two read the same keys differently. The entity text is
// rewritten once, as the map is given to the hosting game, so the host's own movers run it.
//
// QUAKE'S MAPS in Quake II or Quake III Arena:
//
// - **Doors that touch open as one.** Quake joins every `func_door` whose box, as the map drew it,
//   touches another's (spawnflag 4 keeps a door apart); the hosts join only doors sharing a `team`.
//   A touching group is given a team, and the one name and the health any of it has: a hatch of
//   two plates with one plate named opens whole by its button, and never by walking up to it. Two
//   doors with different names stay apart, each answering its own.
// - **Spawnflags**: of a door's, starting open (1) and toggling (32) mean the same in Quake II and
//   are kept, as are the bits that leave a thing out of a skill or a match (256 to 2048), which
//   every game reads alike; the rest (4 apart, 8 and 16 the keys) are other things there and are
//   cleared.
// - **Defaults a map leaves out**: a button is back after 1 s (3 in Quake II), a plat runs at 150
//   units/s (200).
// - **Secret doors** (`func_door_secret`) say their few bits in Quake II's words, which Quake III
//   Arena's rules read too: aside to the left (2) or down (4) mean the same; Quake's stay-open bit
//   (1) is a wait of -1; its shot-though-named bit (16) is Quake II's 1; one never shot (8) that
//   nothing names is given a name, since a door without one is shot open.
// - **A trigger no touch fires** (`trigger_multiple` or `trigger_once` with spawnflag 1) only
//   passes a use on: Quake II's `trigger_relay`.
// - **Walls** stand as they were drawn, whatever angle or spawnflags the map gives them, and one
//   that is walked through (`func_illusionary`) is a `func_wall` whose model stops nothing
//   (brush/cells.hpp).
//
// Any other pair of games: the text as it is.
//
// ge:summary One classic game's doors, buttons and plats rewritten in the hosting game's keys
// ge:keywords hosted_movers remix quake-map func_door func_button func_plat door-link door-team
// ge:keywords func_wall func_illusionary func_door_secret
// ge:keywords touching-doors entity-text spawnflags trigger_relay notouch
// ge:skill classic shooter
// ge:test tests/classic_hosted_movers_test.cpp
#pragma once

#include <string>
#include <string_view>

namespace ge::brush {
struct Map;
}

namespace ge::classic {

// `text`, the entities of a map of game `from` ("q1", "q2", "q3"), in the words of game `host`.
// `map` is the same map with its cells made brushes (brush/cells.hpp), whose models' boxes are the
// brushes' own. False with `error` when the text does not parse.
bool hosted_movers(std::string_view text, const ge::brush::Map& map, std::string_view from,
                   std::string_view host, std::string& out, std::string& error);

}  // namespace ge::classic
