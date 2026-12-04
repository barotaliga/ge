// THE VIDEO-SHOTS LAB: any video file the engine writes (a `.webm`, `.mkv` or `.mp4` from a demo's
// export, a recording, a lab's clip) read back and looked at: how long it is, how many pictures and
// at what rate, the longest still between two pictures, whether every picture and every sound
// packet decodes (a file that does is a file that plays), and a captioned picture at each time
// asked for, beside a contact sheet of them all and a timeline of the picture's brightness and the
// sound's level with the shots marked on it.
//
// - **The times** (`--at`): seconds (`12.5`), a clock (`1:05`, `1:02:03`) or a share of the length
//   (`50%`), comma-separated. Without them, `--count` times spread evenly from the first picture to
//   the last. A picture at time t is the last one whose time is at or before t, as a player shows.
// - **Decoding** goes through the engine's own decoders (capture/video.hpp, codecs.hpp): AV1 and
//   Opus everywhere, H.264 and HEVC only where the platform has a decoder (a Mac); a file that does
//   not decode fails the lab with the codec named. When ffprobe is on the path its length is shown
//   beside ours as a check.
// - **The smoke run** (no `--video`) writes its own clip first (capture/clip.hpp: 4 s at 12 fps,
//   AV1 in a .webm) and reads that. An encoder's bytes differ by machine, so every number and every
//   picture of a coded file is `measured`: the digest holds only the shots' ids, the same with the
//   encoders or without them.
//
// ge:summary The video-shots lab: a video file's length, rate, stills, decode check, shots at times
// ge:keywords lab video length duration frames screenshot thumbnail contact-sheet timeline webm mkv
// ge:keywords mp4 av1 opus decode plays seek demo-video snapshot at-time
// ge:skill replay labs
// ge:test tests/capture_clip_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "capture/clip.hpp"
#include "capture/codecs.hpp"
#include "capture/mkv_read.hpp"
#include "capture/mp4_read.hpp"
#include "capture/video.hpp"
#include "capture/yuv.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"

