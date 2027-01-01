// games/shooters_edge/client/window/window_stream and stream_picture: the window's stream from the
// START press to the end against the lab's ingest on loopback, no service contacted: frames of a
// colour scaled on the GPU and read back reach the server with the sound; the LIVE light drawn on
// the frame after is in none of them; the key is in no setting, no line and nothing sent; a refused
// key ends the stream with the reason; the page's own calls keep, load and forget a key.
//
// ge:summary Test: the window streamed over loopback, the light unseen by viewers, the key kept out
// ge:keywords test window-stream live-stream loopback ingest live-light key-store letterbox
// ge:skill replay testing shooter
#include <chrono>
#include <cstdio>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "broadcast/flv.hpp"
#include "broadcast/ingest_server.hpp"
#include "capture/codecs.hpp"
#include "capture/video.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "shooters_edge/client/window/stream_picture.hpp"
#include "shooters_edge/client/window/window_stream.hpp"

namespace cl = shooters_edge::client;
namespace gb = ge::broadcast;
namespace gc = ge::capture;
namespace gg = ge::gpu;
using State = cl::WindowStream::State;

namespace {

constexpr const char* kKey = "live_4711_AbCdEf-secret";
// The piece of it looked for: never digits alone, which the server's own port may hold (47110).
constexpr const char* kKeyPiece = "_4711_";
constexpr uint32_t kW = 1000, kH = 500;  // twice as wide as high: bars above and below at 16:9

uint64_t now() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count());
}

// A window's frame as the surface has it: BGRA, blue all over, a green left half.
void draw_frame(gg::Device& d, const gg::Target& t) {
  std::vector<uint8_t> px(size_t{kW} * kH * 4);
  for (size_t i = 0; i < px.size(); i += 4) {
    const bool left = i / 4 % kW < kW / 2;
    px[i] = left ? 0 : 200;
    px[i + 1] = left ? 180 : 0;
    px[i + 2] = 0;
    px[i + 3] = 255;
  }
  wgpu::TexelCopyTextureInfo to{};
  to.texture = t.texture;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kW * 4;
  layout.rowsPerImage = kH;
  const wgpu::Extent3D size{kW, kH, 1};
  d.queue.WriteTexture(&to, px.data(), px.size(), &layout, &size);
}

gg::Target window_target(gg::Device& d) {
  gg::Target t;
  t.name = "window";
  t.texture =
      ge::render::make_texture(d, "window", kW, kH, 1, wgpu::TextureFormat::BGRA8Unorm,
                               wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc |
                                   wgpu::TextureUsage::CopyDst);
  t.view = t.texture.CreateView();
  t.format = wgpu::TextureFormat::BGRA8Unorm;
  t.width = kW;
  t.height = kH;
  return t;
}

struct Playing {
  ge::console::Console con;
  cl::WindowStream stream{gb::memory_key_store()};
  cl::StreamPicture picture;
  gb::IngestServer server;
  std::vector<std::string> lines;
  std::vector<float> tone = std::vector<float>(960, 0.1f);
  uint64_t begun = now();

