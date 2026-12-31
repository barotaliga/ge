// A played demo's sounds and looks: cl_footsteps 0; an entity's loop and a level's loop that lost
// its slot; s_upscale's enhanced copies; a printed line without the charset's letters; explosion2's
// colours; a multiview's match starts; a title demo giving way; the liquid a player stands in.
//
// ge:summary Tests: a played demo's loops, footsteps, enhanced sounds, colours and title demos
// ge:keywords test demo cl_footsteps loop-sound s_upscale explosion2 title-demo liquid
// ge:skill shooter testing

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "audio/faders.hpp"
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
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace sh = ge::shooter;

cl::DemoScript script() { return cl::loop_script("halls", {128, 192, 24}, 64, 90); }

}  // namespace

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

TEST(a_level_s_loop_keeps_its_slot_through_a_burst_and_plays_on_the_ambience_bus) {
  // A static loop (a torch, a hum) holds a slot for the level in the loops' own pool, on the
  // ambience bus (audio/faders.hpp): a burst of effects filling every effects slot never takes it,
  // and the ambience's fader at zero silences it while the effects play on. A one-shot static
  // plays once.
  std::vector<float> tone(4410);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  std::vector<uint8_t> hum = ge::audio::wav_bytes(tone, 1, 22050);
  const uint8_t cue[] = {'c', 'u', 'e', ' ', 28,  0,   0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0,
                         0,   0,   'd', 'a', 't', 'a', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  hum.insert(hum.end(), std::begin(cue), std::end(cue));  // looped from its first frame
  const uint32_t riff = static_cast<uint32_t>(hum.size() - 8);
  for (size_t b = 0; b < 4; b++) hum[4 + b] = static_cast<uint8_t>(riff >> (8 * b));
  std::vector<float> click(441);
  for (size_t i = 0; i < click.size(); i++) click[i] = (i / 10) % 2 == 0 ? 0.5f : -0.5f;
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
  s.static_sounds[0].origin = {200, 0, 0};  // near enough to hear
  s.static_sounds[1].sound = 2;             // a one-shot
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
  std::vector<cl::DemoSound> burst(size_t{cl::kDemoChannels} + 4);  // more than every slot
  for (size_t i = 0; i < burst.size(); i++) {
    burst[i].entity = 1;
    burst[i].sound = 2;
    burst[i].attenuation = 0;
  }
  sounds.frame(s, burst, {}, 1, 0.01f);
  // Every effects slot a click (the ones stolen still fading), and the hum on.
  CHECK_MSG(render(1) >= cl::kDemoChannels + 1, std::to_string(synth.stats().samples));
  render(10);                         // the clicks end
  sounds.frame(s, {}, {}, 1, 0.01f);  // their slots freed; the hum plays on
  CHECK(render(1) == 1);
  CHECK(sounds.stats().loops == 2);  // counted once
  const auto peak = [&synth] {
    std::vector<float> out(size_t{2} * 4800);
    synth.render(out.data(), 4800);
    float p = 0;
    for (const float v : out) p = std::max(p, std::abs(v));
    return p;
  };
  CHECK(peak() > 1e-4f);
  synth.bus_gain(ge::audio::kBusAmbience, 0, 0);
  sounds.frame(s, {}, {}, 1, 0.01f);
  peak();  // the fader reached
  CHECK_MSG(peak() < 1e-6f, "the hum is on the ambience bus");
  sounds.frame(s, burst, {}, 1, 0.01f);
  CHECK(peak() > 1e-4f);  // the clicks are not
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
  std::filesystem::create_directories(cache / "upscaled/sound");
  {
    const std::vector<uint8_t> wav = ge::audio::wav_bytes(tone, 1, 48000);
    std::ofstream(cache / "upscaled/sound" / "b.wav", std::ios::binary)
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
  std::filesystem::create_directories(cache / "upscaled/sound" / "Weapons");
  std::filesystem::copy_file(cache / "upscaled/sound" / "b.wav",
                             cache / "upscaled/sound" / "Weapons" / "Rock1.wav");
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

// `+playdemo` on the command line, and a `playdemo` in a commands file, run before the frame looks
// at what was asked: the demo waiting is still told as asked for, so the start menu goes. The
// title's own demo waiting is not.
TEST(a_demo_asked_for_before_the_frame_looks_is_the_players_ask) {
  using shooters_edge::client::demo_asked_before;
  CHECK(demo_asked_before("four", "four", false, false) != "four");    // waiting since the start
  CHECK(demo_asked_before("four", "", true, false) != "four");         // a commands file's, now
  CHECK(demo_asked_before("demo1", "demo1", false, true) == "demo1");  // the title's, waiting
  CHECK(demo_asked_before("demo1", "", true, true) == "demo1");        // the title's, set now
  CHECK(demo_asked_before("four", "demo1", true, true) == "demo1");    // over the title's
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
