// engine/replay/library_groups.hpp: which recordings are one match, and which matches a series.
//
// ge:summary Test: recordings of one match grouped as copies, matches in a row as a series
// ge:keywords test demo recordings copies duplicates series map-score
// ge:skill testing replay
#include "replay/library_groups.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "replay/library_rows.hpp"

namespace {

using namespace ge::replay;

RecordedPlayer player(std::string name, int32_t score, std::string team = "") {
  RecordedPlayer p;
  p.name = std::move(name);
  p.team = std::move(team);
  p.score = score;
  return p;
}

// Ten minutes long, begun `minute` minutes into some evening.
RecordingFacts duel(const std::string& map, int64_t minute, int32_t a, int32_t b) {
  RecordingFacts f;
  f.map = map;
  f.mode = "duel";
  f.path = map + std::to_string(minute);
  f.start_s = 1'000'000'000 + minute * 60;
  f.duration_ms = 600'000;
  f.bytes = 100;
  f.players = {player("Anna", a), player("Bo", b)};
  return f;
}

std::shared_ptr<const RecordingRows> shelf(std::vector<RecordingFacts> all) {
  std::vector<RecordingRef> refs;
  refs.reserve(all.size());
  for (RecordingFacts& f : all) refs.push_back(make_recording(std::move(f), {}, 0));
  return make_rows(std::move(refs), 1);
}

using Rows = std::vector<uint32_t>;

TEST(one_match_recorded_more_than_once_is_copies) {
  std::vector<RecordingFacts> all = {duel("keep", 0, 30, 12), duel("keep", 1, 30, 12),
                                     duel("keep", 2, 30, 12), duel("keep", 2, 30, 13)};
  all[0].recorder = "Anna";
  all[0].bytes = 900;
  all[3].start_s = 0;  // another score, and no word of when
  all[2].bytes = 200;
  std::swap(all[1].players[0], all[1].players[1]);
  all[1].players[0].name = "BO";
  all[1].players.push_back(player("Carl", 0));
  all[1].players[2].spectator = true;
  const auto rows = shelf(std::move(all));
  CHECK(rows->groups.copies_of[3] == -1);
  CHECK(rows->groups.copies_of[0] == rows->groups.copies_of[1]);
  const RecordingGroup& g = rows->groups.all[static_cast<size_t>(rows->groups.copies_of[0])];
  CHECK(g.kind == GroupKind::copies);
  CHECK((g.rows == Rows{2, 1, 0}));  // the larger first, one player's own view last
}

TEST(the_same_scores_another_day_are_another_match) {
  std::vector<RecordingFacts> all = {duel("keep", 0, 30, 12), duel("keep", 11, 30, 12)};
  CHECK(shelf(all)->groups.copies_of[0] == -1);
  all[1].start_s = 0;  // it does not say
  CHECK(shelf(all)->groups.copies_of[0] == 0);
}

TEST(a_recording_that_says_no_scores_is_nobodys_copy) {
  std::vector<RecordingFacts> all = {duel("keep", 0, kNoFigure, kNoFigure),
                                     duel("keep", 0, kNoFigure, kNoFigure)};
  all[1].start_s = 0;
  CHECK(shelf(std::move(all))->groups.copies_of[0] == -1);
}

TEST(matches_in_a_row_are_a_series) {
  // The third is recorded twice; an hour lies before the last.
  std::vector<RecordingFacts> all = {duel("halls", 75, 5, 9), duel("keep", 0, 30, 12),
                                     duel("yard", 20, 4, 9), duel("yard", 21, 4, 9),
                                     duel("keep", 150, 1, 2)};
  std::swap(all[0].players[0], all[0].players[1]);
  const auto rows = shelf(std::move(all));
  const RecordingGroups& groups = rows->groups;
  const RecordingGroup& g = groups.all[static_cast<size_t>(groups.series_of[1])];
  CHECK(g.kind == GroupKind::series);
  CHECK((g.rows == Rows{1, 2, 0}));
  CHECK(g.sides[0] == "Anna" && g.sides[1] == "Bo");
  CHECK(g.won[0] == 1);
  CHECK(g.won[1] == 2);
  CHECK(groups.series_of[3] == groups.series_of[2]);  // the copy too
  CHECK(groups.series_of[4] == -1);
}

TEST(teams_of_one_name_are_no_series_without_a_player_in_common) {
  const auto teams = [](int64_t minute, const std::string& who) {
    RecordingFacts f = duel("keep", minute, 0, 0);
    f.teamplay = true;
    f.teams = {{"red", 100}, {"blue", 90}};
    f.players = {player(who + "1", 60, "red"), player(who + "2", 40, "red"),
                 player(who + "3", 90, "blue")};
    return f;
  };
  const auto rows = shelf({teams(0, "a"), teams(15, "a"), teams(30, "b")});
  CHECK(rows->groups.series_of[0] == rows->groups.series_of[1]);
  CHECK(rows->groups.series_of[0] >= 0);
  CHECK(rows->groups.series_of[2] == -1);
  CHECK(rows->groups.all[0].won[0] + rows->groups.all[0].won[1] == 2);
}

// One player's own recording of the evening's first match, begun `late` minutes into it.
RecordingFacts seen_by(const std::string& who, int64_t late, int32_t a, int32_t b) {
  RecordingFacts f = duel("keep", late, a, b);
  f.path += who;
  f.recorder = who;
  f.duration_ms -= late * 60'000;
  return f;
}

TEST(a_recording_begun_late_is_of_the_same_match) {
  const auto rows =
      shelf({duel("keep", 0, 30, 12), seen_by("Bo", 2, 22, 11), duel("yard", 0, 3, 1)});
  CHECK((rows->groups.all.size() == 1 && rows->groups.all[0].rows == Rows{0, 1}));
  // Two that do not lie over one another, both within the whole one.
  RecordingFacts begins = seen_by("Anna", 0, 9, 9), ends = seen_by("Bo", 6, 21, 3);
  begins.duration_ms = 300'000;
  CHECK((shelf({begins, ends, duel("keep", 0, 30, 12)})->groups.all[0].rows == Rows{2, 0, 1}));
  CHECK(shelf({begins, ends})->groups.copies_of[0] == -1);
}

TEST(the_same_people_s_next_match_is_another) {
  CHECK(shelf({duel("keep", 0, 30, 12), duel("keep", 10, 9, 14)})->groups.copies_of[0] == -1);
  CHECK(shelf({duel("keep", 0, 30, 12), duel("keep", 60, 9, 14)})->groups.copies_of[0] == -1);
  // Somebody who recorded both in one go joins no two of another's.
  RecordingFacts long_one = seen_by("Bo", 0, 7, 7), first = seen_by("Anna", 0, 30, 12),
                 next = first;
  long_one.duration_ms = 1'200'000;
  next.path += "2";
  next.start_s += 600;
  next.players[0].score = 5;
  const auto rows = shelf({long_one, first, next});
  CHECK(rows->groups.copies_of[1] == 0 && rows->groups.copies_of[2] == -1);
}

TEST(names_or_a_time_alone_join_nothing) {
  RecordingFacts other = seen_by("Bo", 2, 22, 11);
  other.players[0].name = "Carl";  // a duel needs both
  CHECK(shelf({duel("keep", 0, 30, 12), other})->groups.all.empty());
  RecordingFacts untold = seen_by("Bo", 2, 22, 11);
  untold.written_s = std::exchange(untold.start_s, 0);
  CHECK(shelf({duel("keep", 0, 30, 12), untold})->groups.all.empty());
}

TEST(of_many_players_one_may_have_come_late) {
  RecordingFacts whole = duel("keep", 0, 30, 12), late = seen_by("Bo", 2, 22, 11);
  whole.players.push_back(player("Carl", 4));
  whole.players.push_back(player("Dora", 4));
  late.players.push_back(player("Carl", 3));
  late.players.push_back(player("Eve", 3));
  late.players[3].spectator = true;
  CHECK(shelf({whole, late})->groups.all.size() == 1);
  whole.players[2].name = "Finn";
  late.players[3].spectator = false;  // two of four
  CHECK(shelf({whole, late})->groups.all.empty());
}

TEST(a_file_s_own_time_makes_no_series) {
  std::vector<RecordingFacts> all = {duel("keep", 0, 30, 12), duel("yard", 15, 30, 12)};
  for (RecordingFacts& f : all) f.written_s = std::exchange(f.start_s, 0);
  CHECK(shelf(std::move(all))->groups.all.empty());
}

}  // namespace
