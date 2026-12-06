// Tests: recorded games read back and benchmarked (games/shooters_edge/client/demo.hpp,
// timedemo.hpp). A scripted eye path round the halls written in all three formats
// (demo_write.hpp) reads back frame for frame: the map, the eye over the origin by the view height,
// the angles, the HUD's status off the stats; a client recording whose command struct is padded to
// 28 bytes reads the same; a damaged file is refused with its place; the search path finds a pack's
// demo by its name with or without the extension; a multiview recording (plain or gzip) follows the
// lowest player or the one asked for, with that player's own stats; the sounds each frame starts
// and the level's loops are kept; a voice format (`.qwdv`) opens on its header and a wrong header
// is refused; the report's 1% low is the slowest frames' rate.
//
// ge:summary Tests: every demo format read back frame by frame, demos found, the fps report
// ge:keywords test demo timedemo benchmark single-player client-recording one-percent-low
// ge:keywords find_demo bench_stats damaged multiview gzip track sound-events voice-format
// ge:keywords transparency byte_alpha byte_scale byte_colormod
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "core/inflate.hpp"
#include "shooter/brush_hull.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_fx.hpp"
#include "shooters_edge/client/demo_heard.hpp"
#include "shooters_edge/client/demo_pack.hpp"
#include "shooters_edge/client/demo_sound.hpp"
#include "shooters_edge/client/demo_write.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

cl::DemoScript script() { return cl::loop_script("halls", {128, 192, 24}, 64, 90); }

// Every frame of `bytes` read; the eyes and angles in order.
struct Read {
  std::vector<sh::Vec3f> eyes, angles;
  std::string map;
  int levels = 0;
  cl::DemoState last;
  cl::DemoRead end = cl::DemoRead::frame;
  std::string error;
};

Read read_all(std::vector<uint8_t> bytes, cl::DemoFormat want) {
  Read r;
  cl::Demo d;
  if (!cl::open_demo(std::move(bytes), d, r.error)) {
    r.end = cl::DemoRead::error;
    return r;
  }
  CHECK(d.state.format == want);
  for (;;) {
    r.end = cl::next_frame(d, r.error);
    if (r.end != cl::DemoRead::frame) break;
    if (d.state.map.empty()) continue;
    r.eyes.push_back(d.state.eye);
    r.angles.push_back(d.state.angles);
  }
  r.map = d.state.map;
  r.levels = d.state.levels;
  r.last = d.state;
  return r;
}

bool near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

void check_path(const Read& r, const cl::DemoScript& s) {
  CHECK_MSG(r.end == cl::DemoRead::end, r.error);
  CHECK(r.map == "halls");
  CHECK(r.levels == 1);
  CHECK(r.eyes.size() >= s.origins.size());
  // The last frames are the script's (a signon frame may come first).
  const size_t lead = r.eyes.size() - s.origins.size();
  for (size_t i = 0; i < s.origins.size(); i++) {
    const sh::Vec3f e = r.eyes[lead + i], o = s.origins[i];
    CHECK(e.x == o.x && e.y == o.y && e.z == o.z + 22);
    CHECK(near(r.angles[lead + i].y, s.angles[i].y, 1e-4f));
    CHECK(near(r.angles[lead + i].x, s.angles[i].x, 1e-4f));
  }
}

TEST(a_single_player_demo_reads_back_frame_for_frame) {
  const cl::DemoScript s = script();
  const Read r = read_all(cl::write_single_demo(s), cl::DemoFormat::single);
  check_path(r, s);
  CHECK(r.last.protocol == 15);
  CHECK(r.last.models.size() == 4 && r.last.models[1] == "maps/halls.bsp");
  const shooters_edge::hud::Status h = cl::demo_status(r.last, 1.0);
  CHECK(h.health == 100);
  CHECK(h.weapon == shooters_edge::hud::Weapon::rocket_launcher);
  CHECK(h.ammo[2] == 25);
  CHECK(h.armour == 100 && h.armour_class == shooters_edge::hud::ArmourClass::light);
}

TEST(a_client_recording_reads_back_frame_for_frame) {
  const cl::DemoScript s = script();
  const Read r = read_all(cl::write_client_demo(s), cl::DemoFormat::client);
  check_path(r, s);
  CHECK(r.last.protocol == 28);
  CHECK(r.last.entities.size() > 40 && r.last.entities[40].present);
  CHECK(r.last.entities[40].model == 3);  // its baseline's model, kept through the deltas
  CHECK(r.last.entities[40].origin.x == s.origins.back().x + 89);
  CHECK(r.last.players[0].model == 2);  // no model sent: progs/player.mdl, drawn when not the eye
  CHECK(cl::demo_status(r.last, 1.0).weapon == shooters_edge::hud::Weapon::rocket_launcher);
}

// The look bytes an extended server sends: an entity's transparency (254 and the unset 255 solid,
// 0 gone), a player's (b / 255), the scales (b / 16, a player's b / 50) and the tint (b / 32).
TEST(the_look_bytes_read_as_shares_sizes_and_tints) {
  CHECK(cl::byte_alpha(254) == 1.0f && cl::byte_alpha(255) == 1.0f);
  CHECK(cl::byte_alpha(127) == 0.5f);
  CHECK(cl::byte_alpha(0) == 0.0f);
  CHECK(cl::player_byte_alpha(255) == 1.0f && cl::player_byte_alpha(51) == 0.2f);
  CHECK(cl::byte_scale(16) == 1.0f && cl::byte_scale(32) == 2.0f && cl::byte_scale(0) == 1.0f);
  CHECK(cl::player_byte_scale(25) == 0.5f);
  CHECK(cl::byte_colormod(32) == 1.0f && cl::byte_colormod(64) == 2.0f);
  const cl::DemoEntity none;  // nothing sent: solid, whole, untinted
  CHECK(none.alpha == 1.0f && none.scale == 1.0f && none.colormod[0] == 1.0f);
}

// The same angle, a 16-bit wire angle's step apart at most, whichever way round it is written.
bool same_angle(float a, float b) {
  const double d = std::fmod(std::fabs(static_cast<double>(a) - b), 360.0);
  return std::min(d, 360 - d) <= 360.0 / 65536;
}

// A gzip file holding `bytes` in stored deflate blocks (as a stock gzip at level 0 writes it).
std::vector<uint8_t> gzip_stored(const std::vector<uint8_t>& bytes) {
  std::vector<uint8_t> z = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3};
  const auto u32 = [&](uint32_t v) {
    for (int i = 0; i < 4; i++) z.push_back(static_cast<uint8_t>(v >> (8 * i)));
  };
  for (size_t at = 0; at < bytes.size() || at == 0; at += 65535) {
    const size_t n = std::min<size_t>(65535, bytes.size() - at);
    z.push_back(at + n >= bytes.size() ? 1 : 0);
    z.push_back(static_cast<uint8_t>(n));
    z.push_back(static_cast<uint8_t>(n >> 8));
    z.push_back(static_cast<uint8_t>(~n));
    z.push_back(static_cast<uint8_t>(~n >> 8));
    z.insert(z.end(), bytes.begin() + static_cast<long>(at),
             bytes.begin() + static_cast<long>(at + n));
    if (n == 0) break;
  }
  u32(ge::core::crc32(bytes.data(), bytes.size()));
  u32(static_cast<uint32_t>(bytes.size()));
  return z;
}

