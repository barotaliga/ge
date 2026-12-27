// engine/replay/library_rows.hpp and library_search.hpp: plain letters, and which recordings a
// player's words find, in what order.
//
// ge:summary Test: the recordings' search: words, places, quotes, dates, scores and the orders
// ge:keywords test demo search recordings date-range score plain-letters orders
// ge:skill testing replay
#include "replay/library_search.hpp"

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"

namespace {

using namespace ge::replay;

int64_t day(int y, unsigned m, unsigned d) {
  using namespace std::chrono;
  return sys_days(year(y) / month(m) / std::chrono::day(d)).time_since_epoch().count();
}

RecordingFacts match(std::string name, std::string map, int64_t on_day) {
  RecordingFacts f;
  f.name = std::move(name);
  f.map = std::move(map);
  f.start_s = on_day * 86400 + 72000;
  f.read = ReadState::ok;
  return f;
}

RecordedPlayer player(std::string name, int32_t score, std::string team = "") {
  RecordedPlayer p;
  p.name = std::move(name);
  p.team = std::move(team);
  p.score = score;
  return p;
}

const int64_t kToday = day(2026, 12, 26);

std::shared_ptr<const RecordingRows> shelf() {
  std::vector<RecordingFacts> all;
  all.push_back(match("alpha.rec", "keep", day(2004, 3, 19)));  // 0: a duel
  all[0].map_title = "The Old Keep";
  all[0].mode = "duel";
  all[0].server = "north.example";
  all[0].duration_ms = 600000;
  all[0].bytes = 300;
  all[0].players = {player("Åsa", 30), player("^1Björn", 12)};
  all.push_back(match("bravo.rec", "halls", day(2005, 7, 1)));  // 1: two teams
  all[1].mode = "4on4";
  all[1].teamplay = true;
  all[1].teams = {{"Red Alert", 151}, {"blue", 97}};
  all[1].players = {player("asa", 60, "Red Alert"), player("carl", 97, "blue")};
  all[1].bytes = 100;
  all[1].duration_ms = 1200000;
  all.push_back(match("charlie-keep.rec", "yard", kToday));  // 2: nobody known
  all[2].bytes = 200;
  all.push_back(match("delta.rec", "keep", kToday - 1));  // 3: three alone, one below zero
  all[3].players = {player("carl", 3), player("dora", -2), player("eve", 30)};
  std::vector<RecordingRef> refs;
  refs.reserve(all.size());
  const PlainName plain = [](std::string_view s) {
    return std::string(s.substr(s.starts_with('^') ? 2 : 0));
  };
  for (RecordingFacts& f : all) refs.push_back(make_recording(std::move(f), plain, 0));
  return make_rows(std::move(refs), 1);
}

std::string found(std::string_view words, int order = kByDate) {
  static const auto rows = shelf();
  std::string out;
  for (const RecordingHit& h : search_recordings(*rows, words, order, kToday))
    out += std::to_string(h.row);
  return out;
}

TEST(plain_letters_fold_case_and_accents) {
  CHECK(plain_letters("ÅsA Björn ŁÓDŹ Straße") == "asa bjorn lodz strasse");
  CHECK(plain_letters("a\tb") == "a b");
  CHECK(plain_letters("e\xCC\x81t") == "et");
  CHECK(plain_letters("ΑΒ ДЁ") == "αβ дё");
  CHECK(plain_letters("\xC3") == plain_letters("\xC3"));  // cut off: kept, not read past
}

TEST(every_word_must_be_somewhere) {
  CHECK(found("") == "0132");
  CHECK(found("KEEP") == "032");
  CHECK(found("keep asa") == "0");
  CHECK(found("bjö") == "0");
  CHECK(found("old") == "0");
  CHECK(found("nothing-like-it") == "");
}

TEST(a_word_may_name_its_place) {
  CHECK(found("map:keep") == "03");
  CHECK(found("name:keep") == "2");
  CHECK(found("title:keep") == "0");
  CHECK(found("player:carl") == "13");
  CHECK(found("team:blue") == "1");
  CHECK(found("server:north") == "0");
  CHECK(found("mode:4on4") == "1");
  CHECK(found("map: player:") == "0132");
  CHECK(found("where:keep") == "");
}

TEST(quotes_and_leaving_out) {
  CHECK(found("\"red alert\"") == "1");
  CHECK(found("team:\"red al\"") == "1");
  CHECK(found("\"alert red\"") == "");
  CHECK(found("\"map:keep\"") == "");
  CHECK(found("keep -map:keep") == "2");
  CHECK(found("-keep") == "1");
  CHECK(found("keep -") == "032");
  CHECK(found("-date:2005 -yard") == "03");
}

TEST(dates) {
  CHECK(found("2004") == "0");
  CHECK(found("2004-03") == "0");
  CHECK(found("march 2004") == "0");
  CHECK(found("today") == "2");
  CHECK(found("yesterday") == "3");
  CHECK(found("date:2004..2005") == "01");
  CHECK(found("date:2004-03-20..") == "132");
  CHECK(found("date:..2004-03-19") == "0");
  CHECK(found("date:yesterday..today") == "32");
  CHECK(found("date:july") == "1");
  CHECK(found("date:2004-13") == "");
}

TEST(a_date_in_the_ways_people_write_it) {
  for (const char* one :
       {"2004/03", "2004.03", "03/2004", "3.2004", "3-2004", "2004/03/19", "19 march 2004",
        "march 19 2004", "19 mar", "mar 19", "19.3.2004", "19/3/2004", "3/19/2004", "19-03-2004",
        "2003-2004", "2002..2004", "2004-01..2004-04", "mar 2004", "19-mar-2004"}) {
    CHECK_MSG(found(one) == "0", one);
    CHECK_MSG(found(std::string("date:") + one) == "0", one);
    CHECK_MSG(found(std::string("-") + one) == "132", one);
    CHECK_MSG(found(std::string(one) + " keep") == "0", one);
  }
  CHECK(found("2004-2005") == "01");
  CHECK(found("1/7/2005") == "1");  // the day first
  CHECK(found("7/1/2005").empty());
  CHECK(found("30 february 2004").empty());
  CHECK(found("\"march 19\"").empty());  // quoted: that text and no date
}

TEST(a_date_is_one_more_way_to_match) {
  std::vector<RecordingRef> refs;
  const auto add = [&](const char* name, const char* map, const char* team) {
    RecordingFacts f = match(name, map, day(2010, 1, 1));
    if (*team != '\0') f.teams = {{team, 12}, {"blue", 10}};
    refs.push_back(make_recording(std::move(f), {}, 0));
  };
  add("a.rec", "2022", "");
  add("b.rec", "keep", "Team 2022");
  add("c-2022.05.rec", "keep", "");
  add("d-14-may.rec", "keep", "");
  const auto rows = make_rows(std::move(refs), 1);
  const auto names = [&](std::string_view words) {
    std::string out;
    for (const RecordingHit& h : search_recordings(*rows, words, kByName, kToday))
      out += (*rows)[h.row].name[0];
    return out;
  };
  CHECK(names("2022") == "abc" && names("-2022") == "d");
  CHECK(names("2022.05") == "c" && names("14 may") == "d");
  CHECK(names("12-10") == "b");
  CHECK(names("date:2022").empty());
}

TEST(scores) {
  CHECK(found("30-12") == "0");
  CHECK(found("12:30") == "0");
  CHECK(found("151-97") == "1");
  CHECK(found("score:97-151") == "1");
  CHECK(found("score:0-1") == "");
  CHECK(found("score:30") == "03");
  CHECK(found("score:>100") == "1");
  CHECK(found("score:<0") == "3");
  CHECK(found("score:>") == "0132");
  CHECK(found("151") == "");  // a bare number is no score
}

TEST(orders) {
  CHECK(found("", kByName) == "0123");
  CHECK(found("", -kByName) == "3210");
  CHECK(found("", -kByDate) == "2310");
  CHECK(found("", kBySize) == "3120");
  CHECK(found("", kByMap) == "1032");
  CHECK(found("", -kByLength).substr(0, 2) == "10");
}

TEST(a_hit_says_where) {
  const auto rows = shelf();
  const auto hits = search_recordings(*rows, "keep carl", kByDate, kToday);
  CHECK(hits.size() == 1);
  CHECK(hits[0].in(kFieldMap) && hits[0].in(kFieldPlayers) && !hits[0].in(kFieldName));
}

}  // namespace
