// THE FRAG FEED: the last few deaths as short lines, the killer's name, the weapon's picture and
// the victim's name ("ANNA [rocket launcher] BO"), in place of the sentence the server printed.
// Any shooter's HUD shows one: the game pushes a death when it learns of it (a line read by its
// `ObituaryBook`, obituaries.hpp, or an event of its own protocol) and each frame turns the feed
// into the cells of a HUD strip (engine/hud/pictures.hpp), which the HUD's layout places, scales
// and fades by the player's settings like any other element.
//
// A LINE holds for `hold_s` and fades over `fade_s`; the feed keeps `capacity` lines, the oldest
// let go. Time is the caller's clock, so a recording's feed draws the same frames.
//
// WHO IS WHO: each name is drawn in the colour of its side to the viewer (`FragSide`): the
// viewer and the viewer's team in one colour, everyone else in another, a name the roster does
// not know plain. A death by oneself or by the level is the victim's name and its cause; a team
// kill carries its own mark.
//
// THE WEAPON is a picture when the game has one for the death's weapon word (`FragLook::icons`),
// else the word itself in capitals.
//
// ge:summary The frag feed: deaths as killer, weapon picture and victim, cut into HUD strip cells
// ge:keywords frag-feed kill-feed tracker frag_feed frag_cells frag_side roster side_of
// ge:keywords obituary killer victim weapon-icon hud strip cells hold fade teamkill suicide
// ge:skill shooter ui
// ge:test tests/shooter_frag_feed_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hud/face.hpp"
#include "hud/pictures.hpp"
#include "shooter/obituaries.hpp"
#include "ui/image.hpp"
#include "ui/paint.hpp"

namespace ge::shooter {

// Whose a name is, to whoever looks at the HUD.
enum class FragSide : uint8_t { unknown, mine, theirs };

// The players as the HUD's viewer knows them: each slot's name and team as printed ("" an empty
// slot or no team), the viewer's own slot (-1: none, a free spectator), and whether teams play.
struct Roster {
  std::span<const std::string> names, teams;
  int me = -1;
  bool teamplay = false;
};
// The side `name` is on: `mine` for the viewer and, in a team game, the viewer's team.
FragSide side_of(const Roster& r, std::string_view name);

struct FragLine {
  Obituary what;
  FragSide killer_side = FragSide::unknown, victim_side = FragSide::unknown;
  double born = 0;  // s, the caller's clock
};

class FragFeed {
 public:
  explicit FragFeed(size_t capacity = 4, double hold_s = 4, double fade_s = 0.8);

  void push(Obituary what, FragSide killer, FragSide victim, double t);
  void push(Obituary what, const Roster& r, double t);  // the sides off the roster
  void expire(double t);                                // forgets every line faded out by `t`
  void clear() { lines_.clear(); }
  // A player's setting changed: at most `capacity` lines, each held `hold_s` (negative: never
  // fades).
  void configure(size_t capacity, double hold_s);

  double strength(double born, double t) const;                  // 0..1
  const std::vector<FragLine>& lines() const { return lines_; }  // oldest first

 private:
  size_t capacity_;
  double hold_s_, fade_s_;
  std::vector<FragLine> lines_;
};

// A weapon word's picture.
struct FragIcon {
  std::string_view weapon;
  const ui::Image* image = nullptr;
};

// How the lines are drawn. Sizes are the strip's art px.
struct FragLook {
  float text_size = 8;
  std::span<const FragIcon> icons;
  ui::Color mine = ui::hex(0x5fe07a), theirs = ui::hex(0xff6a5c), plain{1, 1, 1, 1};
  ui::Color cause = ui::hex(0xd8d8d8);     // a weapon's or a cause's word
  ui::Color teamkill = ui::hex(0xffd36a);  // a team kill's mark
  ui::Color backing{0, 0, 0, 0};           // a plate behind every cell; clear: none
  bool newest_first = false;               // the newest line on top
  // A name as the caller shows it (a short one); null: as the line has it.
  std::string_view (*shown)(const void* ctx, std::string_view name) = nullptr;
  const void* ctx = nullptr;
};

// The feed's lines at `t` as a strip's cells, a line each (its first cell `breaks`), measured in
// `face`: appended to `out` after it is cleared. Empty when no line shows.
void frag_cells(const FragFeed& feed, double t, const hud::Face& face, const FragLook& look,
                std::vector<hud::Cell>& out);

}  // namespace ge::shooter
