// Tests: the game being played recorded (client/listen/listen_record.hpp). The listen server on the
// fixture halls, the player walking onto the rocket launcher and firing it, recorded packed and
// plain from the same seed: the packed file unpacks to exactly the plain bytes, is far smaller,
// and plays back as a multiview recording of the map with the player where the server had him,
// his stats, his rocket's explosion and as many frames as were recorded. The file side: `record`
// writes the demo series `<game folder>/<name>.geds`, a level after a map change goes on in it,
// `stop` closes it and names it, the game left closes it too, a bad name or no folder is refused,
// and the file found by name plays its levels in order.
//
// ge:summary Tests: record and stop on the listen game, packed and plain, played back
// ge:keywords test record stop listen-record mvdz multiview packed playback round-trip
// ge:skill shooter replay testing
#include <algorithm>
#include <bit>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "replay/series.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace fs = std::filesystem;

br::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

std::vector<uint8_t> halls() {
  br::Fixture f = br::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bytes, &error), error);
  return bytes;
}

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

cl::SearchPath halls_files() {
  cl::SearchPath files;
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", halls()}}, &pak, &error), error);
  CHECK_MSG(cl::add_archive(files, "pak0.pak", pak, error), error);
  return files;
}

bool start(cl::Listen& l, const cl::SearchPath& files) {
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  const bool ok =
      cl::listen_start(l, baseline(), std::move(map), shooters_edge::net::listen_options(), error);
  CHECK_MSG(ok, error);
  return ok;
}

// The scripted session: onto the launcher, the launcher in hand, a rocket at the far wall.
// `each` runs after every frame.
template <typename F>
void play(cl::Listen& l, F each) {
  sh::MoveCmd idle;
  const auto run = [&](int frames, sh::MoveCmd cmd) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      each();
    }
  };
  run(80, idle);
  l.impulse = 7;
  run(80, idle);
  sh::MoveCmd fire;
  fire.buttons = sh::kButtonAttack;
  run(2, fire);
  run(120, idle);
}

struct Recorded {
  std::vector<uint8_t> bytes;
  int64_t frames = 0, plain = 0;
  sh::Vec3f last_origin;
  float last_health = 0;
};

Recorded record_session(int level, const ge::classic::Locs* places = nullptr) {
  Recorded out;
  const cl::SearchPath files = halls_files();
  cl::Listen l;
  if (!start(l, files)) return out;
  cl::ListenRecorder r;
  r.places = places;
  cl::record_listen_begin(r, l, level);
  play(l, [&] {
    cl::record_listen_frame(r, l);
    out.bytes.insert(out.bytes.end(), r.ready.begin(), r.ready.end());
    r.ready.clear();
  });
  out.last_origin = l.server->sv.edicts[1].origin;
  out.last_health = l.server->sv.edicts[1].health;
  cl::record_listen_end(r);
  out.bytes.insert(out.bytes.end(), r.ready.begin(), r.ready.end());
  out.frames = r.frames;
  out.plain = r.plain;
  return out;
}

const Recorded& plain() {
  static const Recorded r = record_session(0);
  return r;
}
const Recorded& packed() {
  static const Recorded r = record_session(cl::kDefaultPackLevel);
  return r;
}

}  // namespace

TEST(a_packed_recording_unpacks_to_the_plain_one) {
  CHECK(plain().frames == 282 && packed().frames == 282);
  CHECK(static_cast<int64_t>(plain().bytes.size()) == plain().plain);
  ge::vfs::Unpacked u;
  std::string error;
  CHECK_MSG(ge::vfs::unpack_one(packed().bytes, u, error), error);
  CHECK(u.bytes == plain().bytes);
  CHECK(u.layers == std::vector<ge::vfs::Wrapping>{ge::vfs::Wrapping::zstd});
  CHECK(!u.truncated);
  // A recording repeats itself frame to frame; the packed file is a small part of the plain.
  CHECK_MSG(packed().bytes.size() * 8 < plain().bytes.size(),
            std::to_string(packed().bytes.size()) + " of " + std::to_string(plain().bytes.size()));
}