TEST(a_multiview_recording_reads_back_frame_for_frame) {
  const cl::DemoScript s = script();
  const std::vector<uint8_t> bytes = cl::write_multiview_demo(s);
  // Told from the other two by its bytes, and read the same out of a gzip file.
  for (const std::vector<uint8_t>& file : {bytes, gzip_stored(bytes)}) {
    cl::Demo d;
    std::string error;
    CHECK_MSG(cl::open_demo(file, d, error), error);
    CHECK(d.state.format == cl::DemoFormat::multiview);
    std::vector<sh::Vec3f> eyes, angles;
    std::vector<int> health;
    cl::DemoRead end;
    while ((end = cl::next_frame(d, error)) == cl::DemoRead::frame) {
      eyes.push_back(d.state.eye);
      angles.push_back(d.state.angles);
      health.push_back(d.state.stats[cl::kStatHealth]);
    }
    CHECK_MSG(end == cl::DemoRead::end, error);
    CHECK(d.state.map == "halls" && d.state.levels == 1 && d.state.protocol == 28);
    CHECK(d.state.player == 0);  // the lowest slot playing
    // The signon and the first frame are one frame (their records carry no milliseconds).
    CHECK(eyes.size() == s.origins.size());
    for (size_t i = 0; i < s.origins.size() && i < eyes.size(); i++) {
      const sh::Vec3f o = s.origins[i];
      CHECK(eyes[i].x == o.x && eyes[i].y == o.y && eyes[i].z == o.z + 22);
      CHECK(same_angle(angles[i].x, s.angles[i].x) && same_angle(angles[i].y, s.angles[i].y));
      CHECK(health[i] == s.health);  // the second player's stats never reach the view
    }
    // The clock is the milliseconds' sum: 14 a frame after the first, and the end's.
    CHECK(near(static_cast<float>(d.state.time), 0.014f * static_cast<float>(s.origins.size()),
               1e-4f));
    CHECK(d.hidden == static_cast<int64_t>(s.origins.size()));
    CHECK(d.state.players[3].present);
    CHECK(d.state.players[3].origin.x == -64 && same_angle(d.state.players[3].angles.y, 90));
    CHECK(d.state.entities.size() > 40 && d.state.entities[40].model == 3);
    CHECK(d.state.entities[40].origin.x == s.origins.back().x + 89);
  }
}

TEST(a_multiview_recording_follows_the_player_asked_for) {
  const cl::DemoScript s = script();
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_demo(s), d, error), error);
  d.track = 3;
  int frames = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    frames++;
    CHECK(d.state.player == 3);
    CHECK(d.state.eye.x == -64 && d.state.eye.y == 32 && d.state.eye.z == 24 + 22);
  }
  CHECK(frames == static_cast<int>(s.origins.size()));
  // His own stats, then the hurt his stats record carried halfway.
  CHECK(d.state.stats[cl::kStatHealth] == 12);
  CHECK(d.state.stats[cl::kStatRockets] == 3);
}

TEST(a_damaged_multiview_recording_is_refused_with_its_place) {
  std::vector<uint8_t> bytes = cl::write_multiview_demo(script());
  // The second frame's record kind turned into a client's command.
  size_t at = 0;
  for (int k = 0; k < 6; k++) {  // signon, lists, two stats, the first frame, its hidden record
    const int kind = bytes[at + 1] & 7;
    at += 2 + (kind == 3 ? 4 : 0);
    at += 4 + (bytes[at] | bytes[at + 1] << 8 | bytes[at + 2] << 16);
  }
  bytes[at + 1] = 0;
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  cl::DemoRead r;
  while ((r = cl::next_frame(d, error)) == cl::DemoRead::frame) {
  }
  CHECK(r == cl::DemoRead::error);
  CHECK_MSG(error.find("at byte " + std::to_string(at)) != std::string::npos, error);
  // A gzip file that does not unpack is refused before any reading.
  std::vector<uint8_t> gz = gzip_stored(cl::write_multiview_demo(script()));
  gz[gz.size() - 8] ^= 1;
  CHECK(!cl::open_demo(gz, d, error));
  CHECK(error.find("gzip") != std::string::npos);
}

TEST(a_padded_command_struct_is_found_and_read_the_same) {
  const cl::DemoScript s = script();
  check_path(read_all(cl::write_client_demo(s, 28), cl::DemoFormat::client), s);
}

// Some clients record the server's short replies before the connection: a packet record of 5
// bytes, -1 and the reply's letter. It is skipped; a short packet that is not out of band is
// damage.
TEST(a_short_out_of_band_packet_before_the_recording_is_skipped) {
  const cl::DemoScript s = script();
  const std::vector<uint8_t> plain = cl::write_client_demo(s);
  std::vector<uint8_t> bytes = {0, 0, 0, 0, 1, 5, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 'j'};
  bytes.insert(bytes.end(), plain.begin(), plain.end());
  check_path(read_all(bytes, cl::DemoFormat::client), s);

  bytes[9] = 0x01;  // a sequenced packet of 5 bytes
  cl::Demo d;
  std::string error;
  const bool opened = cl::open_demo(bytes, d, error);
  CHECK(!opened || cl::next_frame(d, error) == cl::DemoRead::error);
  CHECK_MSG(error.find("packet length 5") != std::string::npos || !opened, error);
}

TEST(protocol_25_and_24_recordings_read_back_frame_for_frame) {
  const cl::DemoScript s = script();
  for (const int protocol : {25, 24}) {
    const Read r = read_all(cl::write_client_demo(s, 24, protocol), cl::DemoFormat::client);
    check_path(r, s);
    CHECK(r.last.protocol == protocol);
    CHECK(r.last.models.size() == 4 && r.last.models[1] == "maps/halls.bsp");
    CHECK(r.last.sounds.size() >= 2 && r.last.sounds[1] == "weapons/rocket1i.wav");
  }
}

// The first record of a client recording: its time (4), type (1), length (4), sequences (8).
constexpr size_t kFirstBody = 4 + 1 + 4 + 8;

// `bytes` with `extra` put into the first packet at `at` bytes into its messages, its length grown.
std::vector<uint8_t> into_first_packet(std::vector<uint8_t> bytes, size_t at,
                                       const std::vector<uint8_t>& extra) {
  uint32_t len = 0;
  std::memcpy(&len, bytes.data() + 5, 4);
  len += static_cast<uint32_t>(extra.size());
  std::memcpy(bytes.data() + 5, &len, 4);
  bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(kFirstBody + at), extra.begin(),
               extra.end());
  return bytes;
}

TEST(an_extensions_tag_with_its_first_byte_lost_is_read_as_the_tag) {
  // Some recorders wrote the tag's first byte as the protocol's (28); the flags after it (the
  // chunked downloads only) change nothing in a recording.
  const cl::DemoScript s = script();
  const std::vector<uint8_t> bytes =
      into_first_packet(cl::write_client_demo(s), 1, {0x1C, 'T', 'E', 'X', 0x00, 0x00, 0x00, 0x20});
  check_path(read_all(bytes, cl::DemoFormat::client), s);
}

TEST(a_proxys_voice_frame_is_skipped) {
  const cl::DemoScript s = script();
  const std::vector<uint8_t> plain = cl::write_client_demo(s);
  uint32_t len = 0;
  std::memcpy(&len, plain.data() + 5, 4);
  std::vector<uint8_t> voice(35, 0x5A);
  voice[0] = 83;  // the message, a sequence byte, 33 bytes of speech
  check_path(read_all(into_first_packet(plain, len - 8, voice), cl::DemoFormat::client), s);
}

TEST(a_client_recording_whose_first_time_reads_as_a_music_line_is_a_client_recording) {
  // A time of about 552.16 s is the bytes '4', '\n', ...: the single-player demo's first line,
  // but the block length after it is no block's.
  const cl::DemoScript s = script();
  std::vector<uint8_t> bytes = cl::write_client_demo(s);
  const uint8_t t[4] = {0x34, 0x0A, 0x0A, 0x44};
  std::memcpy(bytes.data(), t, 4);
  check_path(read_all(bytes, cl::DemoFormat::client), s);
}

