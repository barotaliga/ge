// The stream's bitrate (bitrate.hpp).
//
// ge:summary The bitrate controller: the last second's throughput, the step down, the step up
// ge:keywords bitrate throughput window step-down step-up patience
// ge:skill replay
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/bitrate.hpp"

#include <algorithm>

namespace ge::broadcast {

namespace {

constexpr int64_t kWindowMs = 1000;
constexpr int64_t kOld = 500, kVeryOld = 2000, kShort = 100;
constexpr int64_t kHoldMs = 1000;
constexpr int64_t kPatienceMs = 5000, kMostPatienceMs = 60'000;
constexpr int64_t kProbationMs = 10'000;
constexpr int64_t kStepUp = 8, kMostStepUp = 30;  // per cent

}  // namespace

void BitrateControl::restart() {
  samples_.clear();
  throughput_ = 0;
  hold_until_ = INT64_MIN;
  calm_since_ = INT64_MIN;
  queue_then_ = 0;
}

void BitrateControl::measure(int64_t now_ms, uint64_t sent_bytes) {
  samples_.push_back({now_ms, sent_bytes});
  // One sample at or before the window's start stays, so the whole second is measured.
  while (samples_.size() > 2 && samples_[1].ms <= now_ms - kWindowMs) samples_.pop_front();
  const int64_t span = now_ms - samples_.front().ms;
  if (span > 0) {
    throughput_ = static_cast<int64_t>(sent_bytes - samples_.front().bytes) * 8000 / span;
  }
}

int64_t BitrateControl::update(int64_t now_ms, int64_t queue_ms, uint64_t sent_bytes) {
  measure(now_ms, sent_bytes);
  if (queue_ms >= kShort) {
    calm_since_ = INT64_MIN;
  } else if (calm_since_ == INT64_MIN) {
    calm_since_ = now_ms;
  }
  if (queue_ms > kOld) {
    // A queue already draining is not helped by less still.
    const bool draining = queue_ms < queue_then_;
    if (now_ms < hold_until_ || (draining && queue_ms < kVeryOld)) return now_;
    queue_then_ = queue_ms;
    const int64_t share = queue_ms > kVeryOld ? 60 : 85;
    const int64_t carried = throughput_ * share / 100 - range_.sound;
    const int64_t next = std::max(range_.least, std::min(now_ * share / 100, carried));
    queue_then_ = 0;
    if (raised_at_ != INT64_MIN && now_ms - raised_at_ < kProbationMs) {
      patience_ms_ = std::min(kMostPatienceMs, patience_ms_ * 2);
    }
    raised_at_ = INT64_MIN;
    step_up_ = kStepUp;
    if (next < now_) downs_++;
    now_ = std::min(now_, next);
    hold_until_ = now_ms + kHoldMs;
    return now_;
  }
  queue_then_ = 0;
  if (raised_at_ != INT64_MIN && now_ms - raised_at_ >= kProbationMs && now_ < range_.most) {
    patience_ms_ = std::max(kPatienceMs, patience_ms_ / 2);  // the last step up held
    raised_at_ = INT64_MIN;
  }
  if (now_ < range_.most && calm_since_ != INT64_MIN && now_ms - calm_since_ >= patience_ms_) {
    now_ = std::min(range_.most, now_ + std::max<int64_t>(now_ * step_up_ / 100, 1));
    step_up_ = std::min(kMostStepUp, step_up_ * 2);
    ups_++;
    raised_at_ = now_ms;
    calm_since_ = now_ms;
  }
  return now_;
}

}  // namespace ge::broadcast