TEST(a_recording_plays_back_as_the_server_had_it) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(packed().bytes, d, error), error);
  CHECK(d.state.format == cl::DemoFormat::multiview);
  CHECK(d.layers == std::vector<ge::vfs::Wrapping>{ge::vfs::Wrapping::zstd});
  int64_t frames = 0;
  for (;;) {
    const cl::DemoRead r = cl::next_frame(d, error);
    CHECK_MSG(r != cl::DemoRead::error, error);
    if (r != cl::DemoRead::frame) break;
    frames++;
  }
  CHECK_MSG(d.state.map == "halls", d.state.map);
  CHECK_MSG(frames >= packed().frames, std::to_string(frames));
  CHECK(d.state.players.size() > 0 && d.state.players[0].present);
  const sh::Vec3f o = d.state.players[0].origin;
  const sh::Vec3f s = packed().last_origin;
  CHECK_MSG(std::abs(o.x - s.x) <= 0.125f && std::abs(o.y - s.y) <= 0.125f &&
                std::abs(o.z - s.z) <= 0.125f,
            std::to_string(o.x) + " " + std::to_string(o.y) + " " + std::to_string(o.z));
  CHECK(d.state.stats[0] == static_cast<int32_t>(packed().last_health));
  CHECK(d.state.stats[10] != 0);                                          // the launcher in hand
  const auto view = static_cast<size_t>(d.state.stats[cl::kStatWeapon]);  // and drawn there
  CHECK_MSG(view > 0 && view < d.state.models.size() &&
                d.state.models[view].find("v_rock2") != std::string::npos,
            std::to_string(view));
  CHECK(!d.state.names[0].empty());
}

TEST(a_level_of_more_than_256_models_records_and_plays_back_whole) {
  // The halls with 600 models listed, the player drawn as number 300, a thing numbered past 512
  // with a model past 255, one with a model a byte holds, and a static.
  constexpr int kHisModel = 300, kFar = 700, kFarther = 1000, kModel = 599;
  const cl::SearchPath files = halls_files();
  cl::Listen l;
  if (!start(l, files)) return;
  sv::RulesCommon& s = *l.server;
  while (s.models.size() < 600)
    s.models.push_back("progs/thing" + std::to_string(s.models.size()) + ".mdl");
  for (int e = s.sv.num_edicts; e <= kFarther; e++) s.sv.edicts[static_cast<size_t>(e)].free = true;
  s.sv.num_edicts = kFarther + 1;
  const auto put = [&](int e, int model, sh::Vec3f origin) {
    sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    ed.free = false;
    ed.modelindex = model;
    ed.origin = origin;
    ge::quakec::Vm& vm = *cl::program_vm(l);  // drawn when the program names a model for it too
    *ge::quakec::entity_field(vm, e, ge::quakec::kFModelindex) =
        std::bit_cast<uint32_t>(static_cast<float>(model));
    *ge::quakec::entity_field(vm, e, ge::quakec::kFModel) =
        static_cast<uint32_t>(ge::quakec::engine_string(vm, "progs/thing.mdl"));
  };
  put(kFar, kModel, {64, 32, 16});
  put(kFar + 1, 7, {80, 32, 16});
  put(kFarther, 256, {96, 32, 16});
  sv::StaticEntity torch;
  torch.modelindex = 400;
  torch.origin = {8, 16, 24};
  s.statics.push_back(torch);
  s.sv.edicts[1].modelindex = kHisModel;
  cl::ListenRecorder r;
  std::vector<uint8_t> bytes;
  cl::record_listen_begin(r, l, 0);
  for (int i = 0; i < 4; i++) {
    s.sv.time += 0.05;
    cl::record_listen_frame(r, l);
  }
  cl::record_listen_end(r);
  bytes.insert(bytes.end(), r.ready.begin(), r.ready.end());

  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  cl::DemoRead read = cl::DemoRead::frame;
  while (read == cl::DemoRead::frame) read = cl::next_frame(d, error);
  CHECK_MSG(read == cl::DemoRead::end, error);
  CHECK_MSG(d.state.models.size() == 600, std::to_string(d.state.models.size()));
  CHECK(d.state.models == s.models);
  CHECK_MSG(d.state.players[0].model == kHisModel, std::to_string(d.state.players[0].model));
  CHECK(d.state.players[0].skin == 0);
  const auto held = [&](int e, int model, float x) {
    const auto at = static_cast<size_t>(e);
    if (at >= d.state.entities.size()) return false;
    const cl::DemoEntity& t = d.state.entities[at];
    return t.present && t.model == model && t.origin.x == x;
  };
  CHECK(held(kFar, kModel, 64) && held(kFar + 1, 7, 80) && held(kFarther, 256, 96));
  CHECK(!d.state.statics.empty() && d.state.statics.back().model == 400 &&
        d.state.statics.back().origin.z == 24);
  // The replay file it is kept in gives back every byte.
  std::vector<uint8_t> file, back;
  CHECK_MSG(cl::pack_demo(bytes, file, error), error);
  CHECK_MSG(cl::unpack_demo(file, back, error), error);
  CHECK(back == bytes);
}