TEST(a_damaged_demo_is_refused_with_its_place) {
  std::vector<uint8_t> bytes = cl::write_single_demo(script());
  bytes[3 + 16 + 1 + 4 + 1] = 0x99;  // the level start's protocol number
  const Read r = read_all(bytes, cl::DemoFormat::single);
  CHECK(r.end == cl::DemoRead::error);
  CHECK(r.error.find("protocol") != std::string::npos);
  CHECK(r.error.find("at byte 3") != std::string::npos);

  std::vector<uint8_t> client = cl::write_client_demo(script());
  client[4] = 7;  // the first record's type
  cl::Demo d;
  std::string error;
  CHECK(!cl::open_demo(client, d, error));
  CHECK(!error.empty());

  // A file cut short ends at its last whole frame.
  std::vector<uint8_t> cut = cl::write_single_demo(script());
  cut.resize(cut.size() / 2);
  CHECK(read_all(cut, cl::DemoFormat::single).end == cl::DemoRead::end);
}

TEST(the_recordings_inside_the_packs_are_listed_by_their_names_there) {
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"demo1.dem", {1, 2, 3}},
                            {"demos/Final.DEM", {1, 2, 3, 4}},
                            {"maps/start.bsp", {1}},
                            {"demos/notes.txt", {1}}},
                           &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const std::vector<std::string> kinds = {".dem", ".mvd"};
  const std::vector<ge::vfs::FolderEntry> rows = cl::packed_demos(files.vfs, kinds);
  CHECK(rows.size() == 2);
  CHECK(rows[0].path == "demo1.dem" && rows[0].name == "demo1.dem" && rows[0].bytes == 3);
  CHECK(rows[1].path == "demos/final.dem" && rows[1].name == "final.dem" && !rows[1].folder);
}

TEST(the_search_path_finds_a_demo_with_or_without_its_extension) {
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"demo1.dem", cl::write_single_demo(script())},
                            {"demo2.rec", cl::write_client_demo(script())},
                            {"demo3.rec", cl::write_multiview_demo(script())}},
                           &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  for (const char* name : {"demo1", "demo1.dem", "demo2", "demo3"}) {
    cl::Timedemo t;
    CHECK_MSG(cl::timedemo_start(files, name, t, error), error);
    int frames = 0, levels = 0;
    for (;;) {
      const cl::TimedemoStep step = cl::timedemo_step(t, error);
      if (step == cl::TimedemoStep::end || step == cl::TimedemoStep::error) {
        CHECK_MSG(step == cl::TimedemoStep::end, error);
        break;
      }
      if (step == cl::TimedemoStep::new_level) levels++;
      frames++;
      cl::timedemo_mark(t, static_cast<uint64_t>(frames) * 5'000'000);
    }
    CHECK(levels == 1);
    CHECK(frames >= 90);
    // The first frames after a level are not timed; the rest are 5 ms each.
    CHECK(t.frame_s.size() == static_cast<size_t>(frames - cl::kSkipAfterLevel));
    CHECK(near(static_cast<float>(cl::bench_stats(t.frame_s).avg_fps), 200, 0.01f));
  }
  cl::Timedemo none;
  CHECK(!cl::timedemo_start(files, "demo9", none, error));
  CHECK(error.find("demo9") != std::string::npos);
  // The line is named for what asked: a playdemo that finds nothing says playdemo.
  CHECK(cl::demo_asked_by(false, true) == "playdemo: ");
  CHECK(cl::demo_asked_by(false, false) == "timedemo: ");
  CHECK(cl::demo_asked_by(true, true) == "menu_attract: ");

  // A file's path is read from disk and reported as that path.
  const std::string path = (std::filesystem::temp_directory_path() / "se_demo_test.dem").string();
  {
    const std::vector<uint8_t> b = cl::write_single_demo(script());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  }
  cl::Timedemo disk;
  CHECK_MSG(cl::timedemo_start(files, path, disk, error), error);
  CHECK(disk.found == path);
  std::filesystem::remove(path);
  CHECK(!cl::timedemo_start(files, path, disk, error));
  CHECK(error.find("no demo file at") != std::string::npos);
}

TEST(playback_keeps_the_demo_s_own_pace) {
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"match.rec", cl::write_multiview_demo(script())}}, &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  cl::Timedemo t;
  CHECK_MSG(cl::timedemo_start(files, "match", t, error), error);
  CHECK(cl::playdemo_step(t, 0, 1, error) == cl::TimedemoStep::new_level);
  const int64_t first = t.demo.state.frames;
  // Paused: the clock does not move, so no frame is read.
  CHECK(cl::playdemo_step(t, 1.0, 0, error) == cl::TimedemoStep::frame);
  CHECK(t.demo.state.frames == first);
  // At speed 1, 28 ms of wall time a step reads the recording's 14 ms frames two at a time; at
  // speed 2, four.
  CHECK(cl::playdemo_step(t, 0.028, 1, error) == cl::TimedemoStep::frame);
  CHECK(t.demo.state.frames == first + 2);
  CHECK(cl::playdemo_step(t, 0.028, 2, error) == cl::TimedemoStep::frame);
  CHECK(t.demo.state.frames == first + 6);
  int steps = 0;
  while (cl::playdemo_step(t, 0.028, 1, error) == cl::TimedemoStep::frame) steps++;
  CHECK_MSG(error.empty(), error);
  CHECK(steps >= 40 && steps <= 43);  // the other 83 frames and the end, two a step
  CHECK(t.frame_s.empty());           // playback times nothing
}

TEST(the_report_s_lows_are_the_slowest_frames_rate) {
  std::vector<double> f(1000, 0.004);                // 250 fps
  for (size_t i = 0; i < 10; i++) f[i * 97] = 0.02;  // 1% at 50 fps
  f[500] = 0.05;                                     // one hitch, 20 fps
  const cl::BenchStats s = cl::bench_stats(f);
  CHECK(s.frames == 1000);
  CHECK(near(static_cast<float>(s.max_fps), 250, 0.01f));
  CHECK(near(static_cast<float>(s.min_fps), 20, 0.01f));
  CHECK(near(static_cast<float>(s.low01_fps), 20, 0.01f));         // the one slowest frame
  CHECK(near(static_cast<float>(s.low1_fps), 10 / 0.23f, 0.01f));  // the hitch and nine 20 ms
  CHECK(near(static_cast<float>(s.p50_ms), 4, 1e-3f));
  CHECK(s.avg_fps < 250 && s.avg_fps > 200);
  const std::vector<std::string> lines = cl::bench_report("demo1", "test", s);
  CHECK(lines.size() == 3);
  CHECK(lines[1].find("average") != std::string::npos);
  CHECK(lines[2].find("1% low") != std::string::npos);
  CHECK(cl::bench_stats({}).frames == 0);
}

TEST(the_gpu_line_gives_the_median_span_or_says_it_was_not_measured) {
  cl::PassTimes p;
  CHECK(cl::span_report(p).find("not measured") != std::string::npos);
  for (int i = 0; i < 5; i++) cl::span_add(p, 6 + i);  // median 8
  cl::span_add(p, NAN);                                // not measured: left out
  CHECK(p.span_ms.size() == 5);
  CHECK(cl::span_report(p).find("median 8.00 ms") != std::string::npos);
}

TEST(the_passes_report_the_dearest_first_by_their_mean_a_timed_frame) {
  cl::PassTimes p;
  CHECK(cl::pass_report(p, 4).empty());
  for (int i = 0; i < 4; i++) cl::pass_add(p, "bsp", 1.0);  // 1 ms a frame
  cl::pass_add(p, "bsp.shadows", 6.0);                      // in one frame of four: 1.5 a frame
  cl::pass_add(p, "bsp.shadows", NAN);                      // not measured: left out
  const std::vector<std::string> lines = cl::pass_report(p, 4);
  CHECK(lines.size() == 3);
  CHECK(lines[1].find("bsp.shadows 1.500 ms; 6.000 ms in 1 of 4") != std::string::npos);
  CHECK(lines[2].find("bsp 1.000 ms; 1.000 ms in 4 of 4") != std::string::npos);
}

