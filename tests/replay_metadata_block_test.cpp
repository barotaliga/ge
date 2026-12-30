// Tests: the metadata block at the end of a demo of any format: the standard's own example in bytes
// is written and read by this code; the demo's bytes stay as they were with one, with another in
// its place and with none again; a block of a later version, a damaged one and a false one are
// told apart; a folder's index and `own_of_file` find one in a format no reader knows, and a reader
// of its format is given the demo without it.
//
// ge:summary Tests: the metadata block of the demo metadata standard, in demos of any format
// ge:keywords test demo-metadata metadata-block footer example-bytes unknown-format index
// ge:skill replay testing
// ge:test tests/replay_metadata_block_test.cpp
#include "replay/metadata_block.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/metadata_index.hpp"
#include "replay/metadata_own.hpp"
#include "replay/stream.hpp"
#include "vfs/unpack.hpp"

namespace fs = std::filesystem;
namespace gr = ge::replay;
namespace md = ge::replay::metadata;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes bytes_of(std::string_view s) { return {s.begin(), s.end()}; }

md::Demo sample(const std::string& map) {
  md::Demo d;
  d.filename = "not told";
  d.game = "mygame";
  md::Match m;
  m.map = map;
  d.matches.emplace().push_back(m);
  return d;
}

// The bytes the standard shows in § 10.1: lines of an offset, sixteen numbers, the letters.
Bytes shown() {
  std::ifstream in(ge::test::root_path("docs/demo-metadata/README.md"), std::ios::binary);
  const std::string text{std::istreambuf_iterator<char>(in), {}};
  const size_t open = text.find("```text\n0000  ") + 8;
  const std::string all = text.substr(open, text.find("```", open) - open);
  Bytes out;
  for (size_t at = 0; at < all.size(); at = all.find('\n', at) + 1)
    for (size_t i = at + 6; i < at + 6 + size_t{16} * 3 && all[i] != ' '; i += 3)
      out.push_back(static_cast<uint8_t>(std::stoi(all.substr(i, 2), nullptr, 16)));
  return out;
}

fs::path put(const fs::path& folder, const std::string& name, const Bytes& b) {
  const fs::path p = folder / name;
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return p;
}

fs::path folder(const char* name) {
  const fs::path d = fs::temp_directory_path() / (std::string("ge_block_") + name);
  fs::remove_all(d);
  fs::create_directories(d);
  return d;
}

}  // namespace

TEST(the_standards_example_is_read_as_it_stands) {
  const Bytes example = shown();
  CHECK(example.size() == 90);
  md::Demo d;
  std::string why;
  CHECK_MSG(md::take_block(example, d, why), why);
  CHECK(d.game == "mygame");
  // At the end of a demo it leaves the demo alone.
  Bytes demo = bytes_of("MYDEMO some frames");
  const Bytes before = demo;
  demo.insert(demo.end(), example.begin(), example.end());
  const auto own = md::without_block(demo);
  CHECK(std::equal(own.begin(), own.end(), before.begin(), before.end()));
}

TEST(a_block_is_written_replaced_and_taken_out) {
  const Bytes before = bytes_of("MYDEMO some frames");
  Bytes file = before;
  std::string error;
  CHECK_MSG(md::write_block(file, sample("dm2"), error), error);
  CHECK_MSG(md::write_block(file, sample("dm6"), error), error);
  md::Demo d;
  CHECK_MSG(md::take_block(file, d, error), error);
  CHECK(d.filename.empty() && md::known(d.matches).size() == 1 &&
        md::known(d.matches)[0].map == "dm6");
  // Its last bytes alone say where it begins.
  const auto end = std::span<const uint8_t>(file).last(
      std::min(file.size(), static_cast<size_t>(md::kBlockEnd)));
  const auto place = md::find_block(end, static_cast<int64_t>(file.size()));
  CHECK(place && place->at == static_cast<int64_t>(before.size()));
  const auto own = md::without_block(file);
  CHECK(std::equal(own.begin(), own.end(), before.begin(), before.end()));
  // A `.ged` has another place for it.
  Bytes ged;
  gr::StreamWriter w;
  gr::stream_begin(w, {}, ged);
  gr::stream_finish(w, {});
  const Bytes as_it_was = ged;
  CHECK(!md::write_block(ged, sample("dm2"), error) && ged == as_it_was);
}