  bool open(const std::string& key) {
    gb::IngestRules rules;
    rules.key = gb::StreamKey(key);
    std::string error;
    CHECK_MSG(server.open(rules, true, error), error);
    ge::net::TlsOptions trust;
    trust.ca_pem = server.certificate();
    stream.trust(trust);
    stream.add_settings(con);
    con.execute("stream_service custom; stream_size 320x180; stream_bitrate 1500");
    con.execute("stream_server \"" + server.address().url() + "\"");
    con.run();
    return error.empty();
  }
  int64_t ms() const { return static_cast<int64_t>((now() - begun) / 1'000'000); }
  void step() {
    server.step(ms());
    for (std::string& l : stream.frame(now())) lines.push_back(std::move(l));
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  template <class Done>
  void until(Done done) {
    while (!done() && ms() < 40'000) step();
  }
  bool told(std::string_view text) const {
    for (const std::string& l : lines)
      if (l.find(text) != std::string::npos) return true;
    for (const ge::console::Cvar* v : con.cvars().sorted())
      if (v->value.find(text) != std::string::npos) return true;
    return stream.says().find(text) != std::string::npos;
  }
};

// The pictures of an FLV file and the codec's record in front of them: a 9 byte header, then tags
// of type, size, time and stream, each with the size before it said again after.
struct Film {
  gb::FlvTag record;
  std::vector<gb::FlvTag> pictures;
};
Film film_of(const std::vector<uint8_t>& file) {
  Film out;
  for (size_t p = 13; p + 11 <= file.size();) {
    const size_t n = size_t{file[p + 1]} << 16 | size_t{file[p + 2]} << 8 | file[p + 3];
    if (p + 11 + n > file.size()) break;
    gb::FlvTag tag;
    if (file[p] == 9 && gb::read_flv_video(std::span(file).subspan(p + 11, n), tag)) {
      if (tag.record)
        out.record = tag;
      else
        out.pictures.push_back(tag);
    }
    p += 11 + n + 4;
  }
  return out;
}

// The luma and chroma of a decoded picture at x, y.
struct Yuv {
  int y, u, v;
};
Yuv at(const std::vector<uint8_t>& i420, size_t w, size_t h, size_t x, size_t y) {
  const size_t c = w * h;
  const size_t half = y / 2 * (w / 2) + x / 2;
  return {i420[y * w + x], i420[c + half], i420[c + c / 4 + half]};
}

}  // namespace

TEST(a_frame_fits_the_picture_whole) {
  const cl::StreamFit wide = cl::stream_fit(1000, 500, 320, 180);
  CHECK(wide.width == 320 && wide.height == 160 && wide.x == 0 && wide.y == 10);
  CHECK(wide.taps == 2);
  CHECK(cl::stream_fit(2560, 1440, 1280, 720).taps == 1);
  const cl::StreamFit tall = cl::stream_fit(640, 480, 1280, 720);
  CHECK(tall.width == 960 && tall.height == 720 && tall.x == 160 && tall.taps == 1);
}

TEST(the_window_reaches_the_server_and_the_light_does_not) {
  auto d = ge::test::test_device();
  if (!d) return;
  if (!gc::encoders_built()) {
    ge::test::skip("this build has no encoders");
    return;
  }
  const gg::Target window = window_target(*d);
  {
    Playing p;
    if (!p.open(kKey)) return;
    const shooters_edge::menu::StreamDesk desk = p.stream.desk();
    CHECK(!p.stream.start(now()));  // no key yet
    CHECK(p.stream.says().find("key") != std::string::npos);
    desk.keep(kKey);
    desk.look();
    CHECK(desk.view().key_kept);
    CHECK_MSG(p.stream.start(now()), p.stream.says());
    CHECK(p.stream.light(now()).hue == cl::StreamLight::Hue::waiting);
    int frames = 0;
    const auto play = [&] {
      draw_frame(*d, window);
      p.stream.heard(p.tone.data(), 480, now());
      p.picture.take(*d, p.stream, window, now());
      p.picture.light(*d, p.stream, window, now());
      frames++;
      p.step();
    };
    while (p.ms() < 40'000 && p.server.record().pictures.size() < 25) play();
    CHECK_MSG(p.stream.state() == State::live, p.stream.says());
    CHECK(p.stream.light(now()).words == "LIVE");
    // The player's own frame has the light at its top.
    const gg::Image seen = gg::read_now(*d, window);
    int lit = 0;
    for (size_t i = 0; i < size_t{kW} * 40 * 4; i += 4) lit += seen.rgba[i] > 200 ? 1 : 0;
    CHECK(lit > 20);
    p.con.execute("stream_stop");
    p.con.run();
    CHECK(p.stream.state() == State::ending);
    p.until([&] { return p.stream.state() == State::off; });
    CHECK(p.stream.state() == State::off && p.stream.says() == "The stream has ended.");
    const gb::IngestRecord& got = p.server.record();
    CHECK(got.goodbye && got.pictures.size() >= 25 && got.sounds > 10);
    std::string error;
    // The system's own H.264 where it has an encoder (a Mac, Windows), else our AV1: the decoder is
    // the one the stream's record asks for.
    const Film film = film_of(got.file.bytes());
    const std::string_view codec =
        film.record.video == gb::FlvVideo::kAv1 ? "V_AV1" : "V_MPEG4/ISO/AVC";
    gc::VideoDecoder decoder;
    int decoded = 0;
    bool bars = true, colours = true, dark = true;
    CHECK(film.record.record && film.pictures.size() == got.pictures.size());
    CHECK_MSG(decoder.open(codec, film.record.data, 320, 180, error), error);
    for (const gb::FlvTag& tag : film.pictures) {
      std::vector<uint8_t> i420;
      int w = 0, h = 0;
      bool whole = false;
      if (!decoder.decode(tag.data, i420, w, h, whole, error) || !whole) continue;
      decoded++;
      if (w != 320 || h != 180) {
        colours = false;
        continue;
      }
      bars = bars && at(i420, 320, 180, 160, 3).y < 30 && at(i420, 320, 180, 160, 176).y < 30;
      const Yuv green = at(i420, 320, 180, 80, 90), blue = at(i420, 320, 180, 240, 90);
      colours = colours && green.y > 90 && green.u < 90 && blue.u > 170 && blue.y < 60;
      // Where the light is on the player's own frame, only the frame's two colours: no red.
      for (size_t x = 110; x < 210; x += 2)
        for (size_t y = 12; y < 26; y += 2) dark = dark && at(i420, 320, 180, x, y).v < 140;
    }
    CHECK_MSG(decoded >= 25, std::to_string(decoded) + " " + std::string(codec) + " " + error);
    CHECK(bars);
    CHECK(colours);
    CHECK(dark);
    // The key is in nothing kept, said or sent with the pictures.
    CHECK(!p.told(kKeyPiece));
    const std::vector<uint8_t>& bytes = got.file.bytes();
    CHECK(std::string(bytes.begin(), bytes.end()).find(kKeyPiece) == std::string::npos);
    desk.forget();
    CHECK(!desk.view().key_kept);
    CHECK(!p.stream.start(now()));
  }
}

TEST(a_refused_key_ends_the_stream_with_the_reason) {
  if (!gc::encoders_built()) return;
  Playing p;
  if (!p.open("another-key")) return;
  p.stream.desk().keep(kKey);
  CHECK_MSG(p.stream.start(now()), p.stream.says());
  p.until([&] { return p.stream.state() == State::off; });
  CHECK(p.stream.says().starts_with("The stream stopped: "));
  CHECK(p.stream.light(now()).hue == cl::StreamLight::Hue::stopped);
  CHECK(!p.told(kKeyPiece));
  std::printf("%s\n", p.stream.says().c_str());
}

TEST(a_key_pasted_with_the_address_is_kept_for_that_server) {
  Playing p;
  p.stream.add_settings(p.con);
  p.con.execute("stream_service custom; stream_server \"rtmps://live.example.test/app/" +
                std::string(kKey) + "\"");
  p.con.run();
  p.stream.frame(now());
  const shooters_edge::menu::StreamDesk desk = p.stream.desk();
  desk.look();
  CHECK(desk.view().key_kept);
  CHECK(!p.told(kKeyPiece));
  // Another server never gets it.
  p.con.execute("stream_server \"rtmps://elsewhere.example.test/app\"");
  p.con.run();
  desk.look();
  CHECK(!desk.view().key_kept);
}
