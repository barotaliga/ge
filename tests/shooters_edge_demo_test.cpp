// Every demo format read back frame by frame: single player, client and multiview recordings,
// the look bytes, a damaged recording refused with its place, older protocols; demos found in the
// packs and on the search path; playback's pace and the timedemo's report.
//
// ge:summary Tests: every demo format read back frame by frame, demos found, the fps report
// ge:keywords test demo dem qwd mvd read-back multiview damaged protocol search-path timedemo
// ge:keywords report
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
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q1/client/q1_demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace sh = ge::shooter;

cl::DemoScript script() { return cl::loop_script("halls", {128, 192, 24}, 64, 90); }

// Every frame of `bytes` read; the eyes and angles in order.
struct Read {
  std::vector<sh::Vec3f> eyes, angles;
  std::vector<bool> unset;  // each frame's eye_unset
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
    r.unset.push_back(d.state.eye_unset);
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

}  // namespace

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

// Until a frame places the eye (the view entity or player sent), it stands at the map's origin and
// the reader says so: the window draws no world from there (main_watch.cpp). Every placed eye is
// the script's.
TEST(no_frame_says_its_eye_is_placed_before_the_player_comes) {
  const cl::DemoScript s = script();
  const struct {
    std::vector<uint8_t> bytes;
    cl::DemoFormat format;
  } demos[] = {{cl::write_single_demo(s), cl::DemoFormat::single},
               {cl::write_client_demo(s), cl::DemoFormat::client},
               {cl::write_multiview_demo(s), cl::DemoFormat::multiview}};
  for (const auto& demo : demos) {
    const Read r = read_all(demo.bytes, demo.format);
    CHECK_MSG(r.end == cl::DemoRead::end, r.error);
    CHECK(!r.unset.empty() && !r.unset.back());
    for (size_t i = 0; i < r.eyes.size(); i++) {
      if (r.unset[i]) continue;
      const sh::Vec3f e = r.eyes[i];
      CHECK_MSG(!(e.x == 0 && e.y == 0), "frame " + std::to_string(i) + " placed at the origin");
    }
  }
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

// A packet states everyone its recorder may see: one it leaves out is nowhere, and does not stand
// where he was last seen.
TEST(a_player_out_of_the_recorders_sight_stands_nowhere) {
  cl::DemoScript s = script();
  s.in_sight = {10, 30};
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_client_demo(s), d, error), error);
  int seen = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    if (d.state.players[1].present) seen++;
    CHECK(d.state.players[1].present == (d.state.players[1].model > 0));
  }
  CHECK_MSG(seen == 20, std::to_string(seen));
  CHECK(d.state.players[0].present);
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
