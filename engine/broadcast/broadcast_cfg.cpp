// The stream settings (broadcast_cfg.hpp).
//
// ge:summary The stream_ cvars, a pasted key taken out of the address, and the plan made of them
// ge:keywords stream_service stream_server stream_size stream_fps stream_bitrate plan
// ge:skill replay console
// ge:test tests/broadcast_live_test.cpp
#include "broadcast/broadcast_cfg.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string_view>
#include <system_error>
#include <utility>

#include "capture/platform_video.hpp"
#include "capture/video.hpp"

namespace ge::broadcast {

namespace con = ge::console;

namespace {

// A whole number under 100000, or -1.
int whole(std::string_view digits) {
  int n = -1;
  const auto [end, bad] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
  const bool read = bad == std::errc() && end == digits.data() + digits.size();
  return read && n < 100000 ? n : -1;
}

// WxH, or a height with a p after it: the 16:9 picture of that height, its width made even.
bool read_size(std::string_view text, int& w, int& h) {
  if (text == "4k") text = "2160p";
  if (text.ends_with('p')) {
    h = whole(text.substr(0, text.size() - 1));
    w = (h * 8 + 8) / 9 * 2;
  } else {
    const size_t by = std::min(text.find('x'), text.size());
    w = whole(text.substr(0, by));
    h = whole(text.substr(std::min(by + 1, text.size())));
  }
  return std::min(w, h) >= 64 && w <= 7680 && h <= 4320 && w % 2 == 0 && h % 2 == 0;
}

}  // namespace

void add_stream_cvars(con::Console& c, StreamSettings* out) {
  con::Cvars& cv = c.cvars();
  cv.bind({.name = "stream_service",
           .fallback = "twitch",
           .flags = con::kArchive,
           .help = "Which video service a stream goes to.",
           .kind = con::CvarKind::text,
           .values = "twitch: Twitch (the default); youtube: YouTube; custom: the address in "
                     "stream_server",
           .related = "stream_server stream_bitrate"},
          &out->service);
  cv.bind({.name = "stream_server",
           .fallback = "",
           .flags = con::kArchive,
           .help = "The address a stream goes to when stream_service is custom. Leave the stream "
                   "key out of it.",
           .kind = con::CvarKind::text,
           .values = "TEXT: \"rtmps://server/app\", in quotes; empty: none (the default)",
           .related = "stream_service"},
          &out->server);
  cv.bind({.name = "stream_size",
           .fallback = "720p",
           .flags = con::kArchive,
           .help = "The picture size of a stream.",
           .kind = con::CvarKind::text,
           .values = "TEXT: WxH, or 480p, 720p, 1080p, 1440p or 4k (720p the default)",
           .related = "stream_fps stream_bitrate"},
          &out->size);
  cv.bind({.name = "stream_fps",
           .fallback = "30",
           .flags = con::kArchive,
           .help = "How many pictures a second a stream has.",
           .min = 10,
           .max = 60,
           .values = "10..60: that many (30 the default)",
           .related = "stream_size stream_bitrate"},
          &out->fps);
  cv.bind({.name = "stream_bitrate",
           .fallback = "4500",
           .flags = con::kArchive,
           .help = "The most of your upload a stream's picture takes; it takes less by itself "
                   "while the connection is slower.",
           .min = 400,
           .max = 50000,
           .values = "400..50000: that many kilobits a second (4500 the default)",
           .related = "stream_size stream_fps"},
          &out->bitrate);
  cv.on_change("stream_server", [&c, &cv, out](const con::Cvar& v) {
    if (v.value.empty()) return;
    Ingest to;
    StreamKey key;
    std::string error;
    if (!read_ingest(v.value, to, key, error)) {
      // An address that cannot be read may still hold a key, and this setting is saved.
      cv.set("stream_server", "", con::Source::code);
      c.print("stream_server is empty again: " + error);
      return;
    }
    if (!key.empty()) out->pasted = std::move(key);
    if (v.value != to.url()) cv.set("stream_server", to.url(), con::Source::code);
  });
}

std::string stream_key_name(const StreamSettings& s) {
  if (s.service != "custom") return s.service;
  Ingest to;
  StreamKey key;
  std::string ignored;
  return read_ingest(s.server, to, key, ignored) ? to.host : std::string("custom");
}

bool stream_plan(const StreamSettings& s, const StreamKey& key, StreamPlan& out,
                 std::string& error) {
  out = {};
  const Service* known = service(s.service);
  if (!known && s.service != "custom") {
    error = "stream_service is " + s.service + ", which is no service: twitch, youtube or custom";
    return false;
  }
  if (!known && s.server.empty()) {
    error = "stream_service is custom and stream_server is empty: set it to the server's address";
    return false;
  }
  StreamKey with_address;
  if (!read_ingest(known ? known->address : std::string_view(s.server), out.stream.to, with_address,
                   error)) {
    return false;
  }
  out.stream.key = key.empty() ? with_address : key;
  const std::string sound = sound_for(known && known->aac_only, error);
  if (sound.empty()) return false;
  int w = 0, h = 0;
  if (!read_size(s.size, w, h)) {
    error = "stream_size is " + s.size + ", which is no size: 720p, 1080p or WxH";
    return false;
  }
  // H.264 is what every service takes; without an encoder for it, AV1 where it is taken.
  if (capture::platform_encoder_name().empty() && known && !known->takes_av1) {
    error =
        std::string(known->name) + " takes H.264 pictures, and this system has no encoder for them";
    return false;
  }
  const std::string codec = capture::platform_encoder_name().empty() ? "av1" : "h264";
  const auto most = std::llround(s.bitrate * 1000);
  out.stream.bitrate = known && known->most_bitrate > 0
                           ? std::min<int64_t>(most, known->most_bitrate)
                           : static_cast<int64_t>(most);
  out.live.width = w;
  out.live.height = h;
  out.live.fps = s.fps;
  out.live.bitrate = out.stream.bitrate;
  out.live.codec = codec;
  out.live.sound_codec = sound;
  out.live.audio_bitrate = static_cast<int>(out.stream.sound_bitrate);
  return true;
}

}  // namespace ge::broadcast
