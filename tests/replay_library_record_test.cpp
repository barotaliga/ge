// engine/replay/library_record.hpp: a player's own matches, how they went and their sums.
//
// ge:summary Test: a player's own recordings: won, lost, drawn, by map and opponent, and searched
// ge:keywords test demo recordings my-matches won lost drawn record
// ge:skill testing replay
#include "replay/library_record.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "replay/library_search.hpp"

namespace {

using namespace ge::replay;

RecordedPlayer player(std::string name, int32_t score, std::string team = "") {
  RecordedPlayer p;
  p.name = std::move(name);
  p.team = std::move(team);
  p.score = score;
  p.deaths = 10;
  return p;
}

RecordingFacts match(const std::string& map, int64_t hour, std::vector<RecordedPlayer> players) {
  RecordingFacts f;
  f.map = map;
  f.path = f.name = map + std::to_string(hour);
  f.start_s = 1'000'000'000 + hour * 3600;
  f.players = std::move(players);
  return f;
}

const PlainName kPlain = [](std::string_view s) {
  return std::string(s.substr(s.starts_with('^') ? 2 : 0));
};

std::shared_ptr<const RecordingRows> shelf() {
  std::vector<RecordingFacts> all;
  all.push_back(match("keep", 0, {player("^1Anna", 30), player("Bo", 12)}));  // 0: won
  all.push_back(match("keep", 0, {player("^1Anna", 30), player("Bo", 12)}));  // 1: its copy
  all.push_back(match("yard", 5, {player("bo", 9), player("Ånna", 9)}));      // 2: level
  all.push_back(match("keep", 9,
                      {player("Anna", 3, "red"), player("Carl", 50, "red"),
                       player("Bo", 60, "blue")}));  // 3: lost by teams
  all[3].teamplay = true;
  all[3].teams = {{"red", 53}, {"blue", 60}};
  all.push_back(match("mine", 12, {player("Bo", 1), player("Carl", 2), player("Eve", 3)}));  // 4
  all[4].players[2].name = "Anna";
  all[4].players[2].spectator = true;
  all.push_back(
      match("yard", 20, {player("Anna", 7), player("Bo", 5), player("Carl", 6)}));  // 5: won alone
  std::vector<RecordingRef> refs;
  refs.reserve(all.size());
  for (RecordingFacts& f : all) refs.push_back(make_recording(std::move(f), kPlain, 0));
  return make_rows(std::move(refs), 1);
}

MyMatches anna() {
  MyMatches me;
  me.set_names(std::vector<std::string>{"^4ANNA", "", "anna"}, kPlain);
  return me;
}

std::string found(std::string_view words, const MyMatches& me) {
  const auto rows = shelf();
  std::string out;
  for (const RecordingHit& h : search_recordings(*rows, words, kByDate, 20000, nullptr, &me))
    out += std::to_string(h.row);
  return out;
}

TEST(how_each_match_went) {
  const auto rows = shelf();
  const MyMatches me = anna();
  CHECK(me.names().size() == size_t{1});
  const auto how = me.over(*rows);
  CHECK(how[0] == MatchResult::won);
  CHECK(how[2] == MatchResult::drew);
  CHECK(how[3] == MatchResult::lost);
  CHECK(how[4] == MatchResult::not_mine);
  CHECK(how[5] == MatchResult::won);
}

TEST(the_search_knows_the_player_s_own) {
  const MyMatches me = anna();
  CHECK(found("is:mine", me) == "01235");
  CHECK(found("mine", me) == "01235");
  CHECK(found("\"mine\"", me) == "4");
  CHECK(found("is:won yard", me) == "5");
  CHECK(found("is:lost", me) == "3");
  CHECK(found("is:drawn", me) == "2");
  CHECK(found("-is:mine", me) == "4");
  CHECK(found("mine", MyMatches()) == "4");
  CHECK(found("is:won", MyMatches()) == "");
}

TEST(the_sums_count_a_match_once) {
  const MyRecord r = my_record(*shelf(), anna());
  CHECK(r.total.matches == 4);
  CHECK(r.total.won == 2);
  CHECK(r.total.lost == 1);
  CHECK(r.total.drawn == 1);
  CHECK(r.total.frags == 49);
  CHECK(r.total.deaths == 40);
  CHECK(r.maps.size() == size_t{2});
  CHECK(r.maps[0].name == "keep" && r.maps[0].won == 1 && r.maps[0].lost == 1);
  CHECK(r.opponents.size() == size_t{2});  // a duellist, and a team
  CHECK(r.opponents[0].name == "bo" && r.opponents[0].matches == 2);
  CHECK(r.opponents[1].name == "blue" && r.opponents[1].lost == 1);
}

TEST(the_sums_of_some_rows_alone) {
  const std::vector<uint32_t> among = {2, 4};
  CHECK(my_record(*shelf(), anna(), among).total.matches == 1);
}

}  // namespace
