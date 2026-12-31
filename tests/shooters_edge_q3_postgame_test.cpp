// Tests: Quake III Arena's screen after a single-player arena (games/shooters_edge/games/q3/menu/
// q3_postgame.cpp): the report's words read back as the joined window writes them, the place,
// the awards and their count over arenas, the best place kept, the ladder's numbers, the tier won
// and the level NEXT plays, and the screen's steps: the stand, the awards one by one, the buttons.
//
// ge:summary Tests: Quake III Arena's screen after a single-player arena: report, awards, ladder
// ge:keywords test q3 single-player postgame report awards ladder tier next-level g_spscores
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_postgame_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/menu/q3_postgame.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"

namespace {

namespace mn = shooters_edge::menu;

// A report of three players, the person (client 2) second, as the rules would word one.
std::string three_players(int accuracy, int frags, int perfect) {
  return "postgame 3 2 " + std::to_string(accuracy) + " 2 0 1 " + std::to_string(frags) + " " +
         std::to_string(perfect) + " 5 0 14 2 1 9 0 2 3";
}

mn::Q3Report read_back(const std::string& report) {
  const std::vector<std::string> names = {"Ann", "Bo", "^1Cy;\"x", "Di", "Ed", "Fi"};
  const std::string line = shooters_edge::net::q3_report_line(report, "lvl7", [&names](int client) {
    return client >= 0 && size_t(client) < names.size() ? names[size_t(client)] : "";
  });
  CHECK(line.starts_with("menu_own postgame "));
  mn::Q3Report r;
  CHECK(mn::q3_report_read(line.substr(std::string("menu_own ").size()), r));
  return r;
}

TEST(the_report_reads_back_with_its_map_and_names) {
  const mn::Q3Report r = read_back(three_players(40, 7, 0));
  CHECK(r.you == 2 && r.map == "lvl7" && r.placings.size() == 3);
  CHECK(r.placings[0].client == 5 && r.placings[0].score == 14 && r.placings[0].name == "Fi");
  CHECK(r.placings[1].client == 2 && r.placings[1].name == "Cyx");  // colours, ; and " dropped
  CHECK(r.counts[0] == 40 && r.counts[1] == 2 && r.counts[3] == 1 && r.counts[4] == 7);
  CHECK(r.place() == 2);
  mn::Q3Report other;
  CHECK(!mn::q3_report_read("say hello", other));
  CHECK(!mn::q3_report_read("postgame 3 2 1 1 1 1 1 1 5 0 14", other));  // placings cut short
}

TEST(a_tied_rank_places_as_its_rank_and_absent_is_last) {
  mn::Q3Report r;
  r.you = 4;
  r.placings.resize(2);
  r.placings[0].client = 1;
  r.placings[1].client = 4;
  r.placings[1].rank = mn::kQ3TiedRank;
  CHECK(r.place() == 1);
  r.you = 9;
  CHECK(r.place() == 8);
}

TEST(the_awards_shown_and_counted_over_arenas) {
  std::string tally;
  std::vector<mn::Q3Award> a = mn::q3_report_awards(read_back(three_players(50, 60, 1)), tally);
  // Accuracy at half the shots, two impressive, one gauntlet, no frags medal yet, perfect.
  CHECK(a.size() == 4);
  CHECK(a[0].medal == mn::Q3Medal::accuracy && a[0].amount == 50);
  CHECK(a[1].medal == mn::Q3Medal::impressive && a[1].amount == 2);
  CHECK(a[2].medal == mn::Q3Medal::gauntlet && a[3].medal == mn::Q3Medal::perfect);
  // A second arena carries the frags past a hundred: the medal says so.
  a = mn::q3_report_awards(read_back(three_players(49, 45, 0)), tally);
  CHECK(a.size() == 3 && a[2].medal == mn::Q3Medal::frags && a[2].amount == 100);
  mn::Q3Report r;
  CHECK(mn::q3_report_read("postgame 1 0 0 0 0 0 0 0 0 0 0 \"m\" \"Me\"",
                           r));  // a quiet match earns nothing
  std::string kept = tally;
  CHECK(mn::q3_report_awards(r, tally).empty() && tally == kept);
}

TEST(the_best_place_is_kept_and_read_over_every_skill) {
  std::string at3;
  CHECK(mn::q3_keep_place(at3, 6, 3));
  CHECK(!mn::q3_keep_place(at3, 6, 4));  // worse: kept as it was
  CHECK(mn::q3_keep_place(at3, 6, 1));
  CHECK(!mn::q3_keep_place(at3, 6, 9) && !mn::q3_keep_place(at3, -1, 1));
  std::vector<std::string> skills(5);
  skills[2] = at3;
  CHECK(mn::q3_keep_place(skills[0], 6, 2));
  CHECK(mn::q3_best_place(skills, 6) == 1 && mn::q3_best_place(skills, 5) == 0);
}

// Nine single-player arenas (one past two whole tiers), the training, the final and one that is
// not for single player.
mn::Q3Arena arena(std::string map, std::string made_for, std::string kind = "") {
  mn::Q3Arena a;
  a.map = std::move(map);
  a.made_for = std::move(made_for);
  a.special = !kind.empty();
  a.kind = std::move(kind);
  return a;
}

std::vector<mn::Q3Arena> arenas() {
  std::vector<mn::Q3Arena> out;
  out.push_back(arena("train", "single", "training"));
  for (int n = 0; n < 9; n++) out.push_back(arena("a" + std::to_string(n), "single"));
  out.push_back(arena("duel", "tourney"));
  out.push_back(arena("last", "single", "final"));
  return out;
}

TEST(the_ladder_numbers_whole_tiers_then_the_training_and_the_final) {
  const std::vector<mn::Q3Arena> list = arenas();
  const mn::Q3Ladder l = mn::q3_ladder(list);
  CHECK(l.tiers == 2 && l.levels.size() == 10);
  CHECK(l.level_of("a0") == 0 && l.level_of("a7") == 7 && l.level_of("a8") == -1);
  CHECK(l.training == 8 && l.final == 9 && l.level_of("duel") == -1);
}

TEST(a_tier_is_won_once_each_of_its_levels_is_and_next_stays_within_reach) {
  const std::vector<mn::Q3Arena> list = arenas();
  const mn::Q3Ladder l = mn::q3_ladder(list);
  std::vector<std::string> skills(5);
  CHECK(mn::q3_tier_won(l, l.training, skills) == 0);
  CHECK(mn::q3_tier_won(l, l.final, skills) == 3);
  for (int n = 0; n < 3; n++) mn::q3_keep_place(skills[1], n, 1);
  CHECK(mn::q3_tier_won(l, 2, skills) == -1);  // the fourth not yet won
  mn::q3_keep_place(skills[4], 3, 1);
  CHECK(mn::q3_tier_won(l, 3, skills) == 1);
  // Next after the training's win is the first level; after level 3, level 4.
  CHECK(mn::q3_next_level(l, l.training, 0, skills) == 0);
  CHECK(mn::q3_next_level(l, 3, 1, skills) == 4);
  // Level 1 played again: next is 2, still in the tier reached.
  CHECK(mn::q3_next_level(l, 1, -1, skills) == 2);
  // A level of a tier past the one reached sends NEXT back to the furthest level not won.
  std::vector<std::string> fresh(5);
  mn::q3_keep_place(fresh[0], l.training, 1);
  CHECK(mn::q3_next_level(l, 3, -1, fresh) == 0);
}

// DIFFICULTY's FIGHT starts the level CHOOSE LEVEL kept in `ui_spSelection`.
TEST(the_selection_names_the_training_a_tiers_arena_or_the_final) {
  const std::vector<mn::Q3Arena> list = arenas();
  const mn::Q3Ladder l = mn::q3_ladder(list);
  CHECK(mn::q3_selected_level(l, "-4") == l.training);
  CHECK(mn::q3_selected_level(l, "0") == 0 && mn::q3_selected_level(l, "6") == 6);
  CHECK(mn::q3_selected_level(l, "8") == l.final);
  CHECK(mn::q3_selected_level(l, "12") == -1 && mn::q3_selected_level(l, "") == -1);
}

// The level select opens on the first level not won; the tiers past its tier are shut.
TEST(the_current_level_is_the_first_not_won_and_its_tier_the_last_open) {
  const std::vector<mn::Q3Arena> list = arenas();
  const mn::Q3Ladder l = mn::q3_ladder(list);
  std::vector<std::string> skills(5);
  CHECK(mn::q3_current_level(l, skills) == l.training);
  CHECK(mn::q3_tier_of(l, l.training) == -1 && mn::q3_tier_of(l, l.final) == 2);
  mn::q3_keep_place(skills[0], l.training, 1);
  mn::q3_keep_place(skills[2], 0, 2);  // second is not a win
  CHECK(mn::q3_current_level(l, skills) == 0);
  for (int n = 0; n < 5; n++) mn::q3_keep_place(skills[3], n, 1);
  CHECK(mn::q3_current_level(l, skills) == 5 && mn::q3_tier_of(l, 5) == 1);
  for (int n = 5; n < 8; n++) mn::q3_keep_place(skills[3], n, 1);
  CHECK(mn::q3_current_level(l, skills) == l.final);
}

// newgame forgets the record; iamacheater wins every level at the first skill and sees every
// film; iamamonkey puts a hundred on every medal.
TEST(the_ladders_commands_change_the_record) {
  mn::Q3Record r;
  CHECK(!mn::q3_ladder_command("postgame", r, 10));
  CHECK(mn::q3_ladder_command("iamacheater", r, 3));
  for (int n = 0; n < 3; n++) CHECK(mn::q3_best_place(r.scores, n) == 1);
  CHECK(mn::q3_best_place(r.scores, 3) == 0);
  CHECK(r.videos.find("\\tier8\\1") != std::string::npos);
  CHECK(mn::q3_ladder_command("iamamonkey", r, 3));
  CHECK(r.awards.find("\\a0\\100") != std::string::npos &&
        r.awards.find("\\a5\\100") != std::string::npos);
  CHECK(mn::q3_ladder_command("newgame", r, 3));
  CHECK(r.scores[0].empty() && r.awards.empty() && r.videos.empty());
}

shooters_edge::menu::OwnLookFrame frame() { return {.width = 640, .height = 480}; }

TEST(the_screen_shows_the_stand_then_each_award_then_the_buttons) {
  std::string tally;
  mn::Q3Report r = read_back(three_players(80, 3, 0));
  std::vector<mn::Q3Award> awards = mn::q3_report_awards(r, tally);
  CHECK(awards.size() == 3);
  mn::Q3PostgameScreen s = mn::q3_postgame_open(std::move(r), std::move(awards));
  s.next_line = "map a5";
  CHECK(s.focus == mn::Q3PostgameButton::replay);  // not won: REPLAY has the focus
  CHECK(s.music == "music music/loss.wav");        // and the loss's tune
  mn::Q3Report first;
  first.you = 4;
  first.placings = {{.client = 4, .rank = 0, .score = 20, .name = "Ed"}};
  CHECK(mn::q3_postgame_open(first, {}).music == "music music/win.wav");  // a win's tune
  const ge::ui::MenuInput none, enter{.accept = true};
  CHECK(mn::q3_postgame_step(s, enter, 0.5, frame()) && s.phase == 1);  // too soon for keys
  CHECK(mn::q3_postgame_step(s, none, 0.6, frame()) && s.sounds.size() == 1);
  CHECK(s.sounds[0] == "player/announce/Fi_wins.wav");
  for (int k = 0; k < 40; k++) mn::q3_postgame_step(s, none, 0.1, frame());  // 5.1 s in
  CHECK(s.phase == 2 && s.sounds.size() == 2);  // the first award heard
  for (int k = 0; k < 65; k++) mn::q3_postgame_step(s, none, 0.1, frame());
  CHECK(s.phase == 3 && s.sounds.size() == 4);  // three awards, 6 s at least
  CHECK(mn::q3_postgame_step(s, ge::ui::MenuInput{.right = true}, 0.1, frame()));
  CHECK(s.focus == mn::Q3PostgameButton::next);
  CHECK(!mn::q3_postgame_step(s, enter, 0.1, frame()));
  CHECK(s.lines.size() == 1 && s.lines[0] == "map a5");
}

TEST(a_key_cuts_the_stand_short_and_menu_leaves_for_the_levels) {
  mn::Q3PostgameScreen s = mn::q3_postgame_open(read_back(three_players(0, 0, 0)), {});
  const ge::ui::MenuInput key{.back = true}, enter{.accept = true};
  mn::q3_postgame_step(s, key, 2.0, frame());
  CHECK(s.phase == 2 && s.lines.size() == 1 && s.lines[0] == "abort_podium");
  mn::q3_postgame_step(s, key, 0.1, frame());  // within a quarter second: nothing
  CHECK(s.phase == 2);
  mn::q3_postgame_step(s, key, 0.3, frame());
  CHECK(s.phase == 3);
  s.focus = mn::Q3PostgameButton::menu;
  mn::q3_postgame_step(s, key, 0.3, frame());  // ESCAPE on the buttons does nothing
  CHECK(!s.closed);
  CHECK(!mn::q3_postgame_step(s, enter, 0.1, frame()));
  CHECK(s.lines.size() == 3 && s.lines[1] == "disconnect" && s.lines[2] == "menu_singleplayer");
}

// A win that closes a tier plays its film once, then the levels on the tier after; the final's
// win plays the closing film.
TEST(a_tier_won_plays_its_film_once_in_place_of_the_buttons) {
  const std::vector<mn::Q3Arena> list = arenas();
  const mn::Q3Ladder l = mn::q3_ladder(list);
  std::string videos;
  CHECK(mn::q3_tier_film(l, -1, videos).empty() && videos.empty());
  const std::vector<std::string> after_training = mn::q3_tier_film(l, 0, videos);
  CHECK(after_training == std::vector<std::string>({"disconnect", "set ui_spSelection 0",
                                                    "levelselect", "cinematic tier1.roq"}));
  CHECK(mn::q3_tier_film(l, 0, videos).empty());  // seen
  CHECK(mn::q3_tier_film(l, 2, videos).back() == "cinematic tier3.roq");
  CHECK(mn::q3_tier_film(l, 2, videos).empty());
  CHECK(mn::q3_tier_film(l, 3, videos) ==
        std::vector<std::string>({"disconnect", "cinematic end.roq"}));  // the final: tier 3

  mn::Q3PostgameScreen s = mn::q3_postgame_open(read_back(three_players(0, 0, 0)), {});
  s.film_lines = {"disconnect", "cinematic tier2.roq"};
  const ge::ui::MenuInput key{.back = true};
  mn::q3_postgame_step(s, key, 2.0, frame());  // the stand cut short
  mn::q3_postgame_step(s, key, 0.3, frame());  // the awards too
  CHECK(!mn::q3_postgame_step(s, {}, 0.1, frame()) && s.closed);
  CHECK(s.lines.size() == 3 && s.lines[1] == "disconnect" && s.lines[2] == "cinematic tier2.roq");
}

TEST(a_pointer_on_a_button_takes_the_focus_and_a_click_presses_it) {
  mn::Q3PostgameScreen s = mn::q3_postgame_open(read_back(three_players(0, 0, 0)), {});
  s.replay_line = "again";
  s.phase = 3;
  s.clock = 10;
  ge::ui::MenuInput over{.pointer_moved = true, .pointer_x = 20, .pointer_y = 440};
  CHECK(mn::q3_postgame_step(s, over, 0.1, frame()) && s.focus == mn::Q3PostgameButton::menu);
  over.pointer_x = 320;
  over.click = true;
  CHECK(!mn::q3_postgame_step(s, over, 0.1, frame()));
  CHECK(s.lines.size() == 1 && s.lines[0] == "again");
}

TEST(the_screen_draws_nothing_without_the_look_and_its_names_with_it) {
  mn::Q3PostgameScreen s = mn::q3_postgame_open(read_back(three_players(0, 0, 0)), {});
  mn::Q3PostgameArt none;
  ge::ui::DrawList dl;
  dl.begin(640, 480);
  mn::q3_postgame_draw(s, none, dl, frame());
  CHECK(dl.size() == 0);
  const auto fixture = mn::q3_look_fixture();
  const mn::Q3PostgameArt art = mn::q3_postgame_art(
      [&fixture](std::string_view path, std::vector<uint8_t>&) -> std::span<const uint8_t> {
        const auto at = fixture.find(path);
        return at != fixture.end() ? std::span<const uint8_t>(at->second)
                                   : std::span<const uint8_t>();
      });
  CHECK(art.look != nullptr);
  mn::q3_postgame_draw(s, art, dl, frame());
  CHECK(dl.size() > 0);
}

}  // namespace
