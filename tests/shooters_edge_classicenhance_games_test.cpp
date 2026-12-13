// Every classic-enhance switch against every classic game (games/shooters_edge/classic/
// enhance_games.hpp): every switch of the catalog has its row and no row names a switch the
// catalog lacks; a row spells one known letter a game; a cell that is not "works" says why in its
// note, under its game's name.
//
// ge:summary Tests the table of every classic-enhance switch against every classic game
// ge:keywords test classicenhance switches matrix every-game m107 game-reach
// ge:skill classicenhance testing
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/enhance_games.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"

namespace gc = ge::classic;

TEST(every_switch_has_one_row_and_every_row_a_switch) {
  std::set<std::string_view> rows;
  for (const gc::GameReach& r : gc::game_reach()) {
    CHECK_MSG(rows.insert(r.id).second, std::string(r.id) + " has two rows");
    CHECK_MSG(gc::find_switch(r.id) != nullptr,
              std::string(r.id) + " is no switch of enhance_switches.cpp's kSwitches");
  }
  for (const gc::SwitchSpec& s : gc::switches())
    CHECK_MSG(gc::find_reach(s.id) != nullptr,
              std::string(s.id) + " has no row in enhance_games.cpp: add one, a letter a game");
}

TEST(a_cell_is_a_known_letter_and_a_gap_says_why_under_its_game) {
  for (const gc::GameReach& r : gc::game_reach()) {
    CHECK_MSG(r.reach.size() == gc::kReachGameCount,
              std::string(r.id) + " spells " + std::string(r.reach) + ", not one letter a game");
    for (size_t k = 0; k < r.reach.size() && k < gc::kReachGameCount; ++k) {
      const char c = r.reach[k];
      CHECK_MSG(std::string_view("WPMNU").find(c) != std::string_view::npos,
                std::string(r.id) + ": '" + c + "' is not W, P, M, N or U");
      const std::string game = std::string(gc::kReachGames[k]) + ":";
      std::string why(r.id);
      why.append(": its ").append(game).append(" cell is ").append(1, c);
      why.append(" but the note does not say why under ").append(game);
      if (c != 'W') CHECK_MSG(r.note.find(game) != std::string_view::npos, why);
    }
  }
}

TEST(a_games_letter_is_read_by_its_id) {
  const gc::GameReach* rebake = gc::find_reach("r_rebake");
  CHECK(rebake != nullptr);
  if (rebake == nullptr) return;
  CHECK(gc::reach_of(*rebake, "q3") == rebake->reach[3]);
  CHECK(gc::reach_of(*rebake, "doom") == '?');
}