TEST(the_price_reads_each_saving_against_the_base_runs_either_side) {
  // The machine slows by 1 ms a run: the bracketing base runs take the drift out.
  const cl::PriceRun bases[] = {{"", 10, 8}, {"", 11, 9}, {"", 12, 10}, {"", 13, 11}};
  const cl::PriceRun off[] = {
      {"r_water", 9.5, 7.5}, {"r_shadows_live", 7.5, 5.5}, {"the HUD", 12.6, 10.5}};
  const std::vector<cl::Price> p = cl::prices(bases, off);
  CHECK(p.size() == 3);
  CHECK(p[0].name == "r_shadows_live" && p[0].frame_ms == 4 && p[0].span_ms == 4);
  CHECK(p[1].name == "r_water" && p[1].frame_ms == 1);
  CHECK(p[2].name == "the HUD" &&
        near(float(p[2].frame_ms), -0.1f, 1e-5f));  // under the noise: can be negative
  CHECK(cl::price_noise(bases) == 1);
  const std::vector<std::string> lines = cl::price_report(bases, p);
  CHECK(lines.size() == 4);
  CHECK(lines[0].find("10.00 to 13.00 ms over 4 runs") != std::string::npos);
  CHECK(lines[0].find("under 1.00 ms is noise") != std::string::npos);
  CHECK(lines[1].find("r_shadows_live off saves 4.00 ms") != std::string::npos);
}

}  // namespace

TEST(a_demo_keeps_the_sounds_each_frame_starts_and_the_level_s_loops) {
  const cl::DemoScript s = script();
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_single_demo(s), d, error));
  int started = 0;
  cl::DemoSound first;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    for (const cl::DemoSound& e : d.state.started) {
      if (started++ == 0) first = e;
    }
  }
  CHECK_MSG(error.empty(), error);
  CHECK(started == 9);  // the rocket's sound every tenth frame of 90
  CHECK(first.entity == 2 && first.channel == 1 && first.sound == 1);
  CHECK(near(first.volume, 200.0f / 255.0f, 1e-6f) && first.attenuation == 1.0f);
  CHECK(d.state.static_sounds.size() == 1);
  CHECK(d.state.static_sounds[0].sound == 2 && d.state.static_sounds[0].volume == 1.0f);
  CHECK(d.state.static_sounds[0].origin.x == 16);
}

TEST(a_voice_format_opens_on_its_header_and_a_wrong_header_is_refused) {
  const cl::DemoScript s = script();
  std::vector<uint8_t> bytes = cl::voice_header(cl::DemoFormat::client);
  const std::vector<uint8_t> plain = cl::write_client_demo(s);
  bytes.insert(bytes.end(), plain.begin(), plain.end());
  const Read r = read_all(bytes, cl::DemoFormat::client);
  check_path(r, s);
  CHECK(r.last.voice_format);
  // The header names a multiview recording, the records are a client's: refused.
  std::vector<uint8_t> wrong = bytes;
  wrong[5] = 2;
  cl::Demo d;
  std::string error;
  CHECK(!cl::open_demo(wrong, d, error));
  CHECK(error.find("multiview") != std::string::npos);
  wrong = bytes;
  wrong[4] = 9;  // a version this build does not read
  CHECK(!cl::open_demo(wrong, d, error));
  CHECK(error.find("version 9") != std::string::npos);
  CHECK(cl::voice_name("match.mvdv") && cl::voice_name("RED1.QWDV"));
  CHECK(!cl::voice_name("match.mvd") && !cl::voice_name("v"));
  CHECK(cl::voice_extension(cl::DemoFormat::multiview) == ".mvdv");
}

TEST(packed_names_and_the_archive_pick) {
  CHECK(cl::packed_extension(cl::DemoFormat::multiview, false) == ".mvdz");
  CHECK(cl::packed_extension(cl::DemoFormat::multiview, true) == ".mvdvz");
  CHECK(cl::packed_extension(cl::DemoFormat::client, true) == ".qwdvz");
  CHECK(cl::packed_extension(cl::DemoFormat::single, false) == ".demz");
  for (const char* yes : {"match.mvd", "DEMOS/Final.MVDVZ", "duel", "a.qwdz", "x.dem"})
    CHECK_MSG(cl::demo_name(yes), yes);
  for (const char* no : {"README", "readme.txt", "dir/notes.TXT", "file_id.diz", "shot.png",
                         "match.mvd.sha256", "info.nfo", "LICENSE"})
    CHECK_MSG(!cl::demo_name(no), no);
}

TEST(a_recording_keeps_its_server_s_game_folder_and_each_player_s_colours) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), d, error), error);
  CHECK_MSG(cl::next_frame(d, error) == cl::DemoRead::frame, error);
  CHECK(d.state.game == "baseline");
  for (size_t k = 0; k < 4; k++) {  // the writer's colours: slot k wears k + 2 over k + 3
    CHECK(d.state.top[k] == static_cast<int>(k) + 2);
    CHECK(d.state.bottom[k] == static_cast<int>(k) + 3);
  }
  CHECK(d.state.players[1].present && d.state.players[1].model > 0);  // drawn, not the eye
}

TEST(a_demo_plays_from_the_game_folder_its_server_ran_unless_another_was_asked) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "se_demo_game_dir_test";
  ge::test::clear_dir(root);
  fs::create_directories(root / "id1");
  fs::create_directories(root / "fortress");
  const std::string base = root.string();
  std::string note;
  // The mod's folder is there: the demo plays from it.
  CHECK(cl::demo_game_dir(base, "id1", "fortress", note) == "fortress" && note.empty());
  // A -game asked wins; the base and an unnamed folder change nothing.
  CHECK(cl::demo_game_dir(base, "arena", "fortress", note) == "arena" && note.empty());
  CHECK(cl::demo_game_dir(base, "id1", "id1", note) == "id1" && note.empty());
  CHECK(cl::demo_game_dir(base, "id1", "", note) == "id1" && note.empty());
  // A folder that is not there: the window's, with a line saying what to do.
  CHECK(cl::demo_game_dir(base, "id1", "ctf", note) == "id1");
  CHECK(note.find("ctf") != std::string::npos && note.find("-game ctf") != std::string::npos);
  // QuakeWorld's own folder missing: the base plays the demo whole, and nothing is said.
  CHECK(cl::demo_game_dir(base, "id1", "qw", note) == "id1" && note.empty());
  // A recording naming a path is never followed out of the base folder.
  CHECK(cl::demo_game_dir(base, "id1", "../fortress", note) == "id1");
  CHECK(cl::demo_game_dir(base, "id1", "..", note) == "id1");
  // The window's side: the mod's folder mounted once, said once, and let go for the base again.
  cl::SearchPath window;
  std::string error;
  CHECK_MSG(cl::open_game_dir(base, "id1", window, error), error);
  cl::DemoFolder f;
  cl::DemoState s;
  s.game = "fortress";
  std::vector<std::string> say;
  const cl::SearchPath* from = &cl::demo_folder(f, base, "id1", s, window, say);
  CHECK(from != &window && f.game == "fortress" && say.size() == 1);
  CHECK(from->folder == (root / "fortress").string());
  CHECK(&cl::demo_folder(f, base, "id1", s, window, say) == from && say.size() == 1);
  s.game = "ctf";  // not there: the window's, the note said once over two levels
  CHECK(&cl::demo_folder(f, base, "id1", s, window, say) == &window && !f.path);
  CHECK(&cl::demo_folder(f, base, "id1", s, window, say) == &window && say.size() == 2);
  ge::test::clear_dir(root);
}

