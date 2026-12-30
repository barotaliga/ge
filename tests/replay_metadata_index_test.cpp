// Tests: a folder of demos indexed by a sample game's reader: sub-folders, packed demos, an archive
// of two, a file beside a demo, a demo that breaks off, and a second run that reads only what
// changed; a `.ged` read by its generic words, its report, its own metadata, and cut short.
//
// ge:summary Tests: the folder index, its second run, packed demos, and a .ged's metadata
// ge:keywords test demo-index incremental sidecar archive gzip ged trailer cut-short
// ge:skill replay testing
// ge:test tests/replay_metadata_index_test.cpp
#include "replay/metadata_index.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/report.hpp"
#include "replay/metadata_stream.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace md = ge::replay::metadata;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> bytes(std::string_view s) { return {s.begin(), s.end()}; }

int reads = 0;

// The sample game's demo: "SMP " and the map; "broken" in it breaks off.
constexpr std::string_view kEndings[] = {".smp"};
bool smp_mine(std::span<const uint8_t> f, std::string_view) {
  return f.size() > 4 && f[0] == 'S' && f[1] == 'M' && f[2] == 'P';
}
bool smp_read(std::span<const uint8_t> f, std::string_view, md::Demo& out, std::string& error) {
  reads++;
  out.game = "sample";
  md::Match m;
  m.map = std::string(f.begin() + 4, f.end());
  md::MatchPlayer row;
  row.player = 1;
  row.stats.emplace().kills = 3;
  m.players.emplace().push_back(row);
  out.matches.emplace().push_back(m);
  if (m.map != "broken") return true;
  error = "cut short after 3 s";
  return false;
}
const md::DemoReader kReaders[] = {{kEndings, smp_mine, smp_read}};

fs::path folder(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / ("ge_metadata_" + name);
  fs::remove_all(d);
  fs::create_directories(d);
  return d;
}
void put(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  // Written long ago, so that the index is younger than its files.
  fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(1));
}
void put(const fs::path& p, std::string_view s) { put(p, bytes(s)); }

struct Made {
  md::Metadata index;
  md::IndexTally tally;
};
Made make(const fs::path& d, const md::Metadata* before = nullptr, const char* version = "1") {
  Made m;
  md::IndexAsk ask;
  ask.folder = d;
  ask.readers = kReaders;
  ask.program.name = "test";
  ask.program.version = version;
  ask.threads = 1;
  ask.now_s = std::chrono::duration_cast<std::chrono::seconds>(
                  std::chrono::system_clock::now().time_since_epoch())
                  .count();
  std::string error;
  CHECK(md::index_folder(ask, before, m.index, m.tally, error));
  return m;
}

const md::Demo* find(const md::Metadata& m, std::string_view name) {
  for (const md::Demo& d : m.demos)
    if (d.filename == name) return &d;
  return nullptr;
}

gr::StreamHeader header() {
  gr::StreamHeader h;
  h.game = "sample";
  h.meta = {{"map", "dm6"},        {"mode", "duel"},         {"start", "1072915200"},
            {"server", "A place"}, {"player", "razor\tred"}, {"player", "sly"},
            {"tag", "final"}};
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "m"}};
  return h;
}
std::vector<uint8_t> ged(const gr::Meta* end) {
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, header(), out);
  for (int64_t t : {70000, 71000, 72000}) {
    gr::stream_add(w, 1, t, bytes("x"));
    gr::stream_end_block(w, true);
  }
  if (end) gr::stream_finish(w, *end);
  return out;
}

}  // namespace

