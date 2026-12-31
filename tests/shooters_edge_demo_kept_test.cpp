// What a played demo keeps and gives: the sounds each frame starts and the level's loops; voice
// formats; packed names; the server's game folder and colours; printed and team lines; what the
// frames between draws carried; blasts, temporary entities and flashes; a line in pieces; voices
// outliving a stopped demo; players' own sounds and soundlist.
//
// ge:summary Tests: what a played demo keeps: sounds, voice, folders, lines, blasts, temporary
// ge:summary entities
// ge:keywords test demo sounds voice game-folder printed-lines team-lines blasts temp-entities
// ge:keywords soundlist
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
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q1/client/q1_demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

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

TEST(the_archive_pick_passes_over_the_notes) {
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
  const ge::classic::content::Profile& q1 = ge::classic::content::q1_profile();
  // The mod's folder is there: the demo plays from it.
  CHECK(cl::demo_game_dir(base, "id1", "fortress", note, q1) == "fortress" && note.empty());
  // A -game asked wins; the base and an unnamed folder change nothing.
  CHECK(cl::demo_game_dir(base, "arena", "fortress", note, q1) == "arena" && note.empty());
  CHECK(cl::demo_game_dir(base, "id1", "id1", note, q1) == "id1" && note.empty());
  CHECK(cl::demo_game_dir(base, "id1", "", note, q1) == "id1" && note.empty());
  // A folder that is not there: the window's, with a line saying what to do.
  CHECK(cl::demo_game_dir(base, "id1", "ctf", note, q1) == "id1");
  CHECK(note.find("ctf") != std::string::npos && note.find("-game ctf") != std::string::npos);
  // QuakeWorld's own folder missing: the base plays the demo whole, and nothing is said.
  CHECK(cl::demo_game_dir(base, "id1", "qw", note, q1) == "id1" && note.empty());
  // A recording naming a path is never followed out of the base folder.
  CHECK(cl::demo_game_dir(base, "id1", "../fortress", note, q1) == "id1");
  CHECK(cl::demo_game_dir(base, "id1", "..", note, q1) == "id1");
  // The window's side: the mod's folder mounted once, said once, and let go for the base again.
  cl::SearchPath window;
  std::string error;
  CHECK_MSG(cl::open_game_dir(base, "id1", window, error), error);
  cl::DemoFolder f;
  cl::DemoState s;
  s.module = cl::client_module("q1");  // a Quake recording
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

TEST(a_recording_of_the_games_other_program_plays_from_that_programs_packs) {
  namespace cc = ge::classic::content;
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_se_demo_two_programs";
  ge::test::clear_dir(root);
  std::filesystem::create_directories(root / "main");
  const auto pack = [&](const char* name, const char* file) {
    const std::vector<uint8_t> bytes = ge::vfs::write_stored_zip({{file, {'x'}}});
    std::ofstream(root / "main" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  };
  pack("pak0.pk3", "maps/all.bsp");
  pack("sp_pak1.pk3", "maps/one.bsp");
  pack("mp_pak0.pk3", "maps/two.bsp");
  cl::SearchPath window;
  std::string error;
  const cc::Profile& game = *cc::find_profile("rtcw");
  CHECK_MSG(cl::open_game_dir(root.string(), "main", window, error, game), error);
  const auto holds = [](const cl::SearchPath& files, const char* map) {
    return ge::vfs::find(files.vfs, map) != nullptr;
  };
  const cl::ClientModule reader{.id = "rtcw"};
  cl::DemoFolder f;
  cl::DemoState s;
  s.module = &reader;
  std::vector<std::string> say;
  // A recording that does not say, or says the window's own: the window's packs.
  CHECK(&cl::demo_folder(f, root.string(), "main", s, window, say) == &window);
  s.multiplayer = false;
  CHECK(&cl::demo_folder(f, root.string(), "main", s, window, say) == &window && say.empty());
  // The other program's: its packs, mounted once over the levels, and the window's as they were.
  s.multiplayer = true;
  const cl::SearchPath* from = &cl::demo_folder(f, root.string(), "main", s, window, say);
  CHECK(from != &window && holds(*from, "maps/two.bsp") && !holds(*from, "maps/one.bsp"));
  CHECK(&cl::demo_folder(f, root.string(), "main", s, window, say) == from);
  CHECK(holds(window, "maps/one.bsp") && !holds(window, "maps/two.bsp"));
  s.multiplayer = false;
  CHECK(&cl::demo_folder(f, root.string(), "main", s, window, say) == &window && !f.path);
  // Before its first level is read (a video opens sounds and pictures first): the recording read
  // ahead to it says which, past a first frame that says nothing, and stands where it stood.
  static constexpr auto kNext = [](cl::Demo& d, std::string&) {
    if (++d.state.frames < 2) return cl::DemoRead::frame;
    d.state.map = "two";
    d.state.multiplayer = true;
    return cl::DemoRead::frame;
  };
  const cl::ClientModule says{.id = "rtcw", .demo_next = kNext};
  cl::Demo demo;
  demo.state.module = &says;
  const cl::SearchPath* ahead = &cl::demo_program(f, root.string(), "main", demo, window, say);
  CHECK(ahead != &window && holds(*ahead, "maps/two.bsp") && !holds(*ahead, "maps/one.bsp"));
  CHECK(demo.state.frames == 0 && demo.state.map.empty());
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
  CHECK(fx.explosion_codes.empty());
  // A spawn's burst says what it is, and goes to the effects too: what it leaves round it.
  blast.code = cl::kSpawnBlast;
  s.effects = {blast};
  cl::demo_fx_frame(s, fx);
  CHECK(fx.explosions.size() == 2 && fx.effects.size() == 2);
  CHECK(fx.explosion_codes.size() == 2 && fx.explosion_codes[1] == cl::kSpawnBlast);
  s.effects.clear();
  s.levels = 2;
  cl::demo_fx_frame(s, fx);
  CHECK(fx.explosions.empty() && fx.effects.empty() && fx.explosion_codes.empty());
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

TEST(a_line_the_games_own_screen_shows_is_for_the_console_alone) {
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  cl::DemoState s;
  cl::DemoHeard h;
  std::vector<std::string> lines;
  std::vector<cl::HeardLine> kinds;
  std::string centre;
  h.prints = {{1, "Benny fell", true}, {2, "\n"}, {3, "Benny: gg\n"}, {2, "Match over\n"}};
  hearing.frame(s, h, 0.1f, lines, centre, &kinds);
  CHECK(lines.size() == 3);  // every line is there to print
  CHECK((kinds == std::vector{cl::HeardLine::quiet, cl::HeardLine::chat, cl::HeardLine::news}));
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