TEST(record_and_stop_write_a_file_that_plays_by_name) {
  const fs::path root = fs::temp_directory_path() / "ge_listen_record_test";
  std::error_code stale;
  fs::remove_all(root, stale);  // a failed run's folder, if any
  fs::create_directories(root / "id1");
  {
    std::vector<uint8_t> pak;
    std::string error;
    CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", halls()}}, &pak, &error), error);
    std::ofstream(root / "id1" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  cl::SearchPath files;
  {
    std::string error;
    CHECK_MSG(cl::open_game_dir(root.string(), "", files, error), error);
  }
  cl::Listen l;
  if (!start(l, files)) return;
  cl::ListenRecorder r;
  cl::RecordSettings s;
  ge::console::Console con;
  cl::add_record_commands(con, r, l, files, s);
  con.execute("record bad/name");
  CHECK(!r.on);
  con.execute("stop");
  con.execute("record match1");
  CHECK(r.on);
  CHECK_MSG(r.path == (fs::path(files.folder) / "match1.geds").string(), r.path);
  con.execute("record again");
  CHECK_MSG(con.output().back().find("Already recording") != std::string::npos,
            con.output().back());
  play(l, [&] { cl::record_tick(r, l, 1, con); });
  // A map change: the level is added to the series and the next goes on in the same file.
  l.map_changed = true;
  cl::record_tick(r, l, 0, con);
  l.map_changed = false;
  CHECK(r.on && r.entries == 1);
  CHECK_MSG(con.output().back().find("kept in match1.geds (1 level so far)") != std::string::npos,
            con.output().back());
  play(l, [&] { cl::record_tick(r, l, 1, con); });
  con.execute("stop");
  CHECK(!r.on);
  CHECK_MSG(
      con.output().back().find("recorded ") == 0 &&
          con.output().back().find("2 levels") != std::string::npos &&
          con.output().back().find("Type \"playdemo match1\" to watch it.") != std::string::npos &&
          con.output().back().find('`') == std::string::npos,  // a player's words
      con.output().back());
  CHECK(fs::file_size(r.path) == static_cast<uintmax_t>(r.written));
  std::vector<uint8_t> bytes;
  {
    std::ifstream in(r.path, std::ios::binary);  // closed here: Windows removes no open file
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  CHECK(r.total_frames == 2 * packed().frames);  // the same session twice, a frame a server frame
  ge::replay::SeriesView series;
  std::string error;
  CHECK_MSG(ge::replay::read_series(bytes, series, error), error);
  CHECK(series.cut.empty() && series.entries.size() == 2);
  CHECK(ge::replay::meta_get(series.meta, ge::replay::kSeriesTitle) == "match1");
  CHECK(series.entries.size() == 2 && series.entries[1].name == "02-halls");
  // Played by its name, as `playdemo match1` finds it: the first level, then the second.
  std::vector<uint8_t> found_bytes;
  std::string found;
  CHECK_MSG(cl::find_demo(files, "match1", shooters_edge::profiles::q1_game().demo_extensions,
                          found_bytes, found, error),
            error);
  CHECK(found_bytes == bytes);
  cl::Demo d;
  CHECK_MSG(cl::open_demo(found_bytes, d, error), error);
  CHECK(d.series != nullptr && d.series_at == 0 && d.state.format == cl::DemoFormat::multiview);
  int read = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) read++;
  CHECK_MSG(cl::demo_series_next(d, error) == 1, error);
  CHECK(d.series_at == 1);
  while (cl::next_frame(d, error) == cl::DemoRead::frame) read++;
  CHECK(cl::demo_series_next(d, error) == 0);
  CHECK_MSG(read >= 2 * packed().frames, std::to_string(read));
  // The demo player runs on from the first level into the second as a new level of one run.
  cl::Timedemo t;
  CHECK_MSG(cl::open_demo(found_bytes, t.demo, error), error);
  t.start = t.demo;
  t.active = true;
  int levels = 0, steps = 0;
  bool begun = false;
  for (cl::TimedemoStep st = cl::TimedemoStep::frame; st != cl::TimedemoStep::end && steps < 5000;
       steps++) {
    st = cl::timedemo_step(t, error);
    CHECK_MSG(st != cl::TimedemoStep::error, error);
    if (st == cl::TimedemoStep::error) break;
    if (st == cl::TimedemoStep::new_level) levels++;
    begun = begun || std::exchange(t.entry_begun, false);
  }
  CHECK_MSG(levels == 2 && begun && t.demo.series_at == 1, std::to_string(levels));
  std::vector<uint8_t> q2_bytes;
  // Quake II's maps record a series the same way: its bare name finds it.
  std::ofstream(fs::path(files.folder) / "q2match.geds", std::ios::binary) << "series";
  CHECK_MSG(
      cl::find_demo(files, "q2match", shooters_edge::profiles::find_game("q2")->demo_extensions,
                    q2_bytes, found, error),
      error);
  CHECK_MSG(found.find("q2match.geds") != std::string::npos, found);
  // The game left: the recording ends and its file is closed.
  con.execute("record left1");
  CHECK(r.on);
  play(l, [&] { cl::record_tick(r, l, 1, con); });
  {
    cl::Listen gone;
    cl::record_tick(r, gone, 1, con);
  }
  CHECK(!r.on && !r.file.is_open());
  CHECK_MSG(con.output().back().find("1 level,") != std::string::npos, con.output().back());
  // No game folder: refused.
  cl::SearchPath none = halls_files();
  cl::ListenRecorder r2;
  CHECK(!cl::record_open(r2, l, none, "m", s, error));
  CHECK_MSG(error.find("pick the game's folder") != std::string::npos, error);
  // The game folder's pack may still be open (Windows refuses to remove an open file): the
  // error_code form leaves the scratch folder for the next run's remove_all instead of throwing.
  std::error_code ec;
  fs::remove_all(root, ec);
  // A recording with no name: the first free of demo0000 on, a name given as `record` takes it,
  // and the game whose `record` means this (its own meaning of the word, in its layer).
  con.execute("record_next");
  CHECK_MSG(r.on && r.path == (fs::path(files.folder) / "demo0000.geds").string(), r.path);
  con.execute("record_next");  // one going: what `record` says of it
  CHECK_MSG(con.output().back().find("Recording to ") == 0, con.output().back());
  con.execute("stop");
  {
    const ge::console::CvarLayer layer(con.cvars(), "game:test");
    con.add_command_own("record", "record_next");
  }
  con.execute("record");  // demo0000 kept no level, so it left no file and its name is free again
  CHECK_MSG(r.on && r.path == (fs::path(files.folder) / "demo0000.geds").string(), r.path);
  con.execute("stop");
  con.execute("record named");
  CHECK_MSG(r.on && r.path == (fs::path(files.folder) / "named.geds").string(), r.path);
  con.execute("stop");
  con.drop_layer("game:test");
  con.execute("record");  // ours again: it says how to start one
  CHECK_MSG(!r.on && con.output().back().find("Not recording") == 0, con.output().back());
}

// A hosted deathmatch's `changelevel` moves the match onto the next map without the campaign's
// flag: the recording still closes the level and begins the next one, so each map is its own entry
// with its own signon, never the next map's frames under the last one's.
TEST(a_hosted_deathmatch_s_map_change_starts_the_next_level_of_the_recording) {
  const fs::path root = fs::temp_directory_path() / "ge_listen_record_dm_test";
  std::error_code stale;
  fs::remove_all(root, stale);
  fs::create_directories(root / "id1");
  {
    std::vector<uint8_t> pak;
    std::string error;
    CHECK_MSG(
        ge::vfs::write_pak({{"maps/halls.bsp", halls()}, {"maps/next.bsp", halls()}}, &pak, &error),
        error);
    std::ofstream(root / "id1" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "", files, error), error);
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.server == nullptr) return;
  cl::ListenRecorder r;
  cl::RecordSettings s;
  ge::console::Console con;
  cl::add_record_commands(con, r, l, files, s);
  con.execute("record dm1");
  CHECK(r.on);
  for (int i = 0; i < 40; i++) {
    cl::listen_frame(l, {});
    cl::record_tick(r, l, 1, con);
  }
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, "next", error);
  CHECK_MSG(next != nullptr, error);
  if (!next) return;
  CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
  CHECK(!l.map_changed && l.map && l.map->name == "next");  // a match's change raises no flag
  for (int i = 0; i < 40; i++) {
    cl::listen_frame(l, {});
    cl::record_tick(r, l, 1, con);
  }
  CHECK_MSG(r.entries == 1, std::to_string(r.entries));
  con.execute("stop");
  CHECK_MSG(con.output().back().find("2 levels") != std::string::npos, con.output().back());
  std::vector<uint8_t> bytes;
  {
    std::ifstream in(fs::path(files.folder) / "dm1.geds", std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  ge::replay::SeriesView series;
  CHECK_MSG(ge::replay::read_series(bytes, series, error), error);
  CHECK(series.entries.size() == 2 && series.entries[0].name == "01-halls" &&
        series.entries[1].name == "02-next");
  std::error_code ec;
  fs::remove_all(root, ec);
}

// `disconnect` ends the hosted game, and the recording with it, at once: closed while the title is
// up, never carried on into the next game the player starts.
TEST(a_disconnect_from_the_hosted_game_closes_its_recording) {
  const fs::path root = fs::temp_directory_path() / "ge_listen_record_dc_test";
  std::error_code stale;
  fs::remove_all(root, stale);
  fs::create_directories(root / "id1");
  {
    std::vector<uint8_t> pak;
    std::string error;
    CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", halls()}}, &pak, &error), error);
    std::ofstream(root / "id1" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "", files, error), error);
  cl::Listen l;
  if (!start(l, files)) return;
  ge::console::Console con;
  con.add_command("disconnect", "disconnect: the game left",  // the window's: the game stopped
                  [&l](ge::console::Console&, const ge::console::Args&) { cl::listen_stop(l); });
  cl::ListenRecorder r;
  cl::RecordSettings s;
  cl::add_record_commands(con, r, l, files, s);
  con.execute("record left2");
  CHECK(r.on);
  for (int i = 0; i < 20; i++) {
    cl::listen_frame(l, {});
    cl::record_tick(r, l, 1, con);
  }
  con.execute("disconnect");
  CHECK(l.server == nullptr);
  CHECK(!r.on && !r.file.is_open());
  CHECK_MSG(con.output().back().find("1 level,") != std::string::npos, con.output().back());
  std::error_code ec;
  fs::remove_all(root, ec);
}

// `record` then `stop` before any level played (the map still loading in the window): no empty
// file left behind to tell the player to watch; the line says nothing was kept.
TEST(a_recording_stopped_before_a_level_played_leaves_no_file) {
  const fs::path root = fs::temp_directory_path() / "ge_listen_record_empty_test";
  std::error_code stale;
  fs::remove_all(root, stale);
  fs::create_directories(root / "id1");
  {
    std::vector<uint8_t> pak;
    std::string error;
    CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", halls()}}, &pak, &error), error);
    std::ofstream(root / "id1" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "", files, error), error);
  cl::Listen l;
  if (!start(l, files)) return;
  ge::console::Console con;
  cl::ListenRecorder r;
  cl::RecordSettings s;
  cl::add_record_commands(con, r, l, files, s);
  con.execute("record early");
  CHECK(r.on);
  const std::string path = r.path;
  con.execute("stop");
  CHECK(!r.on && !r.file.is_open());
  CHECK(!fs::exists(path));
  CHECK_MSG(con.output().back().find("nothing was kept") != std::string::npos &&
                con.output().back().find("playdemo") == std::string::npos,
            con.output().back());
  std::error_code ec;
  fs::remove_all(root, ec);
}

TEST(a_recording_keeps_the_place_names_it_was_played_with) {
  ge::classic::Locs places;
  ge::classic::add_loc(places, {256, 192, 64}, "hall");
  ge::classic::add_loc(places, {900, 192, 64}, "side room");
  const Recorded rec = record_session(0, &places);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(rec.bytes, d, error), error);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK_MSG(d.state.places.points.size() == 2, std::to_string(d.state.places.points.size()));
  CHECK(d.state.places.points[1].name == "side room");
  // One without them keeps none.
  cl::Demo none;
  CHECK_MSG(cl::open_demo(plain().bytes, none, error), error);
  CHECK(cl::next_frame(none, error) == cl::DemoRead::frame);
  CHECK(none.state.places.points.empty());
}

TEST(a_player_who_comes_in_while_recording_is_named_and_followed) {
  // A companion seated by `addbot` after `record`: the recording writes his info as he comes in
  // and his frames after it, so a viewer names him and can follow his view; his leaving writes an
  // empty slot.
  const cl::SearchPath files = halls_files();
  cl::Listen l;
  if (!start(l, files)) return;
  cl::ListenRecorder r;
  cl::record_listen_begin(r, l, 0);
  std::vector<uint8_t> bytes;
  const auto take = [&] {
    bytes.insert(bytes.end(), r.ready.begin(), r.ready.end());
    r.ready.clear();
  };
  sh::MoveCmd idle;
  for (int i = 0; i < 10; i++) {
    cl::listen_frame(l, idle);
    cl::record_listen_frame(r, l);
    take();
  }
  // The second slot taken as a companion is (the server's own seat, read as the recorder reads it).
  auto& c = l.server->clients[1];
  const auto was = c;
  c.active = true;
  c.bot = true;
  c.userid = 77;
  c.userinfo = {{"name", "helper"}, {"team", "1"}};
  l.server->sv.edicts[2].origin = {200, 192, 40};
  cl::record_listen_frame(r, l);
  take();
  cl::record_listen_frame(r, l);  // nothing changed: written once
  take();
  cl::Demo d;
  std::string error;
  {
    CHECK_MSG(cl::open_demo(bytes, d, error), error);
    while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    }
    CHECK_MSG(d.state.names.size() > 1 && d.state.names[1] == "helper",
              d.state.names.size() > 1 ? d.state.names[1] : "none");
    CHECK(d.state.players.size() > 1 && d.state.players[1].present);
    CHECK_MSG(std::abs(d.state.players[1].origin.x - 200) <= 0.125f,
              std::to_string(d.state.players[1].origin.x));
  }
  int infos = 0;  // updateuserinfo for slot 1 carrying the name: written once
  for (size_t i = 0; i + 2 < bytes.size(); i++)
    if (bytes[i] == 40 && bytes[i + 1] == 1 && bytes[i + 2] == 77) infos++;
  CHECK_MSG(infos == 1, std::to_string(infos));
  // He leaves: the slot written empty.
  c = was;
  cl::record_listen_frame(r, l);
  cl::record_listen_end(r);
  take();
  cl::Demo after;
  CHECK_MSG(cl::open_demo(bytes, after, error), error);
  while (cl::next_frame(after, error) == cl::DemoRead::frame) {
  }
  CHECK(after.state.names.size() > 1 && after.state.names[1].empty());
}
