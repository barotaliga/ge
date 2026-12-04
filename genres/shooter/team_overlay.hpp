// THE TEAM OVERLAY: a small table of the viewer's team, a row a player: the name, the place on
// the map, health and armour, the best weapons carried as one short word ("RLG": the rocket
// launcher and the lightning gun both) and the ammunition for the best of them. A team game is
// played off it: who is strong, who is where, who needs the pack.
//
// THE LINE THAT CARRIES IT. A client only knows its own player's figures, so the server tells
// each player about the rest of the team in a stuffed text line a client that does not know it
// takes for a comment and skips:
//
//   //tinfo <slot> <x> <y> <z> <health> <armour> <items> "<nick>" [<weapons> <ammo> <class>
//   <powers>]
//
// The first eight fields are the line QuakeWorld's match servers send and its recordings keep
// (the slot, where the player stands in whole units, health, armour, the game's item bits, a
// short nick or ""). The four after them are ours, on a server of ours in any game: the weapons
// word, the ammunition for the best weapon (-1: it takes none), the armour's class (0 none, 1
// light, 2 medium, 3 heavy) and the powerups' letters; `-` stands for an empty word. With them a
// client needs to know nothing of the game's item bits; without them the game's own reader
// (`TeamGear`) works them out of `items`, and the ammunition is not known.
//
// WHO IS TOLD. The server decides: a player is sent the lines of the team, a spectator every
// player's. So a client shows every slot it was told about, less the ones its roster knows to be
// on another team than the viewer's (a spectator following one player sees that player's team).
//
// THE ROWS. The client keeps the last line of every slot (`TeamBook`), drops a slot whose player
// left or changed team, and each frame turns the book into rows: the place named by the map's
// place names (the caller's `place_of`), sorted by name so a row does not jump as figures change.
// `team_cells` cuts the rows into the cells of a HUD strip (engine/hud/pictures.hpp), every
// column as wide as its widest entry, which the HUD's layout places and scales by the player's
// settings like any other element.
//
// ge:summary The team overlay: the //tinfo line, the book of teammates, rows and HUD strip cells
// ge:keywords team-overlay teaminfo tinfo team_info team_book team_rows team_cells teammates
// ge:keywords location health armour best-weapon rlg best-ammo powerups hud strip teamplay
// ge:keywords parse_team_info team_info_line team_gear
// ge:skill shooter ui net
// ge:test tests/shooter_team_overlay_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hud/face.hpp"
#include "hud/pictures.hpp"
#include "shooter/frag_feed.hpp"
#include "shooter/vec.hpp"
#include "ui/paint.hpp"

namespace ge::shooter {

inline constexpr int kTeamSlots = 32;
inline constexpr std::string_view kTeamInfoWord = "//tinfo";

// What a game's item bits say of a player's gear, when the line carries no words of ours.
struct TeamGear {
  std::string weapons;   // the best weapons' word ("RLG", "GL", ""), capitals
  int armour_class = 0;  // 0 none, 1 light, 2 medium, 3 heavy
  std::string powers;    // a letter each ("Q", "QP")
};

// One player's line.
struct TeamInfo {
  int slot = 0;
  Vec3f origin;
  int health = 0, armour = 0;
  uint32_t items = 0;
  std::string nick;
  // Ours (above); `geared` false: the line had the first eight fields alone.
  bool geared = false;
  TeamGear gear;
  int ammo = -1;
};

// The line as text, a newline at its end; `geared` lines carry our four fields.
std::string team_info_line(const TeamInfo& t);
// A stuffed line read; nullopt when it is not a team line or is damaged (a slot outside 0..31, a
// field missing). A line with other commands after a newline is read up to the newline.
std::optional<TeamInfo> parse_team_info(std::string_view text);

// The last line of every slot, and when it came (the caller's clock).
struct TeamBook {
  std::array<TeamInfo, kTeamSlots> info{};
  std::array<double, kTeamSlots> at = [] {
    std::array<double, kTeamSlots> a{};
    a.fill(-1e9);
    return a;
  }();
  void take(const TeamInfo& t, double now);
  void clear();
};

// A row of the table.
struct TeamRow {
  std::string name, place;
  int health = 0, armour = 0;
  int armour_class = 0;
  std::string weapons, powers;
  int ammo = -1;
  bool me = false, dead = false;
};

// What the rows are made with: the game's reader of its item bits (null: none, a line without
// our fields shows no weapons), the place a point is in ("" when the map names none), and how
// long a line stays believed (`fresh_s`; 0: for ever).
struct TeamRead {
  TeamGear (*gear)(uint32_t items) = nullptr;
  std::string (*place_of)(void* ctx, const Vec3f& at) = nullptr;
  void* ctx = nullptr;
  double fresh_s = 0;
  bool show_me = true;  // the viewer's own row too
};

// The book's rows for the roster's viewer at `now`: every slot with a name and a line still
// fresh, less those on another team where the roster knows the viewer's team (teams play and the
// viewer has one); sorted by name then slot.
void team_rows(const TeamBook& book, const Roster& roster, const TeamRead& read, double now,
               std::vector<TeamRow>& out);

// How the table is drawn. Sizes are the strip's art px.
struct TeamLook {
  float text_size = 8;
  int name_width = 8, place_width = 6;  // characters at most; a longer word is cut
  int low_health = 25;                  // at or under: the alarm colour
  ui::Color name{1, 1, 1, 1}, own = ui::hex(0xffd36a);
  ui::Color place = ui::hex(0xb8c4cc), health{1, 1, 1, 1}, low = ui::hex(0xff5a4e);
  std::array<ui::Color, 4> armour{ui::hex(0x808080), ui::hex(0x58d05c), ui::hex(0xf2d24a),
                                  ui::hex(0xf0584a)};  // by class: none, light, medium, heavy
  ui::Color weapons = ui::hex(0x7fd6ff), ammo{1, 1, 1, 1}, powers = ui::hex(0x6aa0ff);
  ui::Color dead = ui::hex(0x8a8a8a);
  ui::Color backing{0, 0, 0, 0};  // a plate behind every cell; clear: none
};

// The rows as a strip's cells, a line a row (its first cell `breaks`), every column padded to its
// widest entry in `face`: written to `out` after it is cleared.
void team_cells(std::span<const TeamRow> rows, const hud::Face& face, const TeamLook& look,
                std::vector<hud::Cell>& out);

}  // namespace ge::shooter