TEST(a_demo_keeps_each_frame_s_printed_lines_for_the_player_it_follows) {
  std::string error;
  // The single-player demo prints once, halfway.
  cl::Demo single;
  CHECK_MSG(cl::open_demo(cl::write_single_demo(script()), single, error), error);
  std::vector<std::string> printed;
  while (cl::next_frame(single, error) == cl::DemoRead::frame)
    for (const cl::DemoPrint& p : single.state.prints) printed.push_back(p.text);
  CHECK(printed.size() == 1 && printed[0] == "halfway\n");
  // A multiview recording's print to slot 3 alone reaches the view riding slot 3, not slot 0.
  for (const int track : {0, 3}) {
    cl::Demo d;
    CHECK_MSG(cl::open_demo(cl::write_multiview_demo(script()), d, error), error);
    d.track = track;
    int seen = 0;
    while (cl::next_frame(d, error) == cl::DemoRead::frame)
      for (const cl::DemoPrint& p : d.state.prints)
        seen += p.text == "for slot 3\n" && p.level == 2;
    CHECK(seen == (track == 3 ? 1 : 0));
  }
}

TEST(a_multiview_recording_keeps_the_team_lines_sent_to_any_player) {
  // The print for slot 3 alone becomes a team line for slot 3 alone: a view riding slot 0 keeps
  // it too, since a watcher is told every team.
  std::vector<uint8_t> bytes = cl::write_multiview_demo(script());
  const std::string old_body = std::string("\x08\x02") + "for slot 3\n" + '\0';
  const auto at = std::search(bytes.begin(), bytes.end(), old_body.begin(), old_body.end());
  CHECK(at != bytes.end());
  if (at == bytes.end()) return;
  const std::string body = std::string("\x09") + "//tinfo 1 10 20 30 75 50 0 \"\"\n" + '\0';
  const auto size_at = at - 4;  // the record's size, little-endian, before its body
  *size_at = static_cast<uint8_t>(body.size());
  const auto from = bytes.erase(at, at + static_cast<long>(old_body.size()));
  bytes.insert(from, body.begin(), body.end());
  for (const int track : {0, 3}) {
    std::string error;
    cl::Demo d;
    CHECK_MSG(cl::open_demo(bytes, d, error), error);
    d.track = track;
    while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    }
    CHECK(d.state.team.at[1] > -1e8 && d.state.team.info[1].health == 75);
    CHECK(d.state.team.at[0] < -1e8);
  }
}

TEST(a_played_demo_gathers_what_the_frames_between_draws_carried) {
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"match.rec", cl::write_multiview_demo(script())}}, &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  cl::Timedemo t;
  CHECK_MSG(cl::timedemo_start(files, "match", t, error), error);
  t.demo.track = 3;
  t.hear = true;
  CHECK(cl::playdemo_step(t, 0, 1, error) == cl::TimedemoStep::new_level);
  // Each draw reads several frames (a tenth of a second at the 14 ms frames): the print halfway
  // is among what one of them gathered, and nothing else was printed before it.
  int draws = 0;
  while (t.heard.prints.empty() && draws++ < 100)
    CHECK(cl::playdemo_step(t, 0.1, 1, error) == cl::TimedemoStep::frame);
  CHECK(draws > 1 && t.demo.state.frames > draws);
  CHECK(t.heard.prints.size() == 1 && t.heard.prints[0].text == "for slot 3\n");
  // The window plays it and shows its line; what was gathered is emptied.
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  std::vector<std::string> lines;
  std::string centre;
  CHECK(!hearing.frame(t.demo.state, t.heard, 0.1f, lines, centre));
  CHECK(lines.size() == 1 && lines[0] == "for slot 3" && centre.empty());
  CHECK(t.heard.prints.empty() && t.heard.started.empty());
  // A seek back drops what it read past.
  CHECK(cl::demo_seek(t, 0, error) != cl::TimedemoStep::error);
  CHECK(t.heard.prints.empty());
}

TEST(a_played_demo_throws_each_blast_once_where_its_rocket_ended) {
  const cl::MatchScript match = cl::highlight_match();
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"match.mvd", cl::write_multiview_match(match)}}, &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  cl::Timedemo t;
  CHECK_MSG(cl::timedemo_start(files, "match", t, error), error);
  cl::DemoFx fx;
  int flying = 0, idle = 0;
  for (cl::TimedemoStep st = cl::playdemo_step(t, 0, 1, error);
       st == cl::TimedemoStep::frame || st == cl::TimedemoStep::new_level;
       st = cl::playdemo_step(t, 0.02, 1, error)) {
    const size_t before = fx.explosions.size();
    cl::demo_fx_frame(t.demo.state, fx);
    for (const cl::Missile& m : fx.missiles) flying += m.rocket && !m.grenade ? 1 : 0;
    if (fx.explosions.size() == before) idle++;
  }
  // Every rocket burst once, where it ended, though most draws read no frame of the 20 Hz match.
  CHECK(fx.explosions.size() == match.rockets.size());
  for (size_t k = 0; k < std::min(fx.explosions.size(), match.rockets.size()); k++) {
    CHECK(fx.explosions[k].x == match.rockets[k].end.x);
    CHECK(fx.explosions[k].y == match.rockets[k].end.y);
    CHECK(fx.explosions[k].z == match.rockets[k].end.z);
  }
  CHECK(idle > 0);
  CHECK(flying > 0);  // the rockets in flight, by their model's name: their trails
  CHECK(fx.effects.empty());
}

TEST(a_demo_s_temporary_entities_read_as_a_game_s_and_a_new_level_starts_them_again) {
  cl::DemoEffect shot;
  shot.kind = cl::DemoEffectKind::gunshot;
  shot.code = 2;
  shot.count = 7;
  shot.at = {16, 32, 48};
  const cl::Effect e = cl::effect_of(shot);
  CHECK(e.kind == cl::EffectKind::impact && e.count == 7 && e.code == 2 && e.at.y == 32);
  cl::Missile m;
  CHECK(cl::missile_model("progs/grenade.mdl", m) && m.rocket && m.grenade);
  CHECK(cl::missile_model("progs/spike.mdl", m) && !m.rocket);
  CHECK(!cl::missile_model("progs/player.mdl", m));
  cl::DemoState s;
  s.levels = 1;
  cl::DemoEffect blast;
  blast.kind = cl::DemoEffectKind::explosion;
  s.effects = {blast, shot};
  cl::DemoFx fx;
  cl::demo_fx_frame(s, fx);
  CHECK(fx.explosions.size() == 1 && fx.effects.size() == 1);
  s.effects.clear();
  s.levels = 2;
  cl::demo_fx_frame(s, fx);
  CHECK(fx.explosions.empty() && fx.effects.empty());
}

TEST(a_gun_s_flash_is_kept_by_its_slot_at_the_demo_s_time) {
  cl::Demo d;
  d.state.time = 12.5;
  const uint8_t bytes[] = {39, 3, 0, 39, 40, 0};  // slot 3's player (entity 3), then entity 40
  cl::DemoMsg m{.b = bytes};
  std::string error;
  CHECK(cl::read_client_messages(d, m, error));
  CHECK(d.state.flashed[2] == 12.5);
  for (size_t k = 0; k < 32; k++)
    if (k != 2) CHECK(d.state.flashed[k] == cl::kNeverFlashed);  // a monster's: no slot
}

