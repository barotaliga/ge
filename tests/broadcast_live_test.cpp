// The whole of it in one piece: a live capture's pictures and sound coded, handed to the stream on
// its own thread, sent over TLS to the lab's ingest on loopback and read back there; the settings a
// game shares; the key in none of what is kept.
//
// ge:summary A live capture streamed over TLS on loopback, the stream settings, the key kept out
// ge:keywords broadcast live-stream capture sink loopback settings stream_server test
// ge:skill replay net
#include <chrono>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "broadcast/broadcast_cfg.hpp"
#include "broadcast/ingest_server.hpp"
#include "broadcast/live_stream.hpp"
#include "capture/codecs.hpp"
#include "capture/live.hpp"
#include "capture/mkv_read.hpp"
#include "capture/platform_audio.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "lab/raster.hpp"

namespace gb = ge::broadcast;
namespace gc = ge::capture;

namespace {

constexpr int kW = 128, kH = 96;
constexpr uint64_t kMs = 1'000'000;

ge::lab::Picture picture_at(int i) {
  ge::lab::Picture p = ge::lab::create_picture(kW, kH, {20, 40, 60});
  for (int y = 20; y < 50; y++) {
    for (int x = 0; x < 24; x++) {
      const auto at = (static_cast<size_t>(y) * kW + static_cast<size_t>((x + i * 3) % kW)) * 4;
      p.rgba[at] = 230;
      p.rgba[at + 1] = static_cast<uint8_t>(i * 5);
    }
  }
  return p;
}

}  // namespace

TEST(broadcast_live_capture_reaches_the_ingest) {
  if (!gc::encoders_built()) {
    std::printf("skipped: this build has no encoders\n");
    return;
  }
  const gb::StreamKey key("abcd-1234-efgh-5678");
  gb::IngestRules rules;
  rules.key = key;
  gb::IngestServer server;
  std::string error;
  CHECK_MSG(server.open(rules, true, error), error);
  gb::LiveStreamOptions so;
  so.to = server.address();
  so.key = key;
  so.bitrate = 900'000;
  so.trust.ca_pem = server.certificate();
  gb::LiveStream stream(so);
  gc::LiveOptions lo;
  lo.width = kW;
  lo.height = kH;
  lo.fps = 30;
  lo.codec = "av1";
  lo.sound_codec = gb::sound_for(false, error);
  lo.bitrate = so.bitrate;
  lo.sink = &stream;
  lo.queue = 200;
  gc::Live live;
  uint64_t now = kMs;
  CHECK_MSG(live.open(lo, now, error), error);

  const auto begin = std::chrono::steady_clock::now();
  const auto wall = [&] {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                 begin)
        .count();
  };
  std::vector<float> tone(3200);
  int given = 0;
  // Two seconds of pictures once the stream is live, so none is given before there is a way out.
  while (wall() < 30'000 && given < 60) {
    server.step(wall());
    if (stream.status().state == gb::StreamState::kLive) {
      for (size_t i = 0; i < tone.size(); i++) {
        tone[i] = i / 2 % 96 < 48 ? 0.2f : -0.2f;
      }
      now += 1600 * 1'000'000'000ull / 48000;
      live.audio(tone.data(), 1600, now);
      ge::lab::Picture p = picture_at(given);
      CHECK(live.picture(p, live.stamp(now)));
      given++;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(given == 60);
  std::thread closing([&] {
    std::string e;
    CHECK_MSG(live.close(e), e);
    stream.close();
  });
  while (stream.status().state != gb::StreamState::kEnded && wall() < 60'000) {
    server.step(wall());
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  closing.join();
  const gb::IngestRecord& got = server.record();
  const gb::LiveStatus end = stream.status();
  CHECK_MSG(end.state == gb::StreamState::kEnded, end.why);
  CHECK(got.connections == 1 && got.goodbye);
  CHECK(got.pictures.size() == 60 && end.stats.dropped_pictures == 0);
  CHECK(!got.pictures.empty() && got.pictures[0].key && got.pictures[0].ms == 0);
  CHECK(got.sounds > 80 && got.records == 3);
  // The file kept beside it holds the same pictures.
  const std::optional<gc::ReadFile> file = gc::read_mkv(live.memory(), error);
  CHECK_MSG(file.has_value(), error);
  size_t pictures = 0;
  if (file) {
    for (const gc::ReadBlock& b : file->blocks) pictures += b.track == 1 ? 1 : 0;
  }
  CHECK(pictures == 60);
  // And neither holds the key.
  for (const std::vector<uint8_t>* v : {&got.file.bytes(), &live.memory()}) {
    const std::string text(v->begin(), v->end());
    CHECK(text.find("abcd-1234") == std::string::npos);
  }
}

TEST(broadcast_settings_never_keep_a_key) {
  ge::console::Console con;
  gb::StreamSettings s;
  gb::add_stream_cvars(con, &s);
  con.execute(
      "stream_service custom\nstream_server \"rtmps://live.example.test/app/abcd-1234-efgh\"\n");
  con.run();
  CHECK(s.server == "rtmps://live.example.test/app");
  CHECK(s.pasted == gb::StreamKey("abcd-1234-efgh"));
  CHECK(gb::stream_key_name(s) == "live.example.test");
  // An address that cannot be read is not kept either: it may hold a key, and settings are saved.
  // Unquoted, the console takes // for a comment; without a scheme it is TLS.
  con.execute("stream_server \"ftp://live.example.test/app/abcd-1234-efgh\"\n");
  con.run();
  CHECK(s.server.empty());
  con.execute("stream_server rtmps://live.example.test/app\n");
  con.run();
  CHECK(s.server.empty());
  con.execute("stream_server live.example.test/app\n");
  con.run();
  CHECK(s.server == "rtmps://live.example.test/app");

  std::string error;
  gb::StreamPlan plan;
  s.size = "1080p";
  CHECK_MSG(gb::stream_plan(s, s.pasted, plan, error), error);
  CHECK(plan.live.width == 1920 && plan.live.height == 1080);
  CHECK(plan.stream.to.host == "live.example.test" && plan.stream.bitrate == 4'500'000);
  CHECK(plan.live.bitrate == plan.stream.bitrate);
  // Twitch takes H.264 and AAC and 6 Mbit/s at most: held to it, or refused with the reason.
  s.service = "twitch";
  s.bitrate = 9000;
  error.clear();
  if (gb::stream_plan(s, s.pasted, plan, error)) {
    CHECK(plan.stream.bitrate == 6'000'000);
    CHECK(plan.live.codec == "h264" && plan.live.sound_codec == "aac");
  } else {
    CHECK(gc::platform_aac_name().empty() || gc::platform_encoder_name().empty());
    CHECK(!error.empty());
  }
  s.service = "nowhere";
  CHECK(!gb::stream_plan(s, s.pasted, plan, error) && !error.empty());
  s.service = "custom";
  for (const char* none : {"big", "", "p", "x", "720", "720px", "99999999p", "1280x", "1281x720"}) {
    s.size = none;
    CHECK_MSG(!gb::stream_plan(s, s.pasted, plan, error) && !error.empty(), none);
  }
  for (const auto& [text, w] : {std::pair("480p", 854), {"4k", 3840}, {"1600x900", 1600}}) {
    s.size = text;
    CHECK_MSG(gb::stream_plan(s, s.pasted, plan, error) && plan.live.width == w, text);
  }
}
