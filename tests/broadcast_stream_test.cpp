// A stream over the pretend line (trial.hpp) and over real loopback TCP with TLS: every picture
// through a narrowed link, the bitrate down and back, a cut and what follows it, a refusal.
//
// ge:summary A stream through a narrowed, a cut and a hopeless link, and over real TLS on loopback
// ge:keywords broadcast stream trial narrow reconnect tls loopback bitrate test
// ge:skill replay net
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "broadcast/bitrate.hpp"
#include "broadcast/ingest_server.hpp"
#include "broadcast/stream.hpp"
#include "broadcast/trial.hpp"
#include "check.hpp"

using namespace ge::broadcast;

namespace {

int64_t lowest(const TrialResult& r) {
  int64_t low = INT64_MAX;
  for (const TrialRow& row : r.rows) low = std::min(low, row.bitrate);
  return low;
}

}  // namespace

TEST(broadcast_stream_keeps_every_picture_through_a_narrowed_link) {
  TrialOptions o;
  o.seconds = 90;
  o.line = {{0, 20'000'000}, {20'000, 2'500'000}, {50'000, 20'000'000}};
  const TrialResult r = run_trial(o);
  CHECK(r.state == StreamState::kEnded);
  CHECK((static_cast<int64_t>(r.record.pictures.size())) == (r.given));
  CHECK((r.stats.dropped_pictures) == (int64_t{0}));
  CHECK(r.in_order && r.record.goodbye && r.record.connections == 1);
  CHECK(lowest(r) < 2'400'000);        // it went under what the link had
  CHECK(r.late_ms_max < 4000);         // the viewers were never far behind
  CHECK(r.late_ms_end < 200);          // and are not at the end
  CHECK(r.stats.bitrate > 4'000'000);  // well on its way back up
  // The same run again is the same to the byte.
  CHECK(run_trial(o).record.file.bytes() == r.record.file.bytes());

  // Without the control the queue grows until the stream has to throw pictures away.
  o.steady = true;
  const TrialResult s = run_trial(o);
  CHECK(s.stats.dropped_pictures > 0 && s.late_ms_max > 2 * r.late_ms_max);
}

TEST(broadcast_stream_comes_back_after_a_cut) {
  TrialOptions o;
  o.seconds = 40;
  o.line = {{0, 20'000'000}, {10'500, 0}, {16'000, 20'000'000}};
  const TrialResult r = run_trial(o);
  CHECK(r.state == StreamState::kEnded);
  CHECK((r.record.connections) == (2));
  CHECK(r.in_order);
  CHECK(r.late_ms_end < 200);
  CHECK(r.stats.dropped_pictures > 300 && r.stats.dropped_pictures < 660);
  // What was given is accounted for: it arrived, was dropped here, or was lost with the line.
  const int64_t lost =
      r.given - r.stats.dropped_pictures - static_cast<int64_t>(r.record.pictures.size());
  CHECK(lost >= 0 && lost < 30);
}

TEST(broadcast_stream_gives_up_and_says_why) {
  TrialOptions o;
  o.seconds = 200;
  o.line = {{0, 20'000'000}, {5000, 0}};
  TrialResult r = run_trial(o);
  CHECK(r.state == StreamState::kFailed && !r.why.empty());
  // A wrong key is said once, not asked again, and never shown.
  o = {};
  o.seconds = 5;
  o.rules.key = StreamKey("the-right-key");
  r = run_trial(o);
  CHECK(r.state == StreamState::kFailed && r.record.wrong_key && r.record.connections == 0);
  CHECK(r.why.find("<key hidden>") != std::string::npos);
  CHECK(r.why.find(o.key.secret()) == std::string::npos);

  Stream s;
  std::string error;
  StreamOptions plain;
  plain.to = {false, "live.example.test", 1935, "app"};
  plain.key = StreamKey("abcd-1234");
  CHECK(!s.open(plain, nullptr, error) && error.find("rtmps://") != std::string::npos);
  plain.key = {};
  CHECK(!s.open(plain, nullptr, error) && error.find("no stream key") != std::string::npos);
}

TEST(broadcast_bitrate_backs_off_from_a_step_that_failed) {
  BitrateControl c({4'000'000, 400'000, 0});
  uint64_t sent = 0;
  int64_t now = 0;
  // A link that holds 3 Mbit/s and no more: each step up over it makes the queue grow again.
  double queue = 0;  // bits
  std::vector<int64_t> ups;
  int64_t last_ups = 0;
  for (; now < 300'000; now += 10) {
    queue += static_cast<double>(c.bitrate()) / 100;
    const double out = std::min(queue, 30'000.0);
    queue -= out;
    sent += static_cast<uint64_t>(out / 8);
    c.update(now, static_cast<int64_t>(queue / 3000), sent);
    if (c.ups() != last_ups) ups.push_back(now);
    last_ups = c.ups();
  }
  CHECK(c.downs() >= 2 && c.downs() < 20);
  CHECK(c.bitrate() > 2'000'000 && c.bitrate() < 3'400'000);
  CHECK(ups.size() > 3);
}

TEST(broadcast_stream_over_tls_on_loopback) {
  IngestRules rules;
  rules.key = StreamKey("abcd-1234-efgh");
  IngestServer server;
  std::string error;
  CHECK(server.open(rules, true, error));
  StreamOptions o;
  o.to = server.address();
  o.key = rules.key;
  ge::capture::VideoTrack v;
  v.codec = "V_AV1";
  v.width = 64;
  v.height = 64;
  v.codec_private = {0x81, 0, 0, 0};
  o.tracks.video = v;
  Stream s;
  ge::net::TlsOptions trust;
  trust.ca_pem = server.certificate();
  CHECK(s.open(o, [&] { return std::make_unique<TcpLink>(trust); }, error));
  const std::vector<uint8_t> packet(50'000, 0x5A);
  int given = 0;
  bool cut = false;
  const auto begin = std::chrono::steady_clock::now();
  int64_t now = 0;
  while (!s.over() && now < 20'000) {
    now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                begin)
              .count();
    if (given < 60 && (s.state() == StreamState::kLive || given == 0)) {
      s.video(int64_t{given} * 16, given % 10 == 0, packet);
      given++;
    }
    s.step(now);
    server.step(now);
    if (given == 30 && !cut && server.record().pictures.size() >= 20) {
      server.hang_up();  // the service drops the connection; the stream makes another
      cut = true;
    }
    if (given == 60) s.finish();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(s.state() == StreamState::kEnded);
  CHECK(cut && server.record().connections == 2);
  CHECK(server.record().goodbye);
  CHECK(server.record().pictures.size() > 40);

  // A certificate that nobody vouches for is not sent the key.
  Stream wary;
  CHECK(wary.open(o, [] { return std::make_unique<TcpLink>(); }, error));
  server.reset();
  for (int64_t t = 0; t < 900 && wary.why().empty(); t++) {
    wary.step(t);
    server.step(t);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(wary.why().find("secure connection failed") != std::string::npos);
  CHECK((server.record().connections) == (0));
}
