// A recording still being written handed to TV as a replay file that grows
// (engine/tv/growing_file.hpp): the header, blocks of a second, the bytes back whole from a
// growing or a finished file, the trailer, and the fresh bytes for a node.
//
// ge:summary Tests: a growing replay file: header, second blocks, bytes back whole, trailer, fresh
// ge:keywords test tv growing-file live recording block trailer fresh
// ge:skill replay testing
// ge:test tests/tv_growing_file_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "tv/growing_file.hpp"

namespace gt = ge::tv;
namespace rp = ge::replay;

namespace {

std::vector<uint8_t> bytes_of(const std::string& text) { return {text.begin(), text.end()}; }

// Every block a reader finds in `file`, its recording bytes joined, and each block's time and mark.
struct ReadBack {
  rp::StreamHeader header;
  std::vector<uint8_t> joined;
  std::vector<int64_t> times;
  std::vector<bool> keys;
  bool opened{false};
};

ReadBack read_back(std::span<const uint8_t> file) {
  ReadBack back;
  rp::StreamReader reader;
  std::string error;
  back.opened = rp::read_stream_header(file, reader, error);
  if (!back.opened) return back;
  back.header = reader.header;
  rp::Block block;
  while (rp::next_block(reader, block, error)) {
    back.times.push_back(block.time_ms);
    back.keys.push_back(block.keyframe);
    for (const rp::Chunk& c : block.chunks)
      back.joined.insert(back.joined.end(), c.bytes.begin(), c.bytes.end());
  }
  return back;
}

std::string meta_of(const rp::Meta& meta, const std::string& key) {
  for (const auto& [k, v] : meta) {
    if (k == key) return v;
  }
  return "?";
}

// One frame of recording a tenth of a second, from a clock starting at 5000 ms.
void feed(gt::GrowingFile& f, int frames, std::string& sent, int first = 0) {
  for (int i = first; i < first + frames; ++i) {
    const std::string piece = "frame" + std::to_string(i) + ";";
    sent += piece;
    f.append(bytes_of(piece));
    f.clock(5000 + 100 * (i + 1));
  }
}

}  // namespace

TEST(the_header_says_live_bytes_on_the_recording_track) {
  gt::GrowingFile f;
  f.start("quake", {{"map", "dm2"}});
  const ReadBack back = read_back(f.output());
  CHECK(back.opened && back.header.game == "quake");
  const rp::Meta want{
      {"format", "bytes"}, {"bytes", "0"}, {"keyframe_seconds", "0"}, {"map", "dm2"}};
  CHECK(back.header.meta == want);
  CHECK(back.header.tracks.size() == 1 && back.header.tracks[0].id == gt::kRawStreamTrack &&
        back.header.tracks[0].kind == rp::TrackKind::messages &&
        back.header.tracks[0].name == "recording");
}

TEST(a_growing_file_gives_back_every_second_closed_so_far) {
  gt::GrowingFile f;
  f.start("quake");
  std::string sent;
  feed(f, 25, sent);  // 2.4 s after the first stamp: two seconds closed, the rest still open
  const ReadBack back = read_back(f.output());
  CHECK(f.blocks() == 2 && back.times == std::vector<int64_t>({0, 1000}));
  CHECK(back.keys == std::vector<bool>({true, false}));  // a reader may enter at block zero alone
  CHECK(back.joined.size() < sent.size());
  CHECK(std::string(back.joined.begin(), back.joined.end()) == sent.substr(0, back.joined.size()));
}

TEST(a_finished_file_gives_back_the_whole_recording_and_its_size) {
  gt::GrowingFile f;
  f.start("quake");
  std::string sent;
  feed(f, 25, sent);
  f.finish({{"winner", "ranger"}});
  f.append(bytes_of("late"));  // nothing is taken after the end
  const ReadBack back = read_back(f.output());
  CHECK(f.ended() && std::string(back.joined.begin(), back.joined.end()) == sent);
  const std::optional<rp::Trailer> tail = rp::read_trailer(f.output());
  CHECK(tail.has_value());
  if (tail.has_value()) {
    CHECK(meta_of(tail->meta, "duration_ms") == "2400");
    CHECK(meta_of(tail->meta, "recording_bytes") == std::to_string(sent.size()));
    CHECK(meta_of(tail->meta, "winner") == "ranger");
  }
}

TEST(a_node_gets_each_byte_once_in_order) {
  gt::GrowingFile f;
  f.start("quake");
  std::vector<uint8_t> handed;
  const auto take = [&f, &handed] {
    const std::span<const uint8_t> got = f.fresh();
    handed.insert(handed.end(), got.begin(), got.end());
    return got.size();
  };
  CHECK(take() > 0);  // the header
  std::string sent;
  feed(f, 5, sent);
  CHECK(take() == 0);  // nothing closed within the first second
  feed(f, 10, sent, 5);
  CHECK(take() > 0);
  f.finish();
  take();
  CHECK(handed == f.output() && f.fresh().empty());
}

TEST(starting_again_forgets_the_last_broadcast) {
  gt::GrowingFile f;
  f.start("quake");
  std::string sent;
  feed(f, 15, sent);
  f.finish();
  f.start("quake2");
  CHECK(!f.ended() && f.blocks() == 0 && f.recording_bytes() == 0);
  CHECK(read_back(f.output()).header.game == "quake2" && f.fresh().size() == f.output().size());
}
