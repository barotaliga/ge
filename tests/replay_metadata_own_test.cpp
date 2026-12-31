// Tests: a `.ged`'s own description: packed at its end and read off it, in place of an older one,
// given to a recording cut short, left alone when a later version of the standard wrote it, kept
// right through a trim; and a file of every released version of the standard read by today's
// reader.
//
// ge:summary Tests: a .ged's own metadata written, read off its end, trimmed; every version's files
// ge:keywords test demo-metadata embedded trailer tail-read cut-short trim released-versions golden
// ge:skill replay testing
// ge:test tests/replay_metadata_own_test.cpp
#include "replay/metadata_own.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/metadata_stream.hpp"
#include "replay_sample_format.hpp"

namespace fs = std::filesystem;
namespace gr = ge::replay;
namespace md = ge::replay::metadata;

namespace {

md::Demo two_matches() {
  md::Demo d;
  d.filename = "somewhere.ged";
  d.sha256 = std::string(64, 'a');
  d.game = "quakeworld";
  d.start = "2026-12-30T18:00:00Z";
  d.duration_ms = 1'300'000;
  for (int i = 1; i <= 3; i++) {
    md::Player p;
    p.id = i;
    p.name = i == 1 ? "razor" : i == 2 ? "sly" : "guest";
    md::Stretch here;
    here.from_ms = 0;
    here.to_ms = i == 3 ? 100'000 : 1'300'000;
    p.present.emplace().push_back(here);
    d.players ? d.players->push_back(p) : d.players.emplace().push_back(p);
  }
  for (int i = 0; i < 2; i++) {
    md::Match m;
    m.map = i ? "dm6" : "dm2";
    m.start_ms = 10'000 + i * 640'000;
    m.end_ms = *m.start_ms + 600'000;
    m.duration_ms = 600'000;
    m.end = "limit";
    md::MatchPlayer row;
    row.player = 1;
    row.score = 20 + i;
    row.stats.emplace().kills = 21;
    m.players.emplace().push_back(row);
    d.matches ? d.matches->push_back(m) : d.matches.emplace().push_back(m);
  }
  return d;
}

fs::path put(const std::string& name, const std::vector<uint8_t>& b) {
  const fs::path p = fs::temp_directory_path() / ("ge_metadata_own_" + name);
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return p;
}
std::string slurp(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
size_t blocks(const std::vector<uint8_t>& file) {
  gr::StreamReader r;
  std::string error;
  CHECK_MSG(gr::read_stream_header(file, r, error), error);
  gr::Block b;
  size_t n = 0;
  while (gr::next_block(r, b, error)) n++;
  CHECK_MSG(error.empty(), error);
  return n;
}

}  // namespace

TEST(a_ged_tells_of_itself_off_its_end) {
  std::vector<uint8_t> file = sample::ged("dm2,dm6", "Razor");
  const size_t before = file.size();
  md::Demo d;
  CHECK(!md::own_of_file(put("none.ged", file), d));
  std::string error;
  CHECK_MSG(md::write_own(file, two_matches(), error), error);
  CHECK(file.size() - before < 700);
  CHECK(md::own_of_file(put("one.ged", file), d));
  CHECK(d.filename == "ge_metadata_own_one.ged" && !d.sha256 && d.size && d.modified);
  CHECK(md::known(d.matches).size() == 2 && d.game == "quakeworld");
  // Written again: in the old one's place, and the rest of the final meta stays.
  md::Demo other = two_matches();
  other.title = "final";
  const size_t once = file.size();
  CHECK(md::write_own(file, other, error) && file.size() < once + 60);
  CHECK(md::own_of_file(put("one.ged", file), d) && d.title == "final");
  const std::optional<gr::Trailer> t = gr::read_trailer(file);
  CHECK(t && t->meta.size() == 2 && t->meta[0].second == "1000" && t->index.size() == 1);
  CHECK(blocks(file) == 1);
}

TEST(a_trailer_longer_than_the_first_read_is_read_whole) {
  gr::StreamHeader h;
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "frames"}};
  std::vector<uint8_t> file;
  gr::StreamWriter w;
  gr::stream_begin(w, h, file);
  gr::Meta fin{{"long", std::string(200'000, 'x')}};
  md::put_own(fin, two_matches());
  gr::stream_finish(w, fin);
  md::Demo d;
  CHECK(md::own_of_file(put("long.ged", file), d) && md::known(d.matches).size() == 2);
}

TEST(a_recording_cut_short_is_closed_with_its_description) {
  gr::StreamHeader h;
  h.game = "sample";
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "frames"}};
  std::vector<uint8_t> file;
  gr::StreamWriter w;
  gr::stream_begin(w, h, file);
  const std::vector<uint8_t> frame(16, 7);
  for (int i = 0; i < 4; i++) {
    gr::stream_add(w, 1, int64_t{1000} * i, frame);
    gr::stream_end_block(w, i % 2 == 0);
  }
  file.resize(file.size() - 5);  // the fourth block breaks off
  std::string error;
  md::Demo d;
  CHECK_MSG(md::demo_of_stream(file, d, error), error);
  CHECK_MSG(md::write_own(file, d, error), error);
  CHECK(blocks(file) == 3);
  const std::optional<gr::Trailer> t = gr::read_trailer(file);
  CHECK(t && t->index.size() == 3 && t->index[2].keyframe && t->index[2].time_ms == 2000);
  CHECK(md::own_of_file(put("cut.ged", file), d));
  CHECK(d.recording && d.recording->complete == false && d.duration_ms == 2000);
}