TEST(a_folder_is_indexed_with_all_below_it) {
  const fs::path d = folder("walk");
  put(d / "b.smp", "SMP dm6");
  put(d / "2004/finals/a.smp", "SMP dm4");
  put(d / "2004/packed.smp.gz", ge::vfs::write_gzip(bytes("SMP dm2")));
  put(d / "two.zip", ge::vfs::write_stored_zip({{"in/x.smp", bytes("SMP dm3")},
                                                {"y.smp", bytes("SMP broken")},
                                                {"readme.txt", bytes("hello")}}));
  put(d / "other.smp", "not one");
  put(d / "maps.zip", ge::vfs::write_stored_zip({{"dm6.bsp", bytes("x")}}));
  put(d / ".hidden/c.smp", "SMP dm1");
  const Made m = make(d);
  CHECK(m.index.demos.size() == 5);
  CHECK(m.tally.read == 5 && m.tally.problems == 1 && m.tally.passed_over == 2);
  CHECK(m.index.demos.at(0).filename == "2004/finals/a.smp");
  const md::Demo* packed = find(m.index, "2004/packed.smp.gz");
  const md::Demo* first = find(m.index, "two.zip!/in/x.smp");
  const md::Demo* broken = find(m.index, "two.zip!/y.smp");
  CHECK(packed && first && broken);
  if (!packed || !first || !broken) return;
  CHECK(packed->content_sha256 && packed->content_sha256 != packed->sha256);
  CHECK(md::known(packed->maps).at(0) == "dm2");
  CHECK(first->sha256 == broken->sha256 && first->content_sha256 != broken->content_sha256);
  CHECK(md::known(broken->problems).at(0) == "cut short after 3 s" &&
        md::known(broken->maps).at(0) == "broken");
  md::Metadata back;
  std::string error;
  CHECK(md::read_metadata(md::write_index(m.index), back, error));
  CHECK(back.demos.size() == 5);
}

TEST(a_second_run_reads_only_what_changed) {
  const fs::path d = folder("again");
  put(d / "a.smp", "SMP dm6");
  put(d / "b.smp", "SMP dm4");
  put(d / "two.zip",
      ge::vfs::write_stored_zip({{"x.smp", bytes("SMP dm3")}, {"y.smp", bytes("SMP dm2")}}));
  Made m = make(d);
  m.index.more.push_back({"x_site", ge::core::JsonNode::of_string("mine")});
  reads = 0;
  Made n = make(d, &m.index);
  CHECK(reads == 0 && n.tally.kept == 4 && n.index.demos.size() == 4);
  CHECK(n.index.more.size() == 1);
  put(d / "b.smp", "SMP dm4 longer");
  fs::remove(d / "a.smp");
  n = make(d, &n.index);
  CHECK(reads == 1 && n.tally.gone == 1 && n.index.demos.size() == 3);
  CHECK(md::known(find(n.index, "b.smp")->maps).at(0) == "dm4 longer");
  n = make(d, &n.index, "2");  // a newer program reads them all anew
  CHECK(reads == 4);
}

TEST(a_file_beside_a_demo_is_taken_when_it_is_about_it) {
  const fs::path d = folder("beside");
  put(d / "a.smp", "SMP dm6");
  put(d / "b.smp", "SMP dm4");
  const Made m = make(d);
  md::Demo own = *find(m.index, "a.smp");
  own.title = "The great final";
  put(d / "a.smp.json", md::write_metadata(own));
  own.title = "Not about this one";
  put(d / "b.smp.json", md::write_metadata(own));
  Made n = make(d);
  CHECK(n.tally.beside == 1 && n.tally.read == 1);
  CHECK(find(n.index, "a.smp")->title == "The great final");
  CHECK(!find(n.index, "b.smp")->title);
}

