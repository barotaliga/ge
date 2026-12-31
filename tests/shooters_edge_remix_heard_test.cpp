// Classic remix's sounds heard in the window's own game (`cr_sounds`, M18u13c): on Quake's rules
// with `cr_sounds q2`, every player sound the rules start (the jump first) is read as Quake II's, a
// name both games ship is read as Quake II's own copy, and the players' footsteps are Quake II's.
//
// ge:summary Tests cr_sounds on the window's own game: each player sound read as the chosen game's
// ge:keywords test remix cr_sounds heard_as client-module stub listen-hearing jump-sound
// ge:keywords player-sounds
// ge:skill shooter testing
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/hull.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace sh = ge::shooter;

namespace {

std::vector<uint8_t> hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "90"}};
  world.entities.push_back(start);
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

std::vector<uint8_t> wav(int frames) {
  std::vector<float> s(static_cast<size_t>(frames), 0.1f);
  return ge::audio::wav_bytes(s, 1, 11025);
}

}  // namespace

TEST(cr_sounds_q2_reads_the_jump_as_quake_ii_s_on_quake_s_rules) {
  cl::RemixFiles remix;
  remix.played = "q1";
  remix.state.on = true;
  remix.state.other = "q2";
  remix.heard = "q2";
  // Quake II's files first, Quake's over them, as the remix mounts them: both ship
  // `items/protect.wav`, the pentagram's and the invulnerability's.
  std::vector<uint8_t> theirs, mine_pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"sound/player/male/jump1.wav", wav(2205)},
                                {"sound/items/protect.wav", wav(6615)}},
                               &theirs, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()},
                                {"sound/player/plyrjmp8.wav", wav(1100)},
                                {"sound/items/protect.wav", wav(3300)}},
                               &mine_pak, &error),
            error);
  CHECK(cl::add_archive(remix.files, "q2.pak", theirs, error));
  CHECK(cl::add_archive(remix.files, "pak0.pak", mine_pak, error));
  remix.other_sources = 1;
  cl::SearchPath mine;
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  ge::audio::Synth synth;
  cl::ListenHearing hearing(synth);
  for (int i = 0; i < 120; i++) {
    cl::listen_frame(l, {});
    hearing.frame(l, remix.heard_from(mine), 1.0f / 72, remix.heard, remix.heard_theirs());
  }
  sh::MoveCmd jump;
  jump.angles = {0, 90, 0};
  jump.buttons = sh::kButtonJump;
  for (int i = 0; i < 40; i++) {
    cl::listen_frame(l, jump);
    hearing.frame(l, remix.heard_from(mine), 1.0f / 72, remix.heard, remix.heard_theirs());
  }
  CHECK(hearing.sounds() != nullptr);
  if (hearing.sounds() == nullptr) return;
  std::string lines;
  for (const std::string& s : hearing.sounds()->list_lines()) lines += s + "\n";
  CHECK_MSG(lines.find("player/male/jump1.wav") != std::string::npos, lines);
  CHECK_MSG(lines.find("player/plyrjmp8.wav") == std::string::npos, lines);
  CHECK_MSG(hearing.stats()->started > 0, lines);
  // The name both ship: Quake II's own copy (0.60 s), not Quake's over it (0.30 s).
  CHECK_MSG(lines.find("0.60 s") != std::string::npos && lines.find("0.30 s") == std::string::npos,
            lines);
}

// A game whose module pairs its own sounds is heard by its pairs: each read from the heard game's
// own files, a sound that game lacks silent, one with no pair its own; and its own again when
// nothing or its own id is named.
TEST(a_game_s_module_pairs_its_own_sounds) {
  constexpr cl::ClientModule kStub{.id = "stub",
                                   .heard_as = [](std::string_view name, std::string_view game) {
                                     if (game != "q3") return name;
                                     if (name == "weapons/luger.wav")
                                       return std::string_view("weapons/machinegun.wav");
                                     if (name == "*jump1.wav")
                                       return std::string_view("player/sarge/jump1.wav");
                                     if (name == "misc/objective.wav") return std::string_view();
                                     return name;
                                   }};
  // The heard game's files first, the played game's over them: both ship the machine gun's.
  cl::SearchPath files;
  std::vector<uint8_t> theirs, mine;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"sound/weapons/machinegun.wav", wav(2205)},
                                {"sound/player/sarge/jump1.wav", wav(4410)}},
                               &theirs, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"sound/weapons/machinegun.wav", wav(6615)},
                                {"sound/weapons/luger.wav", wav(1100)},
                                {"sound/misc/objective.wav", wav(1100)},
                                {"sound/misc/door.wav", wav(1100)}},
                               &mine, &error),
            error);
  CHECK(cl::add_archive(files, "q3.pak", theirs, error));
  CHECK(cl::add_archive(files, "pak0.pak", mine, error));

  cl::DemoState s;
  s.module = &kStub;
  s.sounds = {"", "weapons/luger.wav", "misc/objective.wav", "misc/door.wav", "*jump1.wav"};
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  const auto lines = [&] {
    std::string out;
    for (const std::string& l : sounds.list_lines()) out += l + "\n";
    return out;
  };
  sounds.hear_as("q3", 1);
  sounds.level(s, nullptr);
  std::vector<cl::DemoSound> started(1);
  started[0].sound = 4;  // a player's own jump
  started[0].entity = 1;
  sounds.frame(s, started, {}, 1, 0.01f);
  std::string heard = lines();
  CHECK_MSG(heard.find("0.20 s 11025 Hz       q3:weapons/machinegun.wav") != std::string::npos,
            heard);  // the heard game's own copy, a weapon's too
  CHECK_MSG(heard.find("0.40 s 11025 Hz       q3:player/sarge/jump1.wav") != std::string::npos,
            heard);
  CHECK_MSG(heard.find("misc/door.wav") != std::string::npos, heard);
  CHECK_MSG(heard.find("objective") == std::string::npos, heard);
  CHECK_MSG(heard.find("luger") == std::string::npos, heard);
  CHECK(sounds.stats().started == 1);

  for (const std::string_view own : {"", "stub"}) {
    cl::DemoSounds plain(synth, files);
    plain.hear_as(own, 0);
    plain.level(s, nullptr);
    heard.clear();
    for (const std::string& l : plain.list_lines()) heard += l + "\n";
    CHECK_MSG(heard.find("luger") != std::string::npos, heard);
    CHECK_MSG(heard.find("objective") != std::string::npos, heard);
    CHECK_MSG(heard.find("machinegun") == std::string::npos, heard);
  }
}

