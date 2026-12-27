// THE BITRATE UNDER A CHANGING LINK (docs/replays.md § Broadcasting to a video service). An upload
// has no spare second: when the link narrows below the stream, what is not sent waits, and the
// viewers fall behind by as much. The one thing read is THE QUEUE'S AGE, how long the oldest
// message has waited, since it says the same on every link, whatever its delay or its speed:
//
//   older than 0.5 s   the pictures' rate steps down at once, to 85 % of what the link has really
//                      carried this last second (less the sound's), and is held a second, so the
//                      encoder's next pictures are small before it is judged again; a queue that
//                      is draining by then is left to. Past 2 s it steps to 60 %
//   under 0.1 s for 5 s   8 % more, then 16 and 30 as each step holds, up to the player's own
//                      setting. A step up that made the queue grow again within 10 s doubles the
//                      wait before the next one (to a minute), so a stream that has found its
//                      link does not saw at its edge
//
// Integers over the caller's clock: a run repeats to the bit.
//
// ge:summary The stream's bitrate stepped down on a growing send queue and back up when it is gone
// ge:keywords bitrate congestion send-queue queue-age throughput backoff adaptive broadcast
// ge:skill replay
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstdint>
#include <deque>

namespace ge::broadcast {

struct BitrateRange {
  int64_t most = 6'000'000;  // the player's setting, bits a second for the pictures
  int64_t least = 400'000;
  int64_t sound = 128'000;  // the sound's, which never gives way
};

class BitrateControl {
 public:
  explicit BitrateControl(const BitrateRange& r) : range_(r), now_(r.most) {}

  // Once a step: the queue's age and every byte the link has taken since it opened. The bitrate
  // the pictures are to have from here.
  int64_t update(int64_t now_ms, int64_t queue_ms, uint64_t sent_bytes);
  // A new connection: what the old link carried says nothing of this one, the rate stays.
  void restart();

  int64_t bitrate() const { return now_; }
  int64_t downs() const { return downs_; }
  int64_t ups() const { return ups_; }
  // Bits a second the link carried over the last second.
  int64_t throughput() const { return throughput_; }

 private:
  void measure(int64_t now_ms, uint64_t sent_bytes);

  struct Sample {
    int64_t ms;
    uint64_t bytes;
  };
  BitrateRange range_;
  int64_t now_;
  std::deque<Sample> samples_;
  int64_t throughput_ = 0;
  int64_t hold_until_ = INT64_MIN;
  int64_t calm_since_ = INT64_MIN;  // the queue short since here
  int64_t raised_at_ = INT64_MIN;
  int64_t queue_then_ = 0;  // the queue's age at the last step down
  int64_t patience_ms_ = 5000;
  int64_t step_up_ = 8;  // per cent
  int64_t downs_ = 0, ups_ = 0;
};

}  // namespace ge::broadcast
