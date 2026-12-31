// WHERE A WEAPON'S SHOT ENDED, TOLD BY NAME: a game's weapon fired by another game's rules
// (classic remix's `cr_items`) tells each hit as a named effect at its point, facing off the face
// it struck, with what it met and which weapon it was. So the weapon's own game draws it, the same
// as at home, and no window works out afterwards whose shot a hole in a wall must have been.
//
//   q3_wall2   q3_flesh3   q3_spark8   q3_burst5
//
// is `<game>_<end><weapon>`: `wall` a round's hit on a wall, `flesh` a hit on a body, `spark` a
// missile's end without a blast, `burst` a missile's blast; the weapon by its own game's number.
//
// - **told_name**: the name of an end, for a game whose rows give their weapons' numbers at run
// time.
// - **told_shot**: a name taken apart; its end `none` for any other name, or a game not listed.
// - A viewer that knows no such names (another program's client, a recording for one) is sent the
//   played game's own effect for that end instead: `messages.hpp`'s `qw_temp_entity` for
//   QuakeWorld, `games/q2/defs/q2_told_shot.hpp` for Quake II.
//
// ge:summary A remixed weapon's hit as a named effect: what it met and which weapon, by its name
// ge:keywords told_shot told-shot shot-end cr_items remix hit wall flesh spark burst named-effect
// ge:skill classic
// ge:test tests/shooters_edge_told_shot_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::classic {

enum class ShotEnd : uint8_t { none, wall, flesh, spark, burst };

struct ToldShot {
  ShotEnd end = ShotEnd::none;
  int32_t weapon = 0;     // by its own game's number, from 1
  std::string_view game;  // whose weapon, by its module's id ("q3")
};

// How a name spells `end`; empty for `none`.
constexpr std::string_view told_word(ShotEnd end) {
  switch (end) {
    case ShotEnd::wall:
      return "wall";
    case ShotEnd::flesh:
      return "flesh";
    case ShotEnd::spark:
      return "spark";
    case ShotEnd::burst:
      return "burst";
    case ShotEnd::none:
      break;
  }
  return {};
}

// The name that tells `end` of weapon `weapon` of `game`; empty for a weapon that has no number.
inline std::string told_name(std::string_view game, ShotEnd end, int32_t weapon) {
  if (weapon <= 0 || end == ShotEnd::none) return {};
  return std::string(game) + "_" + std::string(told_word(end)) + std::to_string(weapon);
}

constexpr ToldShot told_shot(std::string_view name) {
  const size_t cut = name.find('_');
  if (cut == 0 || cut == std::string_view::npos) return {};
  const std::string_view rest = name.substr(cut + 1);
  std::string_view game;  // the listed one, which outlives `name`
  for (const std::string_view id : {std::string_view("q1"), std::string_view("q2"),
                                    std::string_view("q3"), std::string_view("rtcw")})
    if (name.substr(0, cut) == id) game = id;
  if (game.empty()) return {};
  for (const ShotEnd end : {ShotEnd::wall, ShotEnd::flesh, ShotEnd::spark, ShotEnd::burst}) {
    const std::string_view word = told_word(end);
    if (!rest.starts_with(word)) continue;
    const std::string_view digits = rest.substr(word.size());
    if (digits.empty() || digits.size() > 2) return {};
    int32_t weapon = 0;
    for (const char c : digits) {
      if (c < '0' || c > '9') return {};
      weapon = weapon * 10 + (c - '0');
    }
    if (weapon == 0) return {};
    return {end, weapon, game};
  }
  return {};
}

}  // namespace ge::classic
