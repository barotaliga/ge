// The live stream's thread (live_stream.hpp).
//
// ge:summary LiveStream: packets taken under a lock, the stream stepped every few milliseconds
// ge:keywords live-stream thread hand-off step status
// ge:skill replay net
// ge:test tests/broadcast_live_test.cpp
#include "broadcast/live_stream.hpp"

#include <chrono>
#include <utility>

#include "capture/platform_audio.hpp"

namespace ge::broadcast {

namespace {

// How long the thread sleeps with nothing given: a socket's bytes wait at most this.
constexpr std::chrono::milliseconds kNap{4};

}  // namespace

bool LiveStream::begin(const capture::MatroskaOptions& tracks, std::string& error) {
  if (thread_.joinable()) {
    error = "the stream is already running";
    return false;
  }
  StreamOptions o;
  o.to = opt_.to;
  o.key = opt_.key;
  o.tracks = tracks;
  o.bitrate.most = opt_.bitrate;
  o.bitrate.sound = opt_.sound_bitrate;
  o.allow_plain = opt_.allow_plain;
  const auto link = [trust = opt_.trust] { return std::make_unique<TcpLink>(trust); };
  if (!stream_.open(std::move(o), link, error)) return false;
  closing_ = over_ = false;
  status_ = {};
  status_.state = stream_.state();
  thread_ = std::thread([this] { work(); });
  return true;
}

void LiveStream::give(Given g) {
  {
    const std::lock_guard lk(mu_);
    if (over_ || closing_) return;
    given_.push_back(std::move(g));
  }
  wake_.notify_one();
}

void LiveStream::video(int64_t ms, bool key, std::span<const uint8_t> data) {
  give({true, key, ms, {data.begin(), data.end()}});
}

void LiveStream::audio(int64_t ms, std::span<const uint8_t> data) {
  give({false, false, ms, {data.begin(), data.end()}});
}

LiveStatus LiveStream::status() const {
  const std::lock_guard lk(mu_);
  return status_;
}

void LiveStream::work() {
  const auto begin = std::chrono::steady_clock::now();
  std::vector<Given> now_given;
  for (;;) {
    bool closing = false;
    {
      std::unique_lock lk(mu_);
      wake_.wait_for(lk, kNap, [this] { return closing_ || !given_.empty(); });
      now_given.swap(given_);
      closing = closing_;
    }
    for (const Given& g : now_given) {
      if (g.picture) {
        stream_.video(g.ms, g.key, g.data);
      } else {
        stream_.audio(g.ms, g.data);
      }
    }
    now_given.clear();
    if (closing) stream_.finish();
    stream_.step(std::chrono::duration_cast<std::chrono::milliseconds>(
                     std::chrono::steady_clock::now() - begin)
                     .count());
    bitrate_.store(stream_.bitrate(), std::memory_order_relaxed);
    {
      const std::lock_guard lk(mu_);
      status_.state = stream_.state();
      status_.why = stream_.why();
      status_.stats = stream_.stats();
      over_ = stream_.over();
      if (over_) {
        given_.clear();
        return;
      }
    }
    if (closing) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}

void LiveStream::close() {
  if (!thread_.joinable()) return;
  {
    const std::lock_guard lk(mu_);
    closing_ = true;
  }
  wake_.notify_one();
  thread_.join();
}

std::string sound_for(bool aac_only, std::string& error) {
  if (!capture::platform_aac_name().empty()) return "aac";
  if (!aac_only) return "opus";
  error = "this service takes AAC sound, and this system has no encoder for it";
  return "";
}

}  // namespace ge::broadcast
