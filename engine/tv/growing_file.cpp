// A recording still being written, as a replay file that grows (growing_file.hpp).
//
// ge:summary A growing replay file of a recording: header, blocks of a second, trailer, fresh bytes
// ge:keywords tv growing-file live recording block trailer fresh
// ge:skill replay net
// ge:test tests/tv_growing_file_test.cpp
#include "tv/growing_file.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace ge::tv {

namespace {

// What the header's meta opens with for game bytes still coming: raw, size unknown, no stride.
constexpr std::array<std::array<const char*, 2>, 3> kLiveMeta{
    {{"format", "bytes"}, {"bytes", "0"}, {"keyframe_seconds", "0"}}};

replay::StreamHeader live_header(std::string_view game, const replay::Meta& extra) {
  replay::StreamHeader h;
  h.tracks.resize(1);
  h.tracks[0].id = kRawStreamTrack;
  h.tracks[0].kind = replay::TrackKind::messages;
  h.tracks[0].name = "recording";  // the codec stays the header's zstd
  for (const auto& [key, value] : kLiveMeta) h.meta.emplace_back(key, value);
  std::ranges::copy(extra, std::back_inserter(h.meta));
  h.game = game;
  return h;
}

}  // namespace

void GrowingFile::start(std::string_view game, const replay::Meta& extra) {
  out_.clear();
  second_.clear();
  origin_ms_.reset();
  handed_ = 0;
  blocks_ = total_ = 0;
  block_from_ms_ = elapsed_ms_ = 0;
  ended_ = false;
  writer_ = {};
  replay::stream_begin(writer_, live_header(game, extra), out_);
}

void GrowingFile::append(std::span<const uint8_t> bytes) {
  if (ended_) return;
  second_.insert(second_.end(), bytes.begin(), bytes.end());
  total_ += static_cast<int64_t>(bytes.size());
}

void GrowingFile::clock(int64_t now_ms) {
  if (ended_) return;
  if (!origin_ms_.has_value()) origin_ms_ = now_ms;
  elapsed_ms_ = now_ms - *origin_ms_;
  if (elapsed_ms_ - block_from_ms_ < kGrowingBlockMs) return;
  seal_second();
  block_from_ms_ = elapsed_ms_;
}

void GrowingFile::seal_second() {
  if (second_.empty()) return;
  replay::stream_add(writer_, kRawStreamTrack, block_from_ms_, second_);
  replay::stream_end_block(writer_, blocks_ == 0);
  second_.clear();
  ++blocks_;
}

void GrowingFile::finish(const replay::Meta& extra) {
  if (ended_) return;
  ended_ = true;
  seal_second();
  replay::Meta tail = extra;
  tail.insert(tail.begin(), {{"duration_ms", std::to_string(elapsed_ms_)},
                             {"recording_bytes", std::to_string(total_)}});
  replay::stream_finish(writer_, tail);
}

std::span<const uint8_t> GrowingFile::fresh() {
  const std::span<const uint8_t> unseen = std::span<const uint8_t>(out_).subspan(handed_);
  handed_ = out_.size();
  return unseen;
}

}  // namespace ge::tv
