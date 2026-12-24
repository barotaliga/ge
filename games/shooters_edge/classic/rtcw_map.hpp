// A RETURN TO CASTLE WOLFENSTEIN MAP IN THE THIRD FAMILY'S PLAIN WORDS: classic remix plays its
// match maps and its campaign's by another game's rules, which know doors, buttons, lifts, walls
// and triggers but none of what that game's own scripts, sides and goals do. The entity text is
// rewritten once, as the map is read, into the words Quake III Arena's maps use (and Quake II's two
// more, when it is the host); from there the map goes the way of any map of that family.
//
// - **Starts**: a match map's side and flag starts are everyone's (`info_player_deathmatch`), two
//   on one spot taken once. A campaign map has one start and gets more where its soldiers stood, as
//   far apart as they lie.
// - **Doors**: a sliding door is a `func_door`. It keeps its name only when a button or a trigger
//   that is left calls it; else it opens to whoever comes near, a key asked for or not. A door on
//   hinges stands open (left out); Quake II swings it.
// - **What a hand is laid on** (`func_invisible_user`) is a trigger touched.
// - **What breaks** (`func_explosive`): what only a charge opens is open; Quake II breaks the rest
//   by its own rules; elsewhere a pane, a board or a curtain is broken already and a crate stands.
// - **What the map's script moves or takes away** is not there: a gate in a match with no goals
//   would shut the map in two for good. The rest of its pieces are walls.
// - **Items** keep the map's own names for the item roles to read (profiles/remix.hpp). A match map
//   holds none: it gets the set laid for it (rtcw_laid_items.hpp), and one we have no set for lays
//   its things at every other start.
// - Everything else (its soldiers, their markers, lamps, sounds, models) is left out.
//
// ge:summary A Return to Castle Wolfenstein map's entities rewritten in Quake III Arena's words
// ge:keywords rtcw_map_entities rtcw classic-remix foreign-map func_door_rotating func_explosive
// ge:keywords func_invisible_user script_mover team_ctf spawn starts map-script gate laid-items
// ge:skill classic shooter
// ge:test tests/classic_rtcw_map_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::brush {
struct Map;
}

namespace ge::classic {

// The version its maps carry, by which they are told from Quake III Arena's of the same family.
inline constexpr int32_t kRtcwMapVersion = 47;

struct RtcwMapText {
  std::string_view name;      // the map's, with no folder: which laid set it takes
  std::string_view entities;  // the map's own text
  std::string_view script;    // `maps/<name>.script`, "" when there is none
};

// `text` as `host` ("q1", "q2", "q3") is to read it, the items still in the map's names. False with
// `error` when the text does not parse.
bool rtcw_map_entities(const RtcwMapText& text, const ge::brush::Map& map, std::string_view host,
                       std::string& out, std::string& error);

}  // namespace ge::classic