// Another game's items are taken with that game's own copy of the sound both name alike, and come
// back with the played game's no more; every other sound stays the played game's.
TEST(a_thing_worn_from_another_game_is_taken_with_its_own_sound) {
  cl::SearchPath files;
  std::vector<uint8_t> theirs, mine;
  std::string error;
  CHECK_MSG(
      ge::vfs::write_pak({{"sound/misc/w_pkup.wav", wav(4410)}, {"sound/misc/door.wav", wav(4410)}},
                         &theirs, &error),
      error);
  CHECK_MSG(ge::vfs::write_pak({{"sound/misc/w_pkup.wav", wav(1100)},
                                {"sound/items/key.wav", wav(1100)},
                                {"sound/misc/door.wav", wav(1100)}},
                               &mine, &error),
            error);
  CHECK(cl::add_archive(files, "q3.pak", theirs, error));
  CHECK(cl::add_archive(files, "pak0.pak", mine, error));
  cl::DemoState s;
  s.sounds = {"", "misc/w_pkup.wav", "items/key.wav", "misc/door.wav"};
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, files);
  sounds.hear_as("q2", 0, 1);
  sounds.level(s, nullptr);
  std::string heard;
  for (const std::string& l : sounds.list_lines()) heard += l + "\n";
  CHECK_MSG(heard.find("0.40 s 11025 Hz       thing:misc/w_pkup.wav") != std::string::npos, heard);
  CHECK_MSG(heard.find("0.10 s 11025 Hz       misc/door.wav") != std::string::npos, heard);
  CHECK_MSG(heard.find("0.10 s 11025 Hz       thing:items/key.wav") != std::string::npos, heard);
}

#if SE_BUILT_Q2  // Quake II's parts remixed in
// `cr_sounds q2` on Quake's rules sets `g_footsteps 1`: a player running past 225 sounds Quake II's
// footsteps, one a stride; standing still, none.
TEST(cr_sounds_q2_gives_quake_s_rules_quake_ii_s_footsteps) {
  cl::RemixFiles remix;
  remix.played = "q1";
  remix.state.on = true;
  remix.state.other = "q2";
  remix.heard = "q2";
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()}}, &pak, &error), error);
  CHECK(cl::add_archive(remix.files, "pak0.pak", pak, error));
  const std::vector<std::string> lines = cl::worn_lines(remix, {});
  CHECK(std::find(lines.begin(), lines.end(), "set g_footsteps 1") != lines.end());
  cl::SearchPath mine;
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  for (const std::string& line : lines) opt.arsenal.push_back(line);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  const auto steps = [&](const sh::MoveCmd& cmd, int frames) {
    int n = 0;
    for (int i = 0; i < frames; i++) {
      l.sounds.clear();
      cl::listen_frame(l, cmd);
      for (const cl::DemoSound& d : l.sounds)
        if (d.sound > 0 && static_cast<size_t>(d.sound) < l.server->sounds.size() &&
            l.server->sounds[static_cast<size_t>(d.sound)].starts_with("player/step"))
          n++;
    }
    return n;
  };
  sh::MoveCmd still;
  still.angles = {0, 90, 0};
  CHECK(steps(still, 216) == 0);  // spawned, standing: no step
  sh::MoveCmd run = still;
  run.forward = 400;
  const int ran = steps(run, 144);  // two seconds at a run: a stride each 0.4 s
  CHECK_MSG(ran >= 3 && ran <= 6, std::to_string(ran));
}
#endif