namespace {

namespace fs = std::filesystem;
namespace gc = ge::capture;
namespace gl = ge::lab;
namespace num = ge::core::num;

constexpr gl::Det kMeasured = gl::Det::measured;

// One packet of the file: its track's kind, its time and where its bytes are.
struct Packet {
  bool video = false;
  int64_t ms = 0;
  size_t offset = 0, size = 0;
};

// What a file holds, whichever container it is in.
struct Contents {
  std::string container;
  std::string
      video_codec;  // Matroska's id: V_AV1, V_MPEG4/ISO/AVC, V_MPEGH/ISO/HEVC, V_UNCOMPRESSED
  std::string colour_space;
  std::vector<uint8_t> video_private;
  int width = 0, height = 0;
  std::string sound_codec;  // A_OPUS, A_PCM/FLOAT/IEEE or "" with no sound
  int channels = 2;
  std::vector<Packet> packets;
};

std::vector<uint8_t> read_all(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string matroska_id_of(const std::string& entry) {
  if (entry == "avc1") return "V_MPEG4/ISO/AVC";
  if (entry == "hvc1") return "V_MPEGH/ISO/HEVC";
  if (entry == "Opus") return "A_OPUS";
  return entry == "av01" ? "V_AV1" : entry;
}

std::optional<Contents> contents_of(const std::vector<uint8_t>& bytes, bool mp4,
                                    std::string& error) {
  Contents c;
  if (mp4) {
    const auto f = gc::read_mp4(bytes, error);
    if (!f) return std::nullopt;
    c.container = "mp4";
    uint32_t video_track = 0;
    for (const gc::Mp4Track& t : f->tracks) {
      if (t.handler == "vide" && video_track == 0) {
        video_track = t.id;
        c.video_codec = matroska_id_of(t.entry);
        c.video_private = t.config;
        c.width = static_cast<int>(t.width);
        c.height = static_cast<int>(t.height);
      } else if (t.handler == "soun" && c.sound_codec.empty()) {
        c.sound_codec = matroska_id_of(t.entry);
        c.channels = static_cast<int>(t.channels);
      }
    }
    for (const gc::Mp4Sample& s : f->samples) {
      c.packets.push_back({s.track == video_track, s.ms, s.offset, s.size});
    }
    return c;
  }
  const auto f = gc::read_mkv(bytes, error);
  if (!f) return std::nullopt;
  c.container = f->doc_type;
  uint64_t video_track = 0, sound_track = 0;
  for (const gc::ReadTrack& t : f->tracks) {
    if (t.type == 1 && video_track == 0) {
      video_track = t.number;
      c.video_codec = t.codec;
      c.colour_space = t.colour_space;
      c.video_private = t.codec_private;
      c.width = static_cast<int>(t.width);
      c.height = static_cast<int>(t.height);
    } else if (t.type == 2 && sound_track == 0) {
      sound_track = t.number;
      c.sound_codec = t.codec;
      c.channels = static_cast<int>(t.channels);
    }
  }
  for (const gc::ReadBlock& b : f->blocks) {
    if (b.track == video_track || b.track == sound_track) {
      c.packets.push_back({b.track == video_track, b.ms, b.offset, b.size});
    }
  }
  return c;
}

// "12.5", "1:05", "1:02:03" as seconds, "50%" as a share of `length`; -1 when it is none of them.
double parse_time(const std::string& word, double length) {
  if (word.empty()) return -1;
  char* end = nullptr;
  if (word.back() == '%') {
    const double p = std::strtod(word.c_str(), &end);
    return end == word.c_str() + word.size() - 1 && p >= 0 && p <= 100 ? length * p / 100 : -1;
  }
  double t = 0;
  size_t at = 0;
  while (true) {
    const size_t colon = word.find(':', at);
    const std::string part = word.substr(at, colon == std::string::npos ? colon : colon - at);
    const double v = std::strtod(part.c_str(), &end);
    if (part.empty() || end != part.c_str() + part.size() || v < 0) return -1;
    t = t * 60 + v;
    if (colon == std::string::npos) return t;
    at = colon + 1;
  }
}

std::string clock(double s) {
  const auto whole = static_cast<int64_t>(s);
  const int64_t ms = std::llround((s - static_cast<double>(whole)) * 1000);
  char buf[80];
  std::snprintf(buf, sizeof buf, "%lld:%02lld.%03lld", static_cast<long long>(whole / 60),
                static_cast<long long>(whole % 60),
                static_cast<long long>(std::min<int64_t>(ms, 999)));
  return buf;
}

// The mean of the luma plane, every eighth pixel each way: the picture's brightness, 0..255.
double brightness(const std::vector<uint8_t>& i420, int w, int h) {
  double sum = 0;
  int n = 0;
  for (int y = 0; y < h; y += 8) {
    for (int x = 0; x < w; x += 8) {
      sum += i420[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
      n++;
    }
  }
  return n > 0 ? sum / n : 0;
}

// A shot taken: the time asked for and the picture shown then.
struct Taken {
  double asked = 0;
  std::string word;
  int64_t ms = -1;
  int index = -1;
  gl::Picture picture;
};

// A smoke clip: a bar sweeping across numbered frames, so each shot shows which one it is.
std::string write_fixture(const fs::path& dir, std::string& error) {
  constexpr int kW = 320, kH = 180, kFrames = 48;
  constexpr double kFps = 12;
  std::vector<gl::Picture> frames;
  for (int i = 0; i < kFrames; i++) {
    gl::Picture p = gl::create_picture(kW, kH, {24, 28, 40, 255});
    const auto shade = static_cast<uint8_t>(40 + i * 4);
    gl::fill_rect(p, 0, 0, kW, kH, {shade, shade, static_cast<uint8_t>(shade / 2), 255});
    gl::fill_rect(p, (kW - 40) * i / (kFrames - 1.0), 60, 40, 60, {240, 80, 60, 255});
    gl::draw_text(p, 12, 12, "FRAME " + std::to_string(i), {255, 255, 255, 255}, 3);
    frames.push_back(std::move(p));
  }
  std::error_code ec;
  fs::create_directories(dir, ec);
  const std::string path = (dir / "fixture.webm").string();
  return gc::write_clip(path, frames, kFps, error) ? path : std::string();
}

gl::Picture contact_sheet(const std::vector<Taken>& shots, int thumb_w) {
  const int cols = std::min<int>(4, static_cast<int>(shots.size()));
  const int rows = (static_cast<int>(shots.size()) + cols - 1) / std::max(cols, 1);
  const int src_w = shots.empty() ? 1 : shots[0].picture.width;
  const int src_h = shots.empty() ? 1 : shots[0].picture.height;
  const int thumb_h = std::max(1, thumb_w * src_h / std::max(src_w, 1));
  constexpr int kPad = 8, kLabel = 18;
  gl::Picture sheet = gl::create_picture(
      kPad + cols * (thumb_w + kPad), kPad + rows * (thumb_h + kLabel + kPad), {20, 22, 28, 255});
  for (size_t i = 0; i < shots.size(); i++) {
    const int x = kPad + static_cast<int>(i % static_cast<size_t>(cols)) * (thumb_w + kPad);
    const int y =
        kPad + static_cast<int>(i / static_cast<size_t>(cols)) * (thumb_h + kLabel + kPad);
    if (shots[i].picture.width > 0) {
      gl::blit(sheet, gl::resized(shots[i].picture, thumb_w, thumb_h), x, y);
    }
    gl::draw_text(sheet, x, y + thumb_h + 5,
                  shots[i].word + "  " + clock(static_cast<double>(shots[i].ms) / 1000),
                  {230, 232, 240, 255}, 1);
  }
  return sheet;
}

// The picture's brightness (white) and the sound's level (green) along the file, the shots marked.
gl::Picture timeline(const std::vector<std::pair<int64_t, double>>& light,
                     const std::vector<std::pair<int64_t, double>>& level,
                     const std::vector<Taken>& shots, double length) {
  constexpr int kW = 960, kH = 160, kPad = 10;
  gl::Picture p = gl::create_picture(kW, kH, {20, 22, 28, 255});
  const double span = std::max(length, 0.001);
  const auto x_of = [&](double s) { return kPad + (kW - 2 * kPad) * s / span; };
  const double band = kH - 2 * kPad - 14;
  for (int k = 0; k <= 10; k++) {
    const double s = span * k / 10;
    gl::draw_line(p, x_of(s), kPad, x_of(s), kH - kPad - 12, {50, 54, 66, 255});
    const std::string label = clock(s).substr(0, clock(s).size() - 2);  // m:ss.s
    gl::draw_text(p, std::min<double>(x_of(s) - 12, kW - gl::text_width(label) - 2), kH - kPad - 8,
                  label, {150, 154, 170, 255});
  }
  for (size_t i = 1; i < level.size(); i++) {
    gl::draw_line(p, x_of(static_cast<double>(level[i - 1].first) / 1000),
                  kPad + band * (1 - level[i - 1].second),
                  x_of(static_cast<double>(level[i].first) / 1000),
                  kPad + band * (1 - level[i].second), {90, 200, 120, 255});
  }
  for (size_t i = 1; i < light.size(); i++) {
    gl::draw_line(p, x_of(static_cast<double>(light[i - 1].first) / 1000),
                  kPad + band * (1 - light[i - 1].second / 255),
                  x_of(static_cast<double>(light[i].first) / 1000),
                  kPad + band * (1 - light[i].second / 255), {235, 235, 240, 255});
  }
  for (const Taken& t : shots) {
    const double x = x_of(static_cast<double>(t.ms) / 1000);
    gl::draw_line(p, x, kPad, x, kPad + band, {240, 90, 70, 255});
  }
  return p;
}

int64_t probe_length_ms(const std::string& path) {
#if defined(_WIN32)
  (void)path;  // the probe's command line is a POSIX shell's: no outside check here
  return -1;
#else
  if (std::system("ffprobe -version > /dev/null 2>&1") != 0) return -1;  // NOLINT(cert-env33-c)
  const std::string cmd =
      "ffprobe -v error -show_entries format=duration -of csv=p=0 '" + path + "' 2>/dev/null";
  std::FILE* p = popen(cmd.c_str(), "r");  // NOLINT(cert-env33-c): the checker is the point
  if (p == nullptr) return -1;
  char buf[64] = {};
  const bool got = std::fgets(buf, sizeof buf, p) != nullptr;
  pclose(p);
  return got ? std::llround(std::strtod(buf, nullptr) * 1000) : -1;
#endif
}

void run(gl::Lab& lab) {
  std::string path = lab.arg("video");
  const bool own = path.empty();
  if (own) {
    if (!gc::encoders_built()) {
      lab.note("this build has no encoders (GE_ENCODERS is OFF): no clip to read; give --video");
      // The same shots by id as a build with them, blank, so the digest is the same either way.
      gl::Picture blank = gl::create_picture(320, 60, {250, 250, 252, 255});
      gl::draw_text(blank, 8, 24, "NO ENCODERS IN THIS BUILD", {30, 34, 40, 255});
      const int n = std::max(1, static_cast<int>(lab.arg_num("count")));
      for (int k = 1; k <= n; k++) {
        lab.shot({"at-" + std::to_string(k), "NO CLIP", "No encoders in this build.", "", {}},
                 blank, kMeasured);
      }
      for (const char* id : {"sheet", "timeline"})
        lab.shot({id, "NO CLIP", "No encoders in this build.", "", {}}, blank, kMeasured);
      return;
    }
    std::string error;
    path = write_fixture(fs::temp_directory_path() / "ge-video-shots-lab", error);
    if (path.empty()) {
      lab.fail("video-shots: the smoke clip could not be written: " + error,
               "check engine/capture/clip.cpp with tests/capture_clip_test.cpp (skill: replay)");
      return;
    }
  }
  const std::vector<uint8_t> bytes = read_all(path);
  if (bytes.empty()) {
    lab.fail("video-shots: " + path + " could not be read or is empty",
             "give --video=<file> naming a .webm, .mkv or .mp4 that exists (skill: replay)");
    return;
  }
  const std::string ext = fs::path(path).extension().string();
  std::string error;
  const bool mp4 = ext == ".mp4" || ext == ".m4v";
  auto c = contents_of(bytes, mp4, error);
  // A file cut short (an export stopped while writing) plays up to its last whole cluster.
  size_t kept = bytes.size();
  const std::string cut_why = error;
  for (int tries = 0; !c && !mp4 && tries < 4; tries++) {
    static constexpr uint8_t kCluster[4] = {0x1F, 0x43, 0xB6, 0x75};
    const auto at = std::find_end(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(kept),
                                  std::begin(kCluster), std::end(kCluster));
    if (at == bytes.begin() + static_cast<std::ptrdiff_t>(kept)) break;
    kept = static_cast<size_t>(at - bytes.begin());
    c = contents_of(std::vector<uint8_t>(bytes.begin(), at), false, error);
  }
  if (c && kept < bytes.size()) {
    lab.note("the file is cut short (" + cut_why + "); read up to its last whole cluster, " +
             std::to_string(kept) + " of " + std::to_string(bytes.size()) + " bytes");
  }
  lab.metric("cut-short", kept < bytes.size() ? 1 : 0, "", gl::Det::measured);
  if (!c) {
    lab.fail("video-shots: " + path + " is not a video the engine reads: " + error,
             "give a .webm, .mkv or .mp4 the engine wrote (engine/capture) (skill: replay)");
    return;
  }
  if (c->video_codec.empty()) {
    lab.fail("video-shots: " + path + " has no video track",
             "export the demo again with pictures (the game's -demovideo) (skill: replay)");
    return;
  }

  // Every picture decoded in order; the shots kept as their times pass.
  int64_t first_ms = -1, last_ms = -1, longest_still = 0, step_ms = 0;
  for (const Packet& p : c->packets) {
    if (!p.video) continue;
    if (first_ms < 0) first_ms = p.ms;
    if (last_ms >= 0) {
      longest_still = std::max(longest_still, p.ms - last_ms);
      if (step_ms == 0) step_ms = p.ms - last_ms;
    }
    last_ms = p.ms;
  }
  int64_t sound_end_ms = 0;
  for (const Packet& p : c->packets) {
    if (!p.video) sound_end_ms = std::max(sound_end_ms, p.ms);
  }
  const double length =
      static_cast<double>(last_ms - std::max<int64_t>(first_ms, 0) + step_ms) / 1000;

  std::vector<Taken> shots;
  const std::vector<std::string> words = [&] {
    std::vector<std::string> out;
    const std::string& at = lab.arg("at");
    size_t from = 0;
    while (!at.empty() && from <= at.size()) {
      const size_t comma = at.find(',', from);
      out.push_back(at.substr(from, comma == std::string::npos ? comma : comma - from));
      if (comma == std::string::npos) break;
      from = comma + 1;
    }
    if (out.empty()) {
      const int n = std::max(1, static_cast<int>(lab.arg_num("count")));
      for (int k = 0; k < n; k++)
        out.push_back(num::to_fixed(n == 1 ? 0 : 100.0 * k / (n - 1), 1) + "%");
    }
    return out;
  }();
  for (const std::string& w : words) {
    const double s = parse_time(w, length);
    if (s < 0) {
      lab.fail(
          "video-shots: --at's '" + w + "' is not a time",
          "write seconds (12.5), a clock (1:05) or a share of the length (50%) (skill: replay)");
      continue;
    }
    Taken t;
    t.asked = s;
    t.word = w;
    shots.push_back(std::move(t));
  }
  std::vector<size_t> order(shots.size());
  for (size_t i = 0; i < order.size(); i++) order[i] = i;
  std::sort(order.begin(), order.end(),
            [&](size_t a, size_t b) { return shots[a].asked < shots[b].asked; });

  gc::VideoDecoder vd;
  gc::OpusDecoder ad;
  const bool raw = c->video_codec == "V_UNCOMPRESSED";
  if (raw && c->colour_space != "I420") {
    lab.fail("video-shots: the uncompressed pictures are " + c->colour_space + ", not I420",
             "export as I420 or AV1 (capture/video.hpp) (skill: replay)");
    return;
  }
  if (!raw && !vd.open(c->video_codec, c->video_private, c->width, c->height, error)) {
    lab.fail(
        "video-shots: no decoder for " + c->video_codec + ": " + error,
        "export as AV1 in a .webm, which every build decodes, or read it on a Mac (skill: replay)");
    return;
  }
  const bool opus = c->sound_codec == "A_OPUS";
  if (opus && !ad.open(error)) {
    lab.fail("video-shots: the Opus decoder did not open: " + error,
             "check engine/capture/codecs.cpp (GE_ENCODERS) (skill: replay)");
    return;
  }
  int decoded = 0, pictures = 0, bad_pictures = 0, sound_packets = 0, bad_sound = 0;
  std::vector<uint8_t> yuv, last_yuv;
  int last_w = 0, last_h = 0;
  int64_t last_shown_ms = -1;
  size_t next = 0;
  std::vector<std::pair<int64_t, double>> light, level;
  std::vector<float> pcm;
  double peak = 0;
  const auto take_until = [&](double before_s) {  // the shots whose time falls before `before_s`
    while (next < order.size() && shots[order[next]].asked < before_s && last_shown_ms >= 0) {
      Taken& t = shots[order[next]];
      t.ms = last_shown_ms;
      t.index = decoded - 1;
      t.picture = gc::from_i420(last_yuv.data(), last_w, last_h);
      next++;
    }
  };
  for (const Packet& p : c->packets) {
    const std::span<const uint8_t> data(bytes.data() + p.offset, p.size);
    if (!p.video) {
      sound_packets++;
      const size_t before = pcm.size();
      if (opus) {
        if (!ad.decode(data, pcm, error)) bad_sound++;
      } else {
        const size_t n = p.size / sizeof(float);
        pcm.resize(before + n);
        std::memcpy(pcm.data() + before, data.data(), n * sizeof(float));
      }
      double sum = 0;
      for (size_t i = before; i < pcm.size(); i++) {
        sum += static_cast<double>(pcm[i]) * pcm[i];
        peak = std::max(peak, static_cast<double>(std::abs(pcm[i])));
      }
      const size_t n = pcm.size() - before;
      level.emplace_back(p.ms,
                         n > 0 ? std::min(1.0, 4 * std::sqrt(sum / static_cast<double>(n))) : 0);
      pcm.clear();
      continue;
    }
    pictures++;
    int w = c->width, h = c->height;
    bool got = false;
    if (raw) {
      yuv.assign(data.begin(), data.end());
      got = yuv.size() >= gc::i420_bytes(w, h);
    } else if (!vd.decode(data, yuv, w, h, got, error)) {
      bad_pictures++;
      continue;
    }
    if (!got) continue;
    take_until(static_cast<double>(p.ms - std::max<int64_t>(first_ms, 0)) / 1000);
    decoded++;
    last_yuv = yuv;
    last_w = w;
    last_h = h;
    last_shown_ms = p.ms - std::max<int64_t>(first_ms, 0);
    light.emplace_back(last_shown_ms, brightness(yuv, w, h));
  }
  take_until(1e18);

  const gl::Det det = kMeasured;  // a coded file's bytes differ by machine (the header)
  lab.metric("length", length, "s", det);
  lab.metric("pictures", pictures, "count", det);
  lab.metric("pictures-decoded", decoded, "count", det);
  lab.metric("pictures-failed", bad_pictures, "count", det);
  lab.metric("rate", length > 0 ? decoded / length : 0, "fps", det);
  lab.metric("longest-still", static_cast<double>(longest_still) / 1000, "s", det);
  lab.metric("width", c->width, "px", det);
  lab.metric("height", c->height, "px", det);
  lab.metric("bytes", static_cast<double>(bytes.size()), "B", det);
  lab.metric("sound-packets", sound_packets, "count", det);
  lab.metric("sound-failed", bad_sound, "count", det);
  lab.metric("sound-length", static_cast<double>(sound_end_ms) / 1000, "s", det);
  lab.metric("sound-peak", peak, "", det);
  if (const int64_t probe = probe_length_ms(path); probe > 0) {
    lab.metric("ffprobe-length", static_cast<double>(probe) / 1000, "s", det);
  }
  lab.note(path + ": " + c->container + ", " + c->video_codec + " " + std::to_string(c->width) +
           "x" + std::to_string(c->height) +
           (c->sound_codec.empty() ? ", no sound" : ", sound " + c->sound_codec) + ", " +
           clock(length) + " long");
  if (bad_pictures > 0 || decoded == 0) {
    lab.fail("video-shots: " + std::to_string(bad_pictures) + " of " + std::to_string(pictures) +
                 " pictures did not decode (" + error + ")",
             "the file does not play whole: export it again and read the exporter's report (skill: "
             "replay)");
  }
  if (bad_sound > 0) {
    lab.fail("video-shots: " + std::to_string(bad_sound) + " of " + std::to_string(sound_packets) +
                 " sound packets did not decode",
             "the file's sound does not play whole: export it again (skill: replay)");
  }

  gl::LabTable table{"The shots", {"asked", "at", "shown", "picture"}, {}};
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"video", own ? "the smoke clip" : fs::path(path).filename().string()},
      {"length", clock(length)}};
  for (size_t i = 0; i < shots.size(); i++) {
    const Taken& t = shots[i];
    table.rows.push_back({t.word, clock(t.asked), clock(static_cast<double>(t.ms) / 1000),
                          std::to_string(t.index + 1) + " of " + std::to_string(decoded)});
    if (t.picture.width == 0) continue;
    const std::string id = "at-" + std::to_string(i + 1);
    gl::Picture pic = t.picture;
    if (pic.width > 960) pic = gl::resized(pic, 960, 960 * pic.height / pic.width);
    lab.shot({id, "AT " + clock(static_cast<double>(t.ms) / 1000) + " (" + t.word + ")",
              "Picture " + std::to_string(t.index + 1) + " of " + std::to_string(decoded) +
                  ", the one on screen at " + clock(t.asked) + " into a video " + clock(length) +
                  " long.",
              "the picture is whole (no smear or grey blocks) and shows what the file should "
              "at this point",
              inputs},
             pic, det);
  }
  lab.table(table, det);
  if (!shots.empty()) {
    lab.shot({"sheet", "EVERY SHOT, IN THE ORDER ASKED",
              "The shots side by side, each labelled with the time asked and the picture's own "
              "time.",
              "the pictures move on from one to the next as the video does", inputs},
             contact_sheet(shots, std::max(64, static_cast<int>(lab.arg_num("thumb")))), det);
  }
  lab.shot({"timeline", "BRIGHTNESS AND SOUND ALONG THE VIDEO",
            "White: each picture's mean brightness; green: the sound's level per packet; red: "
            "the shots. The ticks are tenths of the length.",
            "a long flat white line is a still, a gap in the green is silence", inputs},
           timeline(light, level, shots, length), det);
}

const gl::LabSpec kSpec{
    "video-shots",
    gl::LabKind::picture,
    "engine",
    "engine/capture: a video file read back (mkv_read, mp4_read, VideoDecoder, OpusDecoder)",
    "replay",
    "How long is this video, does every picture and sound in it decode, and what is on screen at "
    "the times asked?",
    {{"video", "", "the .webm, .mkv or .mp4 to read (none: a smoke clip written first)"},
     {"at", "", "times to take: seconds, m:ss, h:mm:ss or N%, comma-separated"},
     {"count", "8", "shots spread evenly over the video when --at is not given"},
     {"thumb", "240", "the contact sheet's picture width, px"}},
    "--count=4",
    run,
};
GE_LAB(kSpec);

}  // namespace
