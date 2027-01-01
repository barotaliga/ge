// "9 vs dr": which recordings are of those two against each other, and the surest first.
//
// ge:summary Test: two named sides looked for in recordings' teams, players, file names and folders
// ge:keywords test demo search versus vs two-sides file-name folder event
// ge:skill testing replay
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "replay/library_search.hpp"

namespace {

using namespace ge::replay;

RecordingFacts file(std::string name, int64_t day, std::string folder = "") {
  RecordingFacts f;
  f.name = std::move(name);
  f.folder = std::move(folder);
  f.start_s = day * 86400;
  f.read = ReadState::ok;
  return f;
}

RecordedPlayer player(std::string name, std::string team = "", bool spectator = false) {
  RecordedPlayer p;
  p.name = std::move(name);
  p.team = std::move(team);
  p.spectator = spectator;
  return p;
}

RecordingFacts teams(std::string name, int64_t day, const std::string& a, const std::string& b) {
  RecordingFacts f = file(std::move(name), day);
  f.teamplay = true;
  f.teams = {{a, 100}, {b, 90}};
  f.players = {player("anna", a), player("bo", a), player("carl", b), player("dora", b)};
  return f;
}

// The files found, newest first within each way of saying it: "1:a.rec 2:b.rec".
std::string found(const std::vector<RecordingFacts>& all, std::string_view words) {
  std::vector<RecordingRef> list;
  list.reserve(all.size());
  for (const RecordingFacts& f : all) list.push_back(make_recording(f, {}, 0));
  const auto rows = make_rows(std::move(list), 1);
  std::string out;
  for (const RecordingHit& h : search_recordings(*rows, words, -kByDate, 20000))
    out += (out.empty() ? "" : " ") + std::to_string(h.how) + ':' + (*rows)[h.row].name;
  return out;
}

void expect(const std::vector<RecordingFacts>& all, std::string_view words,
            const std::string& want) {
  const std::string got = found(all, words);
  CHECK_MSG(got == want, std::string(words) + " -> " + got);
}

}  // namespace

TEST(the_two_on_two_sides_come_first) {
  std::vector<RecordingFacts> all = {
      teams("one.rec", 10, "9", "DR"),        teams("two.rec", 11, "dr", "[9]"),
      teams("three.rec", 12, "9", "x"),       teams("four.rec", 13, "death row", "99"),
      teams("five.rec", 14, "left", "right"), file("9vsdr.rec", 15)};
  all.push_back(file("duel.rec", 9));
  all.back().players = {player("DR"), player("9"), player("anna", "", true)};
  all.push_back(file("crowd.rec", 16));  // everybody for himself
  all.back().players = {player("9"), player("dr"), player("anna")};
  expect(all, "9 vs dr", "1:two.rec 1:one.rec 1:duel.rec 2:9vsdr.rec");
  expect(all, "dr v 9", "1:two.rec 1:one.rec 1:duel.rec 2:9vsdr.rec");
  expect(all, "dr v 9 one", "1:one.rec");
  // A player for his side, and not two of one side.
  expect(all, "anna vs dr", "1:one.rec");
  expect(all, "carl vs anna date:1970", found(all, "anna vs carl"));
  expect(all, "anna vs bo", "");
  // Parts of names, of the longer ones only.
  expect(all, "\"death row\" vs 99", "1:four.rec");
  expect(all, "death vs 99", "5:four.rec");
  expect(all, "death vs 9", "");
  expect(all, "lef vs righ", "");
  expect(all, "righ vs left", "5:five.rec");
}

TEST(a_files_name_or_its_folder_says_it) {
  const std::vector<RecordingFacts> all = {
      file("9_vs_dr.rec", 1),
      file("dr-vs-9.rec", 2),
      file("x9vsdr8.zip", 3),
      file("nikn9vsdr-1.zip", 4),
      file("4on4_dr_vs_9[dm3].rec", 5),
      file("Thresh-4.zip", 6, "quake/9vsDR"),
      file("99vsdr.rec", 7),
      file("9 and dr.rec", 8),
      file("dr_dm3_9.rec", 9),
      file("red_alert v blue.rec", 10),
      file("redalertvsblue.rec", 11),
  };
  expect(all, "9 vs dr",
         "2:4on4_dr_vs_9[dm3].rec 2:dr-vs-9.rec 2:9_vs_dr.rec 3:nikn9vsdr-1.zip 3:x9vsdr8.zip "
         "4:Thresh-4.zip");
  expect(all, "\"red alert\" vs blue", "2:redalertvsblue.rec 2:red_alert v blue.rec");
  expect(all, "9 vs dr folder:quake", "4:Thresh-4.zip");
  expect(all, "9 vs dr -zip -rec", "");
}

TEST(a_line_half_typed_and_quoted_words_ask_for_no_sides) {
  const std::vector<RecordingFacts> all = {file("9vsdr.rec", 1), file("a 9 vs dr b.rec", 2)};
  expect(all, "9 vs", "0:a 9 vs dr b.rec 0:9vsdr.rec");
  expect(all, "\"9 vs dr\"", "0:a 9 vs dr b.rec");
  expect(all, "9 \"vs\" dr", "0:a 9 vs dr b.rec 0:9vsdr.rec");
  expect(all, "-9 vs dr", "");
  expect(all, "* vs dr", "");
}

TEST(the_event_and_the_folder_are_words_too) {
  std::vector<RecordingFacts> all = {file("a.rec", 1, "cups/final"), file("b.rec", 2)};
  all[1].event = "Winter Cup";
  expect(all, "cup", "0:b.rec 0:a.rec");
  expect(all, "event:cup", "0:b.rec");
  expect(all, "folder:cup", "0:a.rec");
}