TEST(a_line_printed_in_pieces_shows_as_one_line) {
  // A mod's death: the victim, the words, the killer (second colour) and the newline as four
  // prints, the newline only in a later frame.
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  cl::DemoState s;
  cl::DemoHeard h;
  std::vector<std::string> lines;
  std::string centre;
  h.prints = {{1, "Unnamned"}, {1, " takes a bullet in the chest from "}, {1, "\xCD\xE3\xC4"}};
  hearing.frame(s, h, 0.1f, lines, centre);
  CHECK(lines.empty());
  h.prints = {{1, "\n"}, {3, "Doomer: gg\nhalf"}};
  hearing.frame(s, h, 0.1f, lines, centre);
  CHECK(lines.size() == 2 && lines[0] == "Unnamned takes a bullet in the chest from McD");
  CHECK(lines.size() == 2 && lines[1] == "Doomer: gg");
  // A new demo starts without the last one's unended line.
  hearing.stop();
  h.prints = {{1, "next\n"}};
  hearing.frame(s, h, 0.1f, lines, centre);
  CHECK(lines.size() == 3 && lines[2] == "next");
}

TEST(a_demo_stopped_keeps_its_recordings_until_their_voices_have_faded) {
  // Escape stops a played demo while the audio thread still fades its voices: the recordings they
  // read must outlive the fade (freed at once, the render below reads freed memory under ASan).
  std::vector<float> hum(11025);
  for (size_t i = 0; i < hum.size(); i++) hum[i] = (i / 25) % 2 == 0 ? 0.3f : -0.3f;
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"sound/hum.wav", ge::audio::wav_bytes(hum, 1, 22050)}}, &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  cl::DemoState s;
  s.sounds = {"", "hum.wav"};
  s.entities.resize(4);
  hearing.level(s, files, nullptr);
  cl::DemoHeard h;
  cl::DemoSound hum_on;
  hum_on.entity = 1;
  hum_on.channel = 1;
  hum_on.sound = 1;
  hum_on.attenuation = 0;  // heard everywhere
  h.started.push_back(hum_on);
  std::vector<std::string> lines;
  std::string centre;
  hearing.frame(s, h, 0.01f, lines, centre);
  std::vector<float> out(size_t{2} * 960);
  synth.render(out.data(), 960);  // sounding
  CHECK(synth.stats().samples == 1);
  hearing.stop();
  CHECK(hearing.retired() == 1);  // its voice fades on: the recording kept
  synth.render(out.data(), 960);  // the fade reads it
  for (int i = 0; i < 25; i++) synth.render(out.data(), 960);
  CHECK(synth.stats().samples == 0);
  hearing.frame(s, h, 0.01f, lines, centre);
  CHECK(hearing.retired() == 0);  // faded: freed
}

TEST(a_players_own_sound_comes_from_its_models_folder_else_the_base_voice) {
  // Quake II's `*` names: the model's folder under players/ first, then the base voice under
  // sound/player/male/; a name in neither plays nothing, and none counts as missing at the level.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"players/female/pain25_1.wav", ge::audio::wav_bytes(tone, 1, 22050)},
                            {"sound/player/male/jump1.wav", ge::audio::wav_bytes(tone, 1, 22050)}},
                           &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  cl::DemoState s;
  s.sounds = {"", "*pain25_1.wav", "*jump1.wav", "*death1.wav"};
  s.looks[0] = "female/first";
  s.entities.resize(4);
  sounds.level(s, nullptr);
  CHECK(sounds.stats().missing == 0);
  std::vector<cl::DemoSound> started(3);
  for (int i = 0; i < 3; i++) {
    started[size_t(i)].entity = 1;
    started[size_t(i)].channel = i;
    started[size_t(i)].sound = i + 1;
  }
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 2, std::to_string(sounds.stats().started));
  s.looks[0] = "robot/first";  // a model without the pain: the base voice has none either
  sounds.frame(s, std::span<const cl::DemoSound>(started.data(), 2), {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 3, std::to_string(sounds.stats().started));
}

TEST(soundlist_lists_each_sound_read_with_its_length_and_the_missing_ones) {
  std::vector<float> tone(11025);
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"sound/world/land.wav", ge::audio::wav_bytes(tone, 1, 22050)}}, &pak,
                           &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  cl::DemoState s;
  s.sounds = {"", "world/land.wav", "world/gone.wav"};
  sounds.level(s, nullptr);
  const std::vector<std::string> lines = sounds.list_lines();
  std::string all;
  for (const std::string& l : lines) all += l + "\n";
  CHECK_MSG(lines.size() == 3, all);
  CHECK_MSG(all.find("  0.50 s 22050 Hz") != std::string::npos, all);
  CHECK_MSG(all.find("land.wav") != std::string::npos, all);
  CHECK_MSG(all.find("not found") != std::string::npos && all.find("gone.wav") != std::string::npos,
            all);
  CHECK_MSG(lines.back() == "1 sounds, 0.0 MB; 0 started, 0 loops", all);
}

TEST(cl_footsteps_0_starts_no_footstep_and_every_other_sound) {
  // Quake II's cl_footsteps: at 0 a player/step sound never starts; the rest play as before.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"sound/player/step1.wav", ge::audio::wav_bytes(tone, 1, 22050)},
                            {"sound/world/land.wav", ge::audio::wav_bytes(tone, 1, 22050)},
                            {"sound/weapons/marker.wav", ge::audio::wav_bytes(tone, 1, 22050)}},
                           &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  ge::classic::Q2FxSwitches q2;
  q2.footsteps = 0;
  sounds.switches_from(&q2);
  cl::DemoState s;
  s.sounds = {"", "player/step1.wav", "world/land.wav"};
  s.entities.resize(4);
  sounds.level(s, nullptr);
  std::vector<cl::DemoSound> started(2);
  for (int i = 0; i < 2; i++) {
    started[size_t(i)].entity = 1;
    started[size_t(i)].channel = i + 1;
    started[size_t(i)].sound = i + 1;
  }
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 1, std::to_string(sounds.stats().started));
  q2.footsteps = 1;
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 3, std::to_string(sounds.stats().started));
  // The hit's sound (temporary entity 128) only with cl_hit_markers 2, the default.
  cl::DemoSound hit;
  hit.name = "weapons/marker.wav";
  hit.attenuation = 0;
  q2.hit_markers = 1;
  sounds.frame(s, std::span<const cl::DemoSound>(&hit, 1), {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 3, std::to_string(sounds.stats().started));
  q2.hit_markers = 2;
  sounds.frame(s, std::span<const cl::DemoSound>(&hit, 1), {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 4, std::to_string(sounds.stats().started));
}

TEST(an_entitys_loop_plays_while_it_carries_it_and_stops_when_it_does_not) {
  // Quake II's entity loops: a rocket's roar starts with the entity, holds one slot frame after
  // frame, changes with the field, and stops when the field clears or the entity goes; a loop far
  // away keeps its slot, quiet, and is heard as it comes near. The file has no loop point: an
  // entity's loop goes round the whole of it.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"sound/weapons/rockfly.wav", ge::audio::wav_bytes(tone, 1, 22050)},
                            {"sound/world/amb10.wav", ge::audio::wav_bytes(tone, 1, 22050)}},
                           &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  cl::DemoState s;
  s.sounds = {"", "weapons/rockfly.wav", "world/amb10.wav"};
  s.entities.resize(8);
  sounds.level(s, nullptr);
  cl::DemoEntity& e = s.entities[5];
  e.present = true;
  e.origin = {100, 0, 0};
  e.loop = 1;
  const auto playing = [&synth] {
    std::vector<float> out(size_t{2} * 480);
    synth.render(out.data(), 480);
    return synth.stats().samples;
  };
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 1);
  CHECK(playing() == 1);
  for (int i = 0; i < 5; i++) sounds.frame(s, {}, {}, 1, 0.01f);  // held, not started again
  CHECK_MSG(sounds.stats().entity_loops == 1, std::to_string(sounds.stats().entity_loops));
  CHECK(playing() == 1);
  e.loop = 2;  // another loop: the first replaced
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 2);
  for (int i = 0; i < 30; i++) playing();
  CHECK(playing() == 1);
  e.loop = 0;  // the field cleared: silent
  sounds.frame(s, {}, {}, 1, 0.01f);
  for (int i = 0; i < 30; i++) playing();  // its fade out (150 ms)
  CHECK(playing() == 0);
  e.loop = 1;
  e.origin = {5000, 0, 0};  // far past its earshot: kept, quiet
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 3);
  e.origin = {200, 0, 0};
  for (int i = 0; i < 10; i++) sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 3);
  for (int i = 0; i < 20; i++) playing();  // past the file's end (0.2 s): still going round
  CHECK(playing() == 1);
  e.present = false;  // the entity gone: its loop with it
  sounds.frame(s, {}, {}, 1, 0.01f);
  for (int i = 0; i < 30; i++) playing();  // its fade out (150 ms)
  CHECK(playing() == 0);
  // Quake II's s_ambient: 0 none, 2 only an entity with a model, 3 only the listener's own.
  ge::classic::Q2FxSwitches q2;
  sounds.switches_from(&q2);
  e.present = true;
  q2.ambient = 2;  // a speaker with no model: silent
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 3);
  e.model = 4;
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().entity_loops == 4);
  q2.ambient = 3;  // the listener is entity 1, the loop entity 5's: stopped
  sounds.frame(s, {}, {}, 1, 0.01f);
  for (int i = 0; i < 30; i++) playing();
  CHECK(playing() == 0);
  sounds.frame(s, {}, {}, 5, 0.01f);  // heard as entity 5: its own
  CHECK(sounds.stats().entity_loops == 5);
  q2.ambient = 0;
  sounds.frame(s, {}, {}, 5, 0.01f);
  for (int i = 0; i < 30; i++) playing();
  CHECK(playing() == 0);
}