TEST(a_report_is_believed_over_the_plain_words_after_it) {
  ge::net::MatchReport r;
  r.map = "dm6";
  r.duration_ms = 900;
  r.ended = ge::net::MatchEnd::forfeit;
  ge::net::ReportPlayer one, two;
  one.name = two.name = "player";
  one.score = 5;
  two.score = 9;
  two.bot = true;
  r.players = {one, two};
  std::string text, error;
  CHECK(ge::net::report_text(r, text, error));
  const gr::Meta end = {{"report", text}, {"score", "player\t5"}, {"score", "player\t9"}};
  md::Demo d;
  CHECK(md::demo_of_stream(ged(&end), d, error));
  const md::Match& m = md::known(d.matches).at(0);
  const std::vector<md::MatchPlayer>& rows = md::known(m.players);
  CHECK(m.end == "forfeit" && m.duration_ms == 900 && rows.size() >= 2);
  CHECK(rows.at(0).score == 5 && rows.at(1).score == 9);
  const md::Player* bot = d.player(rows.at(1).player);
  CHECK(bot && bot->bot == true && rows.at(0).player != rows.at(1).player);
}

TEST(a_ged_says_what_its_words_say) {
  const gr::Meta end = {{"duration_ms", "2500"},
                        {"score", "razor\t24"},
                        {"score", "sly\t-1"},
                        {"team_score", "red\t24"}};
  md::Demo d;
  std::string error;
  CHECK(md::demo_of_stream(ged(&end), d, error));
  CHECK(d.game == "sample" && d.start == "2004-01-01T00:00:00Z" && d.duration_ms == 2500);
  CHECK(md::known(d.server).name == "A place" && md::known(d.tags).at(0) == "final");
  const md::Match& m = md::known(d.matches).at(0);
  CHECK(m.map == "dm6" && m.mode == "duel" && md::known(m.players).size() == 2);
  CHECK(md::known(m.players).at(0).team == "red" && md::known(m.players).at(0).score == 24);
  CHECK(!md::known(m.players).at(1).team && md::known(m.players).at(1).score == -1);
  CHECK(md::known(m.teams).at(0).score == 24);

  md::Demo cut;
  CHECK(md::demo_of_stream(ged(nullptr), cut, error));
  CHECK(cut.duration_ms == 2000 && md::known(cut.recording).complete == false);
  CHECK(md::source_of(cut.sources, "duration_ms") == "calculated");

  d.title = "Its own word";
  const gr::Meta whole = {{"score", "other\t1"},
                          {std::string(md::kMetadataWord), md::write_metadata(d)}};
  md::Demo own;
  own.filename = "here.ged";
  CHECK(md::demo_of_stream(ged(&whole), own, error));
  CHECK(own.title == "Its own word" && own.filename == "here.ged" &&
        md::known(own.players).size() == 2);
  CHECK(!md::demo_of_stream(bytes("nothing"), own, error));
}

TEST(a_series_is_listed_entry_by_entry) {
  const fs::path d = folder("series");
  std::vector<uint8_t> night;
  gr::series_begin(night, {{"title", "a night"}});
  std::string error;
  for (const char* map : {"dm2", "dm6"}) {
    gr::StreamHeader h;
    h.game = "sample";
    h.meta = {{"map", map}, {"player", "razor"}};
    std::vector<uint8_t> file;
    gr::StreamWriter w;
    gr::stream_begin(w, h, file);
    gr::stream_finish(w, {});
    CHECK_MSG(gr::series_add(night, std::string("game-") + map, file, error), error);
  }
  put(d / "night.geds", night);
  night.resize(night.size() - 3);
  put(d / "broken.geds", night);
  md::Metadata out;
  md::IndexTally n;
  const md::DemoReader readers[] = {md::stream_reader()};
  md::IndexAsk ask;
  ask.folder = d;
  ask.readers = readers;
  ask.program = {.name = "test", .version = "1", .more = {}};
  CHECK_MSG(md::index_folder(ask, nullptr, out, n, error), error);
  CHECK(out.demos.size() == 3);
  const md::Demo* second = find(out, "night.geds!/game-dm6.ged");
  CHECK(second && second->content_sha256 && !second->problems);
  CHECK(second && md::known(second->matches).size() == 1 &&
        md::known(second->matches)[0].map == "dm6");
  const md::Demo* left = find(out, "broken.geds!/game-dm2.ged");
  CHECK(left && md::known(left->problems).size() == 1);
}
