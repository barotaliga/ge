// SHORT NAMES: a player's name as a HUD shows it, with the clan's tag cut from its front, so a
// narrow column tells "[sa]razor" and "[sa]bps" apart as "razor" and "bps" and not as two cut
// "[sa]raz". Two rules, either or both:
//
// - **The list** (`prefixes`): tags the player wrote, white space between them. A name that
//   starts with one loses it (the longest that fits, read without regard to case and to the
//   classic font's gold letters), and the spaces after it.
// - **The team's own tag** (`team_tags`): where two players of one team share a front that ends
//   in a mark (anything but a letter or a figure: `]`, `.`, `|`, a space), that front is the
//   team's tag and both lose it; a teammate who does not wear it keeps his name. A front that
//   ends inside a word is no tag ("razor" and "raven" keep their names).
//
// A cut never leaves a name empty: a player named as his tag alone keeps it. The names are any
// game's: bytes above 127 and the font's own marks are read as the letters they draw, and a
// name's colour marks (a caret and the character after it) are left out of the name shown, which
// the HUD draws in its side's colour.
//
// ge:summary Short names: a clan tag cut from the front of names, by a list or by a team's own
// ge:keywords short-names short_name clan-tag prefix prefixes team-tag hud-names names
// ge:keywords hud_names_short hud_names_prefixes tracker teaminfo
// ge:skill classic ui
// ge:test tests/classic_short_names_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

namespace ge::classic {

struct ShortNames {
  std::string_view prefixes;  // the player's list of tags
  bool team_tags = false;     // and each team's own
};

// `name` less the longest of `prefixes` it starts with (the whole name when none, or when
// nothing would be left).
std::string_view short_name(std::string_view name, std::string_view prefixes);

// Every slot's shown name into `out` (as long as `names`; `teams` may be shorter: no team), its
// colour marks left out. An empty slot stays empty.
void short_names(std::span<const std::string> names, std::span<const std::string> teams,
                 const ShortNames& how, std::span<std::string> out);

}  // namespace ge::classic
