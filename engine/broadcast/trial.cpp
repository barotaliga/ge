// A stream on trial (trial.hpp).
//
// ge:summary The pretend camera and line, stepped a millisecond at a time against the ingest
// ge:keywords trial simulated link token-bucket camera packets
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/trial.hpp"

#include <algorithm>
#include <deque>
#include <memory>
#include <utility>

#include "core/prng.hpp"

namespace ge::broadcast {

namespace {

// The line and the ingest behind it: the line outlives the links that use it.
struct Line {
  const TrialOptions& o;
  IngestRecord& record;
  int64_t rate = 0;
  int64_t now = 0;

  void at(int64_t ms) {
    now = ms;
    for (const LineChange& c : o.line) {
      if (c.from_ms <= ms) rate = c.rate;
    }
  }
};

class PretendLink final : public Link {
 public:
  explicit PretendLink(Line& line) : line_(line), ingest_(line.o.rules, line.record) {}

  bool open(const Ingest& /*to*/, std::string& error) override {
    if (line_.rate == 0) {
      error = "no connection to the pretend server";
      return false;
    }
    last_ = line_.now;
    state_ = LinkState::kUp;
    return true;
  }

  void pump(int64_t now_ms) override {
    if (state_ != LinkState::kUp) return;
    if (line_.rate == 0) {
      state_ = LinkState::kDown;
      return;
    }
    // The line takes what its buffer has room for, and carries it at its rate.
    const size_t room = line_.o.line_buffer - std::min(line_.o.line_buffer, buffer_.size());
    const size_t n = std::min(room, waiting_.size());
    buffer_.insert(buffer_.end(), waiting_.begin(), waiting_.begin() + static_cast<ptrdiff_t>(n));
    waiting_.erase(waiting_.begin(), waiting_.begin() + static_cast<ptrdiff_t>(n));
    sent_ += n;
    if (now_ms > last_) {
      credit_ += line_.rate * (now_ms - last_);
      last_ = now_ms;
      const size_t carried = std::min(buffer_.size(), static_cast<size_t>(credit_ / 8000));
      credit_ -= static_cast<int64_t>(carried) * 8000;
      if (carried > 0) {
        there_.push_back({now_ms + line_.o.delay_ms,
                          {buffer_.begin(), buffer_.begin() + static_cast<ptrdiff_t>(carried)}});
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<ptrdiff_t>(carried));
      }
      // An idle line saves nothing up.
      if (buffer_.empty()) credit_ = 0;
    }
    while (!there_.empty() && there_.front().at <= now_ms) {
      ingest_.put(there_.front().bytes, now_ms);
      there_.pop_front();
      Piece back{now_ms + line_.o.delay_ms, {}};
      ingest_.take(back.bytes);
      if (!back.bytes.empty()) back_.push_back(std::move(back));
    }
    while (!back_.empty() && back_.front().at <= now_ms) {
      in_.insert(in_.end(), back_.front().bytes.begin(), back_.front().bytes.end());
      back_.pop_front();
    }
    if (ingest_.closing() && back_.empty()) state_ = LinkState::kDown;
  }

  LinkState state() const override { return state_; }
  std::string why() const override { return "the connection was lost"; }
  void put(std::span<const uint8_t> bytes) override {
    waiting_.insert(waiting_.end(), bytes.begin(), bytes.end());
  }
  void pull(std::vector<uint8_t>& into) override {
    into.insert(into.end(), in_.begin(), in_.end());
    in_.clear();
  }
  size_t unsent() const override { return waiting_.size(); }
  uint64_t sent() const override { return sent_; }
  void close() override { state_ = LinkState::kDown; }

 private:
  struct Piece {
    int64_t at = 0;
    std::vector<uint8_t> bytes;
  };
  Line& line_;
  LabIngest ingest_;
  LinkState state_ = LinkState::kDown;
  std::vector<uint8_t> waiting_, buffer_, in_;
  std::deque<Piece> there_, back_;
  uint64_t sent_ = 0;
  int64_t credit_ = 0;  // bit-milliseconds carried and not yet a whole byte
  int64_t last_ = 0;
};

capture::MatroskaOptions tracks_of(const TrialOptions& o) {
  capture::MatroskaOptions m;
  capture::VideoTrack v;
  v.codec = "V_MPEG4/ISO/AVC";
  v.width = 1280;
  v.height = 720;
  v.fps = o.fps;
  v.codec_private = {1, 0x64, 0, 0x1f, 0xff, 0xe0, 0};
  capture::AudioTrack a;
  a.codec = "A_AAC";
  a.bits = 0;
  a.codec_private = {0x11, 0x90};
  m.video = v;
  m.audio = a;
  return m;
}

}  // namespace

