// docs/ged/README.md held to the files: every example it ships is what the engine writes, and the
// document's own reader (tests/ged_document_reader.hpp, which knows nothing of engine/replay) finds
// in it what the `.json` beside it says; the document's own numbers, the smallest file and the
// sums. To write the examples anew after a meant change: GE_WRITE_EXAMPLES=1
// build/<preset>/tests/tests_replay
// --file=replay_ged_document_test, and read the difference.
//
// ge:summary Test: the .ged standard document's examples read by a reader written from it alone
// ge:keywords test ged geds document standard examples independent reader appendix coder report
// ge:keywords write-examples
// ge:skill replay testing
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "ged_document_reader.hpp"
#include "lab/raster.hpp"
#include "net/report.hpp"
#include "replay/codec.hpp"
#include "replay/commands.hpp"
#include "replay/pictures.hpp"
#include "replay/radar.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "vfs/zstd.hpp"

using namespace ge::replay;
using Raw = std::vector<uint8_t>;

namespace {

std::string path_of(const std::string& name) {
  return ge::test::root_path(("docs/ged/examples/" + name).c_str());
}

std::string text_of(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

Raw unhex(const std::string& text) {
  Raw out;
  std::string two;
  for (const char c : text)
    if (std::isxdigit(static_cast<unsigned char>(c)) != 0) {
      two += c;
      if (two.size() == 2) {
        out.push_back(static_cast<uint8_t>(std::strtoul(two.c_str(), nullptr, 16)));
        two.clear();
      }
    }
  return out;
}

std::string to_hex(const Raw& b) {
  std::string out;
  for (size_t i = 0; i < b.size(); i++) {
    constexpr const char* kDigit = "0123456789abcdef";
    out += kDigit[b[i] >> 4];
    out += kDigit[b[i] & 15];
    if (i % 32 == 31 || i + 1 == b.size()) out += '\n';
  }
  return out;
}

Raw raw(std::string_view s) { return {s.begin(), s.end()}; }

bool writing() { return std::getenv("GE_WRITE_EXAMPLES") != nullptr; }

// The example `name` is `made`, and the document's reader finds in it what its JSON says.
void hold(const std::string& name, const Raw& made) {
  const std::string found = ged_document::read(made);
  if (writing()) {
    std::ofstream(path_of(name + ".hex"), std::ios::binary) << to_hex(made);
    std::ofstream(path_of(name + ".json"), std::ios::binary) << found;
  }
  CHECK(unhex(text_of(path_of(name + ".hex"))) == made);
  CHECK(text_of(path_of(name + ".json")) == found);
}

Raw smallest() {
  StreamHeader h;
  h.game = "demo";
  h.game_version = 1;
  h.meta = {{"map", "e1"}};
  h.tracks = {{1, TrackKind::messages, TrackCodec::stored, "raw"}};
  Raw out;
  StreamWriter w;
  stream_begin(w, h, out);
  stream_add(w, 1, 0, raw("hi"));
  stream_add(w, 1, 500, raw("yo"));
  stream_end_block(w, true);
  stream_finish(w, {{"duration_ms", "1000"}});
  return out;
}

constexpr const char* kSays =
    R"({"format": "demo-metadata", "version": "1.1", "game": "example", "duration_ms": 2000, )"
    R"("maps": ["tower"], "players": [{"id": 1, "name": "anna"}, {"id": 2, "name": "bo"}], )"
    R"("matches": [{"map": "tower", "mode": "duel", "start_ms": 0, "end_ms": 2000, "end": "limit", )"
    R"("players": [{"player": 1, "score": 3}, {"player": 2, "score": 1}]}]})";

std::string report_words() {
  ge::net::MatchReport r;
  r.id = 77;
  r.game = "example";
  r.version = "1.0";
  r.server = "Example #1";
  r.address = "192.0.2.1:27500";
  r.mode = "1on1";
  r.map = "tower";
  r.start_s = 1798718400;
  r.duration_ms = 2000;
  r.columns = {"shots"};
  r.players.resize(2);
  r.players[0].name = "anna";
  r.players[0].score = r.players[0].frags = 3;
  r.players[0].deaths = 1;
  r.players[0].seconds = 2;
  r.players[0].ping_min = 12;
  r.players[0].ping_avg = 13;
  r.players[0].ping_max = 25;
  r.players[0].columns = {9};
  r.players[0].rivals = {{1, 300, 100}};
  r.players[1].name = "bo";
  r.players[1].bot = true;
  r.players[1].score = r.players[1].frags = 1;
  r.players[1].deaths = 3;
  r.players[1].seconds = 2;
  r.players[1].columns = {4};
  r.players[1].rivals = {{0, 100, 300}};
  std::string text, error;
  CHECK(ge::net::report_text(r, text, error));
  return text;
}

// The picture of the examples: made once, then taken from the committed file, since another
// machine's encoder may round a pixel otherwise.
Raw small_jpeg() {
  if (!writing()) {
    const std::vector<Picture> had = pictures_of(unhex(text_of(path_of("match.hex"))));
    return had.empty() ? Raw{} : had[0].bytes;
  }
  ge::lab::Picture p{16, 16, Raw(size_t{16} * 16 * 4, 200)};
  return make_picture(p, 0, 0, kPictureResult, "").bytes;
}

PlayerCommand command(uint32_t player, uint32_t buttons, float yaw, float forward) {
  PlayerCommand c;
  c.player = player;
  c.msec = 13;
  c.buttons = buttons;
  c.view[1] = yaw;
  c.move[0] = forward;
  return c;
}

Raw match(std::string_view who = "server", int player = -1) {
  StreamHeader h;
  h.game = "example";
  h.game_version = -2;
  h.meta = {{"map", "tower"},        {"mode", "1on1"},   {"server", "Example #1"},
            {"start", "1798718400"}, {"player", "anna"}, {"player", "bo\tred"}};
  commands_meta({std::string(who), "attack jump", "degrees: pitch down, yaw left, roll right",
                 "units a second: forward, right, up", "axe shotgun"},
                h.meta);
  h.blob = {1, 2, 3};
  h.tracks = {{1, TrackKind::state, TrackCodec::zstd, "state"},
              {4, TrackKind::commands, TrackCodec::zstd, "commands"},
              {5, TrackKind::radar, TrackCodec::stored, "radar"},
              {9, TrackKind::meta, TrackCodec::stored, "metadata"}};
  Raw out;
  StreamWriter w;
  stream_begin(w, h, out);
  for (int b = 0; b < 2; b++) {
    const int64_t t = 5000 + b * 1000;  // a server's clock
    stream_add(w, 1, t, Raw(40, static_cast<uint8_t>(b + 1)));
    CommandState state;
    commands_reset(state);
    for (int k = 0; k < 2; k++) {
      std::vector<PlayerCommand> all = {
          command(0, 1, 90.0f + static_cast<float>(k), 320), command(1, 0, -45.5f, 0),
          command(0, k == 0 ? 1u : 3u, 90.0f + static_cast<float>(k), 320)};
      all[0].weapon = all[2].weapon = 2;
      all[1].weapon = 1;
      all[2].fired = k == 0 ? 2 : 0;
      all[1].select = k == 0 ? 2 : 0;
      all[1].mouse[0] = -3;
      all[1].mouse[1] = 7;
      if (player >= 0)
        std::erase_if(all,
                      [&](const PlayerCommand& c) { return static_cast<int>(c.player) != player; });
      Raw piece;
      commands_chunk(state, all, piece);
      stream_add(w, 4, t + int64_t{13} * k, piece);
    }
    if (b == 0) {
      const RadarPlayer roster[] = {{0, "anna", ""}, {1, "bo", "red"}};
      const RadarLine lines[] = {{-500, -500, 500, -500}};
      stream_add(w, 5, t, radar_roster(roster));
      stream_add(w, 5, t, radar_outline(lines));
    }
    const RadarDot dots[] = {{0, 0, -120 + 100 * b, 40, 64},
                             {1, kRadarDead | kRadarBot, 300, -200, 192}};
    stream_add(w, 5, t + 250, radar_positions(dots));
    if (b == 1) stream_add(w, 9, t + 900, raw(kSays));
    stream_end_block(w, true);
  }
  Picture result;
  result.time_ms = 1900;
  result.match = 0;
  result.kind = kPictureResult;
  result.text = "anna 3, bo 1";
  result.width = result.height = 16;
  result.bytes = small_jpeg();
  const Raw packed = ge::vfs::zstd_pack(raw(kSays));
  stream_finish(w, {{"duration_ms", "2000"},
                    {"score", "anna\t3"},
                    {"score", "bo\t1"},
                    {"report", report_words()},
                    {"pictures", pack_pictures({&result, 1})},
                    {"metadata", std::string(packed.begin(), packed.end())}});
  return out;
}

}  // namespace

TEST(the_examples_are_what_the_document_says) {
  hold("smallest", smallest());
  const Raw whole = match();
  hold("match", whole);

  StreamReader r;
  std::string error;
  Block b;
  CHECK(read_stream_header(whole, r, error) && next_block(r, b, error));
  Raw broken(whole.begin(), whole.begin() + static_cast<ptrdiff_t>(r.at) + 60);
  hold("broken-off", broken);
  Raw damaged = whole;
  damaged[r.at + 40] ^= 1;
  hold("damaged", damaged);

  Raw night;
  series_begin(night, {{"kind", "views"},
                       {"title", "anna vs bo"},
                       {"level.0", "tower"},
                       {"view.0", "0 0 1 0 0 0 1 120"},
                       {"view.1", "0 1 1 350 12000 14 2 9"},
                       {"sync.0", "5000 6900 1000 1"},
                       {"sync.1", "5350 6100 950 2 6300 6900 800 3"}});
  CHECK(series_add(night, "anna", match("client", 0), error));
  CHECK(series_add(night, "bo", match("client", 1), error));
  hold("night", night);
}

TEST(the_smallest_file_stands_in_the_document_byte_by_byte) {
  // The table's rows are `| place | bytes | meaning |`; the middle cells put together are the file.
  std::istringstream doc(text_of(ge::test::root_path("docs/ged/README.md")));
  std::string line;
  std::string bytes;
  bool inside = false;
  while (std::getline(doc, line)) {
    if (line.rfind("| At | Bytes |", 0) == 0) {
      inside = true;
      std::getline(doc, line);
      continue;
    }
    if (inside && (line.empty() || line[0] != '|')) break;
    if (!inside) continue;
    const size_t a = line.find('`'), z = line.find('`', a + 1);
    const size_t at = static_cast<size_t>(std::strtoul(line.c_str() + 2, nullptr, 10));
    CHECK(unhex(bytes).size() == at);
    bytes += line.substr(a + 1, z - a - 1);
  }
  CHECK(unhex(bytes) == smallest());
}

// The standard is anyone's: neither the text nor an example names what this repository is or holds.
TEST(it_is_nobodys_own) {
  for (const auto& f :
       std::filesystem::recursive_directory_iterator(ge::test::root_path("docs/ged"))) {
    if (!f.is_regular_file()) continue;
    std::string text = text_of(f.path().string());
    if (f.path().extension() == ".hex") {
      const Raw b = unhex(text);
      text.assign(b.begin(), b.end());
    }
    for (char& c : text)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    for (const char* ours : {"engine", "shooter", "barotaliga", "github", "_cli", "sesv", "secli",
                             "tests/", "tools/", "ge_", "gereplay", "geseries"})
      if (text.find(ours) != std::string::npos)
        ge::test::fail(f.path().filename().string().c_str(), 0,
                       std::string("the standard names something of ours: ") + ours);
  }
}

TEST(the_documents_numbers_hold) {
  CHECK(ged_document::sum_of({}) == 0x811C9DC5u);
  CHECK(ged_document::sum_of(raw("a")) == 0xE40C292Cu);
  const Raw three_hundred = {0xAC, 0x02};
  ged_document::Part p{three_hundred};
  CHECK(p.varint() == 300);
}

TEST(appendix_a_reads_what_the_coder_writes) {
  std::vector<int32_t> all = {0, 1, -1, 2, 7, -8, 300, -70000, INT32_MAX, INT32_MIN};
  for (int32_t i = 0; i < 400; i++) all.push_back((i * i % 97 - 40) * (i % 5 == 0 ? 1000 : 1));
  Raw out;
  RangeWriter w;
  rc_begin(w, out);
  IntModel m;
  ByteModel bytes;
  Prob flag = kProbHalf;
  uint8_t before = 0;
  for (const int32_t v : all) {
    put_int(w, m, v);
    put_bit(w, flag, v < 0 ? 1 : 0);
    put_byte(w, bytes, before, static_cast<uint8_t>(v));
    before = static_cast<uint8_t>(v);
  }
  rc_end(w);

  ged_document::Coder c(out);
  ged_document::Whole whole;
  ged_document::Chance chance;
  std::vector<std::vector<ged_document::Chance>> trees(256);
  before = 0;
  size_t wrong = 0;
  for (const int32_t v : all) {
    wrong += whole.read(c) != v ? 1 : 0;
    wrong += c.bit(chance) != (v < 0 ? 1u : 0u) ? 1 : 0;
    wrong += c.tree(trees[before], 8) != static_cast<uint8_t>(v) ? 1 : 0;
    before = static_cast<uint8_t>(v);
  }
  CHECK(wrong == 0);
  CHECK(!c.in.bad);
}

TEST(appendix_a_writes_what_the_coder_writes) {
  Raw out;
  RangeWriter w;
  rc_begin(w, out);
  ged_document::CoderWriter d;
  std::vector<Prob> ours(8, kProbHalf);
  std::vector<ged_document::Chance> theirs(8);
  uint32_t dice = 1;
  for (int i = 0; i < 20000; i++) {
    dice = dice * 1664525u + 1013904223u;
    const size_t k = dice >> 29;
    const bool one = (dice >> 8) % 100 < k * 14 + 1;  // from hardly ever to nearly always
    if (i % 5 == 0) {
      put_raw(w, one ? 1u : 0u, 1);
      d.raw(one);
    } else {
      put_bit(w, ours[k], one ? 1 : 0);
      d.bit(theirs[k], one);
    }
  }
  rc_end(w);
  d.end();
  CHECK(d.out == out);
}

// § 12: a packing added later is passed over with its track; the block's others are read.
TEST(a_later_packing_is_passed_over) {
  StreamHeader h;
  h.game = "demo";
  h.tracks = {{1, TrackKind::messages, TrackCodec::stored, "raw"},
              {2, static_cast<TrackKind>(77), static_cast<TrackCodec>(9), "later"}};
  Raw out;
  StreamWriter w;
  stream_begin(w, h, out);
  stream_add(w, 1, 0, raw("hi"));
  stream_add(w, 2, 0, raw("??"));
  stream_end_block(w, true);
  stream_finish(w, {});
  StreamReader r;
  std::string error;
  Block b;
  CHECK(read_stream_header(out, r, error));
  CHECK(next_block(r, b, error));
  CHECK(b.chunks.size() == 1 && b.chunks[0].bytes == raw("hi"));
  CHECK(ged_document::read(out).find("\"complete\": true") != std::string::npos);
}
