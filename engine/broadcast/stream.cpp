// A stream to a service (stream.hpp).
//
// ge:summary Stream's definitions: the queue fed to the link, the drops, the reconnects
// ge:keywords stream send-queue in-flight drop reconnect backoff metadata
// ge:skill replay net
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/stream.hpp"

#include <algorithm>
#include <utility>

namespace ge::broadcast {

namespace {

// How much the link may hold unsent before it is given more: a few milliseconds of a stream, so
// the queue's age is read where it can be acted on.
constexpr size_t kInLink = size_t{16} * 1024;
constexpr int64_t kConnectMs = 10'000;
constexpr int64_t kFinishMs = 3000, kGoodbyeMs = 1000;
constexpr int64_t kMostWaitMs = 15'000;

bool this_machine(const std::string& host) {
  return host == "localhost" || host.starts_with("127.");
}

}  // namespace

bool Stream::open(StreamOptions o, MakeLink make, std::string& error) {
  if (o.key.empty()) {
    error = "no stream key is set for " + o.to.host;
    return false;
  }
  if (!o.to.tls && !o.allow_plain && !this_machine(o.to.host)) {
    error =
        "the address starts with rtmp://, which sends the stream key unprotected; use the "
        "service's rtmps:// address";
    return false;
  }
  if (!o.tracks.video) {
    error = "a stream needs pictures";
    return false;
  }
  video_ = flv_video(o.tracks.video->codec);
  audio_ = o.tracks.audio ? flv_audio(o.tracks.audio->codec) : FlvAudio::kNone;
  if (video_ == FlvVideo::kNone || (o.tracks.audio && audio_ == FlvAudio::kNone)) {
    error = "a stream carries H.264, HEVC or AV1 pictures with AAC or Opus sound, not " +
            (video_ == FlvVideo::kNone ? o.tracks.video->codec : o.tracks.audio->codec);
    return false;
  }
  if (!o.tracks.audio) o.bitrate.sound = 0;
  o.bitrate.least = std::min(o.bitrate.least, o.bitrate.most);
  opt_ = std::move(o);
  make_ = std::move(make);
  control_ = std::make_unique<BitrateControl>(opt_.bitrate);
  state_ = StreamState::kWaiting;
  retry_at_ = INT64_MIN;
  return true;
}

void Stream::video(int64_t ms, bool key, std::span<const uint8_t> data) {
  add({kRtmpVideo, key, ms, now_, flv_video_packet(video_, key, data)});
}

void Stream::audio(int64_t ms, std::span<const uint8_t> data) {
  if (audio_ != FlvAudio::kNone) add({kRtmpAudio, false, ms, now_, flv_audio_packet(audio_, data)});
}

void Stream::add(Item item) {
  if (over() || finishing_) return;
  const bool key = item.key;
  queue_.push_back(std::move(item));
  // With no connection only what follows the last keyframe is worth keeping.
  if (key && state_ != StreamState::kLive) drop_before(queue_.size() - 1);
}

std::optional<size_t> Stream::last_key(size_t from) const {
  for (size_t i = queue_.size(); i-- > from;) {
    if (queue_[i].key) return i;
  }
  return std::nullopt;
}

void Stream::drop_before(size_t index) {
  for (size_t i = 0; i < index; i++) {
    (queue_[i].type == kRtmpVideo ? stats_.dropped_pictures : stats_.dropped_sounds)++;
  }
  queue_.erase(queue_.begin(), queue_.begin() + static_cast<ptrdiff_t>(index));
}

void Stream::connect() {
  link_ = make_();
  client_ = std::make_unique<RtmpClient>(opt_.to, opt_.key, video_, audio_);
  control_->restart();
  started_ = false;
  since_ = now_;
  state_ = StreamState::kConnecting;
  std::string error;
  if (!link_->open(opt_.to, error)) lost(error, false);
}

void Stream::lost(const std::string& why, bool refused) {
  if (link_) {
    bytes_before_ += link_->sent();
    link_->close();
  }
  link_.reset();
  why_ = redact(why, opt_.key);
  if (finishing_) {
    if (said_goodbye_) why_.clear();  // the server closes after us, as it should
    end(StreamState::kEnded);
    return;
  }
  if (lost_at_ == INT64_MIN) lost_at_ = now_;
  if ((refused && !ever_live_) || now_ - lost_at_ >= opt_.give_up_ms) {
    end(StreamState::kFailed);
    return;
  }
  state_ = StreamState::kWaiting;
  retry_at_ = now_ + std::min<int64_t>(kMostWaitMs, int64_t{1000} << std::min(tries_, 4));
  tries_++;
  if (const auto k = last_key(0)) drop_before(*k);
}

void Stream::end(StreamState s) {
  drop_before(queue_.size());
  if (link_) {
    bytes_before_ += link_->sent();
    link_->close();
  }
  link_.reset();
  state_ = s;
}

// The connection is live: what the stream is, then the codecs' records.
void Stream::start_sending() {
  state_ = StreamState::kLive;
  since_ = now_;
  stats_.connections++;
  ever_live_ = true;
  client_->send(kRtmpData, 0, [&] {
    std::vector<uint8_t> v;
    amf_write(v, Amf::of("@setDataFrame"));
    const std::vector<uint8_t> meta =
        flv_metadata(opt_.tracks, control_->bitrate(), opt_.bitrate.sound);
    v.insert(v.end(), meta.begin(), meta.end());
    return v;
  }());
  if (opt_.tracks.video)
    client_->send(kRtmpVideo, 0, flv_video_record(video_, opt_.tracks.video->codec_private));
  if (audio_ != FlvAudio::kNone && opt_.tracks.audio) {
    client_->send(kRtmpAudio, 0, flv_audio_record(audio_, opt_.tracks.audio->codec_private));
  }
}

void Stream::feed() {
  // The queue too old: on to now.
  if (!queue_.empty() && now_ - queue_.front().came > opt_.most_queue_ms) {
    if (const auto k = last_key(1)) drop_before(*k);
  }
  if (!started_) {  // a viewer's first picture is a keyframe, the sound before it is not heard
    size_t k = 0;
    while (k < queue_.size() && !queue_[k].key) k++;
    drop_before(k);
    if (queue_.empty()) return;
    started_ = true;
    base_ms_ = queue_.front().ms;
  }
  while (!queue_.empty() && link_->unsent() < kInLink) {
    const Item& i = queue_.front();
    const int64_t ms = std::max<int64_t>(0, i.ms - base_ms_);
    client_->send(i.type, static_cast<uint32_t>(ms), i.message);
    bytes_.clear();
    client_->take(bytes_);
    link_->put(bytes_);
    (i.type == kRtmpVideo ? stats_.pictures : stats_.sounds)++;
    queue_.pop_front();
    link_->pump(now_);
  }
}

void Stream::step(int64_t now_ms) {
  now_ = now_ms;
  if (finishing_ && finishing_at_ == INT64_MIN) finishing_at_ = now_;
  if (state_ == StreamState::kWaiting) {
    if (finishing_) {
      end(StreamState::kEnded);
    } else if (now_ >= retry_at_) {
      connect();
    }
  }
  if (state_ != StreamState::kConnecting && state_ != StreamState::kLive) return;

  link_->pump(now_);
  bytes_.clear();
  link_->pull(bytes_);
  if (!bytes_.empty()) client_->put(bytes_);
  bytes_.clear();
  client_->take(bytes_);
  link_->put(bytes_);
  if (client_->state() == RtmpState::kEnded && !said_goodbye_) {
    lost(client_->why(), client_->refused());
    return;
  }
  if (link_->state() == LinkState::kDown) {
    lost(link_->why(), false);
    return;
  }
  if (state_ == StreamState::kConnecting) {
    if (client_->state() == RtmpState::kLive) {
      start_sending();
    } else if (now_ - since_ > kConnectMs) {
      lost("the service did not answer", false);
      return;
    }
  }
  if (state_ == StreamState::kLive) {
    feed();
    // Half a minute of a good connection and the next loss is a new one.
    if (tries_ > 0 && now_ - since_ > 30'000) tries_ = 0;
    if (started_ && now_ - since_ > 5000) lost_at_ = INT64_MIN;
    const int64_t age = queue_.empty() ? 0 : now_ - queue_.front().came;
    stats_.queue_ms = age;
    stats_.queue_ms_max = std::max(stats_.queue_ms_max, age);
    control_->update(now_, age, link_->sent());
  }
  link_->pump(now_);
  if (!finishing_) return;
  if (state_ == StreamState::kLive && queue_.empty() && !said_goodbye_) {
    said_goodbye_ = true;
    goodbye_at_ = now_;
    client_->finish();
    bytes_.clear();
    client_->take(bytes_);
    link_->put(bytes_);
    link_->pump(now_);
  }
  // The service hangs up when it has read the goodbye, which is how the last pictures are known to
  // have arrived; one that does not is not waited for long.
  const bool enough = said_goodbye_ && link_->unsent() == 0 && now_ - goodbye_at_ > kGoodbyeMs;
  if (enough || now_ - finishing_at_ > kFinishMs) end(StreamState::kEnded);
}

void Stream::finish() { finishing_ = true; }

StreamStats Stream::stats() const {
  StreamStats s = stats_;
  s.bytes = bytes_before_ + (link_ ? link_->sent() : 0);
  if (control_) {
    s.bitrate = control_->bitrate();
    s.throughput = control_->throughput();
    s.downs = control_->downs();
    s.ups = control_->ups();
  }
  return s;
}

}  // namespace ge::broadcast