TEST(a_later_versions_description_is_not_written_over) {
  gr::StreamHeader h;
  std::vector<uint8_t> file;
  gr::StreamWriter w;
  gr::stream_begin(w, h, file);
  gr::stream_finish(w, {{"metadata", R"({"format":"demo-metadata","version":"2.0","new":1})"}});
  const std::vector<uint8_t> was = file;
  std::string error;
  CHECK(!md::write_own(file, two_matches(), error) && file == was);
  CHECK(error.find("version") != std::string::npos);
}

TEST(a_trim_moves_the_times_and_forgets_what_it_cut) {
  // From inside the first match to inside the second.
  md::Demo d = two_matches();
  md::cut_to(d, 200'000, 900'000);
  CHECK(d.duration_ms == 700'000 && d.start == "2026-12-30T18:03:20Z" && !d.sha256);
  const std::vector<md::Match>& all = md::known(d.matches);
  CHECK(all.size() == 2 && md::known(d.players).size() == 2);
  if (all.size() != 2) return;
  CHECK(all[0].start_ms == 0 && all[0].end_ms == 410'000 && all[0].cut_start == true);
  CHECK(md::known(all[0].players).at(0).score == 20 && all[0].end == "limit");
  CHECK(all[1].start_ms == 450'000 && all[1].end_ms == 700'000 && all[1].cut_end == true);
  CHECK(!all[1].end && !all[1].duration_ms && !md::known(all[1].players).at(0).score);
  // A task done before the cut stays done; one whose time is not known may have come after it.
  d = two_matches();
  std::vector<md::Match> both = md::known(d.matches);
  std::vector<md::Objective>& tasks = both.at(1).objectives.emplace();
  tasks = {
      {"gate", {}, true, 680'000, {}}, {"wall", {}, true, 900'000, {}}, {"door", {}, true, {}, {}}};
  d.matches = both;
  md::cut_to(d, 200'000, 900'000 - 50'000);
  {
    const std::vector<md::Objective>& left = md::known(md::known(d.matches).at(1).objectives);
    CHECK(left[0].done == true && left[0].done_ms == 480'000);
    CHECK(left[1].done == false && !left[1].done_ms && !left[2].done);
  }
  // The last ping of a stretch is told at its end.
  for (const int64_t to : {900'000, 1'300'000}) {
    d = two_matches();
    md::Stretch watched;
    watched.to_ms = 1'000'000, watched.as = "spectator", watched.ping_ms = 38;
    std::vector<md::Player> people = md::known(d.players);
    people.at(0).present = {watched};
    d.players = people;
    md::cut_to(d, 200'000, to);
    const md::Stretch& left = md::known(md::known(d.players).at(0).present).at(0);
    CHECK(left.from_ms == 0 && left.ping_ms.has_value() == (to > 1'000'000));
  }
  // To the second match alone.
  d = two_matches();
  md::cut_to(d, 650'000, 1'250'000);
  CHECK(md::known(d.matches).size() == 1);
  CHECK(!md::known(d.matches).at(0).cut_start && !md::known(d.matches).at(0).cut_end);
  CHECK(md::known(d.matches).at(0).start_ms == 0 && md::known(d.matches).at(0).end == "limit");
}

// A file of every version of the standard that was released. A new version adds a folder; none is
// ever changed or taken away.
TEST(every_released_version_is_read) {
  const fs::path all = fs::path(ge::test::root_path("tests/golden/demo_metadata"));
  CHECK(fs::is_directory(all / md::kVersion));
  for (const auto& version : fs::directory_iterator(all)) {
    const std::string name = version.path().filename().string();
    md::Metadata m;
    std::string error;
    const std::string one = slurp(version.path() / "demo.json");
    // The version stands before all that may change its form.
    CHECK(one.starts_with("{\"format\":\"demo-metadata\",\"version\":\"" + name + "\""));
    CHECK_MSG(md::read_metadata(one, m, error), error);
    CHECK(!m.index && m.version == name && md::known(m.demos.at(0).matches).size() == 2);
    CHECK_MSG(md::read_metadata(slurp(version.path() / "index.json"), m, error), error);
    CHECK(m.index && m.version == name && m.demos.size() == 1);
    std::vector<uint8_t> file;
    const std::string hex = slurp(version.path() / "ged.hex");
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
      file.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    md::Demo d;
    CHECK(md::own_of_file(put("released.ged", file), d));
    CHECK(d.game == "quakeworld" && md::known(d.matches).size() == 2);
    CHECK(md::known(d.matches).at(1).map == "dm6");
    // The same in the metadata block of a demo of another format.
    file.clear();
    const std::string block = slurp(version.path() / "block.hex");
    for (size_t i = 0; i + 1 < block.size(); i += 2)
      file.push_back(static_cast<uint8_t>(std::stoi(block.substr(i, 2), nullptr, 16)));
    d = {};
    CHECK(md::own_of_file(put("released.mydemo", file), d));
    CHECK(d.game == "quakeworld" && md::known(d.matches).size() == 2);
  }
}