TrialResult run_trial(const TrialOptions& o) {
  TrialResult r;
  Line line{o, r.record};
  Stream stream;
  StreamOptions so;
  so.to = {true, "ingest.test", 443, "app"};
  so.key = o.key;
  so.tracks = tracks_of(o);
  so.bitrate.most = o.bitrate;
  if (o.steady) so.bitrate.least = o.bitrate;
  line.at(0);
  if (!stream.open(so, [&] { return std::make_unique<PretendLink>(line); }, r.why)) {
    r.state = StreamState::kFailed;
    return r;
  }
  core::Rng rng{o.seed};
  const auto per_key = static_cast<int64_t>(2 * o.fps);
  std::vector<uint8_t> packet;
  std::vector<int64_t> made;  // each picture's time
  int64_t sounds = 0, next_sound = 0;
  const auto size_of = [&](bool key) {
    // Over two seconds the sizes make the bitrate: one keyframe of six shares, the rest of one.
    const double share = static_cast<double>(stream.bitrate()) / 8.0 / o.fps *
                         static_cast<double>(per_key) / static_cast<double>(per_key + 5);
    const double size = share * (key ? 6.0 : 0.6 + 0.8 * core::next(rng));
    return std::max<size_t>(16, static_cast<size_t>(size));
  };
  const auto step = [&](int64_t now) {
    line.at(now);
    stream.step(now);
  };
  const int64_t length = o.seconds * 1000;
  int64_t now = 0;
  for (; now < length && !stream.over(); now++) {
    step(now);
    const auto due = static_cast<int64_t>(static_cast<double>(r.given) * 1000.0 / o.fps);
    if (now >= due) {
      const bool key = r.given % per_key == 0;
      packet.assign(size_of(key), static_cast<uint8_t>(r.given));
      stream.video(now, key, packet);
      made.push_back(now);
      r.given++;
    }
    if (now >= next_sound) {
      packet.assign(static_cast<size_t>(so.bitrate.sound * 1024 / 48000 / 8), 7);
      stream.audio(now, packet);
      sounds++;
      next_sound = sounds * 1024 * 1000 / 48000;
    }
    if (now % 1000 == 999) {
      const StreamStats s = stream.stats();
      r.rows.push_back({now + 1, line.rate, s.bitrate, s.throughput, s.queue_ms, stream.state()});
    }
  }
  stream.finish();
  for (; now < length + 5000 && !stream.over(); now++) step(now);
  r.stats = stream.stats();
  r.state = stream.state();
  if (r.why.empty()) r.why = stream.why();

  // The ingest sees each connection's time from 0, which is the time of the keyframe it began
  // with: that is the only thing that says when its pictures were made.
  int connection = 0;
  int64_t before = -1, base = 0;
  size_t next_made = 0;
  const int64_t last_second = r.record.pictures.empty() ? 0 : r.record.pictures.back().at_ms - 1000;
  for (const IngestRecord::Picture& p : r.record.pictures) {
    if (p.connection != connection) {
      connection = p.connection;
      if (!p.key || p.ms != 0) r.in_order = false;
      before = -1;
      // The keyframe before its arrival that a new connection starts with: the latest one made.
      while (next_made + 1 < made.size() && made[next_made + 1] <= p.at_ms - o.delay_ms)
        next_made++;
      base = made[next_made / static_cast<size_t>(per_key) * static_cast<size_t>(per_key)];
    }
    if (p.ms <= before) r.in_order = false;
    before = p.ms;
    const int64_t late = p.at_ms - (base + p.ms);
    r.late_ms_max = std::max(r.late_ms_max, late);
    if (p.at_ms >= last_second) r.late_ms_end = std::max(r.late_ms_end, late);
  }
  return r;
}

}  // namespace ge::broadcast