TEST(a_level_s_loop_that_lost_its_slot_starts_again_when_one_frees) {
  // A static loop (a torch, a hum) holds a slot for the level; a burst of louder sounds can take
  // it, and it starts again once one of theirs ends, counted once. A one-shot static plays once.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  std::vector<uint8_t> hum = ge::audio::wav_bytes(tone, 1, 22050);
  const uint8_t cue[] = {'c', 'u', 'e', ' ', 28,  0,   0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0,
                         0,   0,   'd', 'a', 't', 'a', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  hum.insert(hum.end(), std::begin(cue), std::end(cue));  // looped from its first frame
  const uint32_t riff = static_cast<uint32_t>(hum.size() - 8);
  for (size_t b = 0; b < 4; b++) hum[4 + b] = static_cast<uint8_t>(riff >> (8 * b));
  std::vector<float> click(441, 0.5f);
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak(
      {{"sound/hum.wav", hum}, {"sound/click.wav", ge::audio::wav_bytes(click, 1, 22050)}}, &pak,
      &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  cl::DemoState s;
  s.sounds = {"", "hum.wav", "click.wav"};
  s.entities.resize(4);
  s.static_sounds.resize(2);
  s.static_sounds[0].sound = 1;
  s.static_sounds[0].origin = {2000, 0, 0};  // far off: quieter than any click
  s.static_sounds[1].sound = 2;              // a one-shot
  sounds.level(s, nullptr);
  const auto render = [&synth](int n) {
    std::vector<float> out(size_t{2} * 480);
    for (int i = 0; i < n; i++) synth.render(out.data(), 480);
    return synth.stats().samples;
  };
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK(sounds.stats().loops == 2);
  CHECK(render(1) == 2);
  render(10);  // the one-shot ends (20 ms)
  sounds.frame(s, {}, {}, 1, 0.01f);
  CHECK_MSG(render(1) == 1, "the one-shot static is not played again");
  std::vector<cl::DemoSound> burst(size_t{cl::kDemoChannels});  // every slot, the hum's too
  for (size_t i = 0; i < burst.size(); i++) {
    burst[i].entity = 1;
    burst[i].sound = 2;
    burst[i].attenuation = 0;
  }
  sounds.frame(s, burst, {}, 1, 0.01f);
  CHECK(render(1) >= cl::kDemoChannels);  // the clicks (and the hum fading out)
  render(10);                             // the clicks end
  sounds.frame(s, {}, {}, 1, 0.01f);      // their slots freed
  CHECK(render(1) == 0);
  sounds.frame(s, {}, {}, 1, 0.01f);  // a slot free: the hum again
  CHECK_MSG(render(1) == 1, std::to_string(synth.stats().samples));
  CHECK(sounds.stats().loops == 2);  // counted once
}

TEST(s_upscale_plays_the_enhanced_cache_s_copy_and_the_pack_s_without_it) {
  // The pack holds `sound/a.wav`; the enhanced cache only `b.wav`, a sound the pack lacks, so which
  // copy was read shows in the level's count of missing sounds. With the switch on both are found
  // (`a` from the pack, the cache having none); off, `b` is missing.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  cl::SearchPath files;
  std::string error;
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"sound/a.wav", ge::audio::wav_bytes(tone, 1, 22050)}}, &pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const std::filesystem::path cache =
      std::filesystem::temp_directory_path() / "ge_ce_sounds_test_cache";
  ge::test::clear_dir(cache);
  std::filesystem::create_directories(cache / "sounds");
  {
    const std::vector<uint8_t> wav = ge::audio::wav_bytes(tone, 1, 48000);
    std::ofstream(cache / "sounds" / "b.wav", std::ios::binary)
        .write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
  }
  cl::DemoState s;
  s.sounds = {"", "a.wav", "b.wav"};
  const auto missing = [&](bool on) {
    ge::audio::Synth synth;
    cl::DemoSounds sounds(synth, files);
    sounds.enhance_from(&on, cache);
    sounds.level(s, nullptr);
    return sounds.stats().missing;
  };
  CHECK_MSG(missing(true) == 0, std::to_string(missing(true)));
  CHECK_MSG(missing(false) == 1, std::to_string(missing(false)));
  // Turned on mid-level: the next frame reads the list again, and `b` plays.
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  bool on = false;
  sounds.enhance_from(&on, cache);
  sounds.level(s, nullptr);
  CHECK(sounds.stats().missing == 1);
  std::vector<cl::DemoSound> started(1);
  started[0].entity = 1;
  started[0].sound = 2;
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK(sounds.stats().started == 0);
  on = true;
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK_MSG(sounds.stats().started == 1, std::to_string(sounds.stats().started));
  // A name that climbs out of the cache's folder is never read there.
  std::vector<uint8_t> wav;
  CHECK(!ge::classic::cached_sound(cache, "../sounds/b.wav", &wav));
  CHECK(ge::classic::cached_sound(cache, "b.wav", &wav) && !wav.empty());
  // The cache keeps the pack's spelling; the game's name may differ in case.
  std::filesystem::create_directories(cache / "sounds" / "Weapons");
  std::filesystem::copy_file(cache / "sounds" / "b.wav",
                             cache / "sounds" / "Weapons" / "Rock1.wav");
  wav.clear();
  CHECK(ge::classic::cached_sound(cache, "weapons/rock1.wav", &wav) && !wav.empty());
  CHECK(!ge::classic::cached_sound(cache, "weapons/rock2.wav", &wav));
  ge::test::clear_dir(cache);
}