TEST(one_inside_a_record_is_read_and_left_to_those_who_know_the_format) {
  Bytes file = bytes_of("MYDEMO some frames, a record:");
  std::string error;
  md::Demo d;
  CHECK_MSG(md::write_block(file, sample("dm2"), error), error);
  file[file.size() - 10] = 1;  // inside a record
  for (const size_t more : {size_t{0}, size_t{17}, size_t{64}}) {
    Bytes f = file;
    f.resize(f.size() + more, 'e');  // the format's own last record
    CHECK_MSG(md::take_block(f, d, error), error);
    CHECK(md::known(d.matches).size() == 1 && md::without_block(f).size() == f.size());
    const Bytes as_it_was = f;
    CHECK(!md::write_block(f, sample("dm6"), error) && f == as_it_was);
  }
  file.resize(file.size() + 65, 'e');
  CHECK(!md::take_block(file, d, error) && error.empty());
}

TEST(a_later_a_damaged_and_a_false_block_are_told_apart) {
  Bytes file = bytes_of("MYDEMO");
  std::string error;
  CHECK_MSG(md::write_block(file, sample("dm2"), error), error);
  md::Demo d;
  Bytes later = file;
  later[later.size() - 12] = 2;  // the block's version
  CHECK(!md::take_block(later, d, error) && error.find("version 2") != std::string::npos);
  const Bytes kept = later;
  CHECK(!md::write_block(later, sample("dm6"), error) && later == kept);
  Bytes damaged = file;
  damaged[16] ^= 0x55;
  CHECK(!md::take_block(damaged, d, error) && error.find("damaged") != std::string::npos);
  CHECK_MSG(md::write_block(damaged, sample("dm6"), error), error);
  CHECK(md::take_block(damaged, d, error) && md::known(d.matches).size() == 1);
  CHECK(md::known(d.matches)[0].map == "dm6");
  Bytes unopened = file;
  unopened[6] ^= 0x55;  // no "DEMOMETA" where the end says
  CHECK(!md::take_block(unopened, d, error) && error.empty());
  CHECK(md::without_block(unopened).size() == unopened.size());
  Bytes huge = file;
  huge[huge.size() - 17] = 0xff;  // a size past the file's own
  CHECK(!md::take_block(huge, d, error) && error.empty());
  for (size_t n = 0; n < file.size(); n++)
    CHECK(!md::take_block(std::span<const uint8_t>(file).first(n), d, error));
}

TEST(a_demo_of_an_unknown_format_is_listed_by_what_it_says_of_itself) {
  const fs::path f = folder("index");
  Bytes file = bytes_of("MYDEMO some frames");
  std::string error;
  CHECK_MSG(md::write_block(file, sample("dm2"), error), error);
  const fs::path mine = put(f, "night.mydemo", file);
  put(f, "notes.txt", bytes_of("a file that is no demo, and says nothing of itself"));
  put(f, "packed.known.gz", ge::vfs::write_gzip(file));
  Bytes damaged = file;
  damaged[30] ^= 0x55;
  put(f, "damaged.known", damaged);
  md::Demo d;
  CHECK(md::own_of_file(mine, d) && d.filename == "night.mydemo");
  CHECK(d.size == static_cast<int64_t>(file.size()));
  static constexpr std::string_view kKnown[] = {".known"};
  const md::DemoReader readers[] = {
      {kKnown, [](std::span<const uint8_t>, std::string_view n) { return n.ends_with(".known"); },
       [](std::span<const uint8_t> b, std::string_view, md::Demo& out, std::string&) {
         out.game = "read_" + std::to_string(b.size());
         return true;
       }}};
  for (const bool quick : {false, true}) {
    md::IndexAsk ask;
    ask.folder = f;
    ask.readers = readers;
    ask.program = {.name = "test", .version = "1", .more = {}};
    ask.quick = quick;
    md::Metadata out;
    md::IndexTally n;
    CHECK_MSG(md::index_folder(ask, nullptr, out, n, error), error);
    CHECK(out.demos.size() == 3);
    if (out.demos.size() != 3) return;
    // The game's own reader saw the demo without the block, and the fault is told.
    CHECK(out.demos[0].filename == "damaged.known" && out.demos[0].game == "read_18");
    CHECK(md::known(out.demos[0].problems).size() == 1);
    CHECK(out.demos[1].filename == "night.mydemo" && out.demos[1].game == "mygame");
    CHECK(out.demos[2].filename == "packed.known.gz" && out.demos[2].game == "mygame");
  }
}