TEST(a_printed_line_shows_without_the_charset_s_own_letters) {
  // A death and a chat line: the second colour's letters (high bit), the bracket and digit glyphs,
  // a chat marker, two lines and an empty one.
  const std::string text = std::string("\x01") + "\xD3niket" + " rides \x10" + "\x13\x12" + "\x11" +
                           "'s rocket\n\nDoomer: gg\n";
  const std::vector<std::string> lines = cl::print_lines(text);
  CHECK(lines.size() == 2);
  CHECK(lines.size() == 2 && lines[0] == "Sniket rides [10]'s rocket");
  CHECK(lines.size() == 2 && lines[1] == "Doomer: gg");
  // A team line with a client's colour marks: the words stay.
  const std::vector<std::string> team =
      cl::print_lines("(sai): {&c80fsai}{&cfff} {&c05fquad&cfff} at [{quad}]&r\n");
  CHECK(team.size() == 1 && team[0] == "(sai): sai quad at [quad]");
  // A canned team message: its short name drawn over the `(name): `.
  const std::vector<std::string> canned = cl::print_lines("(Sailor): \rSai: {&c0b0safe&cfff}\n");
  CHECK_MSG(canned.size() == 1 && canned[0] == "Sai: safe", canned.empty() ? "" : canned[0]);
}

// Quake's own effects in a recorded demo: explosion2 (12) keeps its colours and is drawn with the
// other effects, a program's burst keeps any colour (a count of 255 is an explosion), the
// grappling beam (13) is a beam.
TEST(a_demo_keeps_explosion2_s_colours_bursts_of_any_colour_and_the_grappling_beam) {
  std::vector<uint8_t> msg;
  const auto coord = [&](float v) {
    const auto q = static_cast<int16_t>(v * 8);
    msg.push_back(static_cast<uint8_t>(q & 255));
    msg.push_back(static_cast<uint8_t>((q >> 8) & 255));
  };
  msg.push_back(23);  // temporary entity: explosion2 at (8, 16, 24), colours 224 .. 231
  msg.push_back(12);
  coord(8), coord(16), coord(24);
  msg.push_back(224);
  msg.push_back(8);
  msg.push_back(23);  // the grappling beam of entity 3 from (0, 0, 0) to (64, 0, 0)
  msg.push_back(13);
  msg.push_back(3), msg.push_back(0);
  coord(0), coord(0), coord(0), coord(64), coord(0), coord(0);
  for (const int count : {20, 255}) {  // a burst of colour 100, then a count of 255
    msg.push_back(18);
    coord(32), coord(0), coord(0);
    msg.push_back(16), msg.push_back(0), msg.push_back(0);
    msg.push_back(static_cast<uint8_t>(count));
    msg.push_back(100);
  }
  std::vector<uint8_t> bytes = {'-', '1', '\n'};
  const auto put32 = [&](uint32_t x) {
    for (int k = 0; k < 4; k++) bytes.push_back(static_cast<uint8_t>(x >> (8 * k)));
  };
  put32(static_cast<uint32_t>(msg.size()));
  for (int k = 0; k < 3; k++) put32(0);  // the view angles
  bytes.insert(bytes.end(), msg.begin(), msg.end());
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(std::move(bytes), d, error), error);
  CHECK(d.state.format == cl::DemoFormat::single);
  CHECK_MSG(cl::next_frame(d, error) == cl::DemoRead::frame, error);
  const std::vector<cl::DemoEffect>& got = d.state.effects;
  CHECK(got.size() == 4);
  if (got.size() != 4) return;
  CHECK(got[0].kind == cl::DemoEffectKind::explosion && got[0].code == 12);
  CHECK(got[0].colour == 224 && got[0].count == 8 && got[0].at.y == 16);
  CHECK(got[1].kind == cl::DemoEffectKind::beam && got[1].code == 13 && got[1].entity == 3);
  CHECK(got[1].end.x == 64);
  CHECK(got[2].kind == cl::DemoEffectKind::burst && got[2].colour == 100 && got[2].count == 20);
  CHECK(got[2].way.x == 1);
  CHECK(got[3].kind == cl::DemoEffectKind::explosion && got[3].code == 3);
  d.state.levels = 1;
  cl::DemoFx fx;
  cl::demo_fx_frame(d.state, fx);
  CHECK(fx.explosions.size() == 1);  // the burst of 255; explosion2 is drawn with the effects
  CHECK(fx.effects.size() == 3);
  if (fx.effects.size() == 3) {
    CHECK(fx.effects[0].kind == cl::EffectKind::explosion && fx.effects[0].colour == 224);
    CHECK(fx.effects[2].kind == cl::EffectKind::burst && fx.effects[2].colour == 100);
  }
}

TEST(a_multiview_recording_counts_its_match_starts) {
  cl::DemoScript s = script();
  s.stuffed = {{1, "//ktx matchstart\n"}, {2, "//other line\n"}};
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_demo(s), d, error), error);
  CHECK(d.state.match_starts == 0);
  cl::DemoRead end;
  while ((end = cl::next_frame(d, error)) == cl::DemoRead::frame) {
  }
  CHECK_MSG(end == cl::DemoRead::end, error);
  CHECK_MSG(d.state.match_starts == 1, "one start marker read, the other line not one");
}

// A map run from a cfg as the title's demo is about to start is not held behind the whole demo:
// the demo gives way to anything else asked for, and to nothing when nothing was.
TEST(a_title_demo_gives_way_to_a_map_asked_for_before_it_starts) {
  using shooters_edge::client::AskedElsewhere;
  using shooters_edge::client::demo_gives_way;
  CHECK(!demo_gives_way(AskedElsewhere{}));
  CHECK(demo_gives_way(AskedElsewhere{.map = true}));
  CHECK(demo_gives_way(AskedElsewhere{.save = true}));
  CHECK(demo_gives_way(AskedElsewhere{.folder = true}));
  CHECK(demo_gives_way(AskedElsewhere{.joined = true}));
  CHECK(demo_gives_way(AskedElsewhere{.demo = true}));
  // The menu is put away for a map or a recording asked for, not for the title's own recording.
  using shooters_edge::client::menu_gives_way;
  CHECK(menu_gives_way(AskedElsewhere{.map = true}, false));
  CHECK(menu_gives_way(AskedElsewhere{.demo = true}, false));
  CHECK(!menu_gives_way(AskedElsewhere{.demo = true}, true));
  CHECK(!menu_gives_way(AskedElsewhere{.save = true}, false));
  // A server joined puts the menu away, but the server browser decides for itself.
  CHECK(menu_gives_way(AskedElsewhere{.joined = true}, true));
  CHECK(!menu_gives_way(AskedElsewhere{.joined = true}, false, true));
}

// A recording's player in a pool, read off the level's point hull (Quake's and QuakeWorld's
// streams do not say it): the feet, the waist and the eyes as a local game counts them.
TEST(the_liquid_a_recordings_player_stands_in) {
  sh::Brush pool;
  pool.contents = sh::kContentsSlime;
  pool.planes = {{{1, 0, 0}, 256},  {{-1, 0, 0}, 256}, {{0, 1, 0}, 256},
                 {{0, -1, 0}, 256}, {{0, 0, 1}, 40},   {{0, 0, -1}, 64}};
  const sh::HullData data = sh::build_point_hull({pool});
  sh::BspWorld world;
  world.models.emplace_back();
  world.models[0].hulls[0] = data.hull();
  cl::DemoState s;
  s.protocol = 28;
  s.view_height = 22;
  const auto level = [&](float origin_z) {
    s.eye = {0, 0, origin_z + 22};
    shooters_edge::hud::Status h;
    cl::demo_liquid(h, s, world);
    return std::to_string(h.water_level) + " " + std::to_string(h.liquid);
  };
  CHECK_MSG(level(100) == "0 0", level(100));  // above it
  CHECK_MSG(level(60) == "1 2", level(60));    // the feet (36) in the slime
  CHECK_MSG(level(30) == "2 2", level(30));    // the waist (34) too
  CHECK_MSG(level(10) == "3 2", level(10));    // over the eyes (32)
  s.protocol = 34;                             // Quake II's frame says it: left alone
  CHECK(level(10) == "0 0");
}
