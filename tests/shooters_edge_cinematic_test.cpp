// QUAKE II'S CINEMATICS IN THE WINDOW (games/shooters_edge/client/content/cinematic.cpp): a movie
// from the packs plays at 14 frames a second on the clock and holds the next map back, waits while
// the menu is up, is skipped by a button held past a second, and gives way to the game's last
// picture, which stays until a new game is asked for; a movie the files lack is passed over and
// said.
//
// ge:summary Tests: the window's cinematic chain: the clock, the pause, the skip, the last picture
// ge:keywords test cinematic cin movie victory skip pause
// ge:skill classic testing
#include <string>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "gen3/roq.hpp"
#include "shooters_edge/classic/content/cin.hpp"
#include "shooters_edge/client/content/cinematic.hpp"
#include "ui/draw.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cc = ge::classic::content;

cl::SearchPath packs() {
  std::vector<std::vector<uint8_t>> frames;
  frames.reserve(28);
  for (int k = 0; k < 28; k++) frames.emplace_back(size_t(16 * 8), uint8_t(k));
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i / 3);
  std::vector<int16_t> sound(size_t{22050} * 2, 100);
  ge::assets::IndexedImage still;
  still.width = 4;
  still.height = 2;
  still.indices.assign(8, 7);
  still.palette = palette;
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(
      {{"video/eou1_.cin", cc::write_cin(16, 8, frames, palette, 22050, 1, sound)},
       {"pics/victory.pcx", ge::assets::encode_pcx(still)}},
      &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  return files;
}

}  // namespace

// Freed with its game, the sound would be read by the audio thread after it was gone.
TEST(a_movie_put_away_with_its_game_keeps_its_sound_until_no_voice_reads_it) {
  const cl::SearchPath files = packs();
  ge::audio::Synth synth;
  cl::Cinematic c;
  std::vector<float> out(size_t{512} * 2);
  cl::cinematic_start(c, "eou1_.cin");
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 10.0));
  synth.render(out.data(), 512);
  const ge::audio::Pcm* sound = c.left_sound.get();
  CHECK(synth.reads(*sound));
  c = cl::cinematic_put_away(std::move(c));
  CHECK(!cl::cinematic_on(c));
  CHECK(c.left_sound.get() == sound);
  CHECK(!cl::cinematic_frame(c, files, synth, false, false, false, 10.1));  // stopped, still read
  CHECK(c.retired.size() == 2);
  for (int k = 0; k < 20; k++) synth.render(out.data(), 512);
  CHECK(!cl::cinematic_frame(c, files, synth, false, false, false, 10.4));
  CHECK(c.retired.empty());
}

TEST(a_movie_plays_on_the_clock_waits_for_the_menu_and_gives_way_to_the_last_picture) {
  const cl::SearchPath files = packs();
  ge::audio::Synth synth;
  cl::Cinematic c;
  cl::cinematic_start(c, "eou1_.cin+victory.pcx");
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 10.0));
  CHECK(c.showing == "eou1_.cin" && c.shown == 0 && cl::cinematic_holds(c));
  CHECK(c.picture.width == 16 && c.picture.rgba[0] == 0);
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 10.5));
  CHECK(c.shown == 7 && c.picture.rgba[0] == 7);                          // 14 frames a second
  CHECK(cl::cinematic_frame(c, files, synth, false, true, false, 30.0));  // the menu is up
  CHECK(c.shown == 7);
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 30.5));
  CHECK(c.shown == 14);  // the clock picked up where it was
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 32.0));  // past its 28 frames
  CHECK(c.showing == "victory.pcx" && c.still && !cl::cinematic_holds(c));
  CHECK(c.picture.width == 4 && c.picture.rgba[0] == 7);
  CHECK(cl::cinematic_frame(c, files, synth, true, false, false, 60.0));   // no skip, no clock
  CHECK(!cl::cinematic_frame(c, files, synth, false, false, true, 61.0));  // a new game
  CHECK(!cl::cinematic_on(c));
}

TEST(a_film_plays_at_its_own_pictures_a_second_in_colour_shown_four_by_three) {
  // A film of 20 pictures at 10 a second, 32 by 16, each picture one cell all over: picture k is
  // cell k, a grey that brightens.
  std::vector<ge::gen3::RoqCell> cells;
  for (int n = 0; n < 20; ++n) {
    ge::gen3::RoqCell cell;
    cell.luma.fill(uint8_t(10 + n * 10));
    cells.push_back(cell);
  }
  std::vector<std::vector<uint8_t>> frames;
  frames.reserve(20);
  for (int k = 0; k < 20; ++k) frames.emplace_back(size_t{16} * 8, uint8_t(k));
  const std::vector<int16_t> sound(size_t{22050} * 2, 300);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(
      {{"video/logo.RoQ", ge::gen3::write_roq(32, 16, 10, cells, frames, 1, sound)}}, &pak,
      &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::Cinematic c;
  cl::cinematic_start(c, "logo.RoQ");
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 5.0));
  CHECK(c.showing == "logo.RoQ" && c.film && c.fps == 10 && c.shown == 0);
  CHECK(c.picture.width == 32 && c.picture.height == 16);
  CHECK(c.picture.rgba[0] == ge::gen3::roq_colour(10, 128, 128)[0] && c.picture.rgba[3] == 255);
  CHECK(c.left_sound && c.left_sound->rate == 22050 && c.left_sound->samples.size() == 44100);
  CHECK(cl::cinematic_frame(c, files, synth, false, false, false, 5.55));
  CHECK(c.shown == 5 && c.picture.rgba[0] == ge::gen3::roq_colour(60, 128, 128)[0]);
  // Shown four by three whatever its own shape: on a 1600 by 900 screen, 1200 wide in the middle.
  ge::ui::DrawList dl;
  dl.begin(1600, 900);
  cl::draw_cinematic(dl, c, 1600, 900);
  const ge::ui::Rect shown = dl.cmds().back().box.rect;
  CHECK(shown.w == 1200 && shown.h == 900 && shown.x == 200 && shown.y == 0);
  // Past its last picture it is over, and nothing is left on the screen.
  CHECK(!cl::cinematic_frame(c, files, synth, false, false, false, 7.5));
  CHECK(!cl::cinematic_on(c));
}

TEST(a_films_word_holds_its_last_picture_or_plays_it_again_and_a_new_film_takes_its_place) {
  // Two films of ten pictures at ten a second: picture k of the first is cell k, of the second
  // cell 10 + k.
  std::vector<ge::gen3::RoqCell> cells;
  for (int n = 0; n < 20; ++n) {
    ge::gen3::RoqCell cell;
    cell.luma.fill(uint8_t(10 + n * 10));
    cells.push_back(cell);
  }
  std::vector<std::vector<uint8_t>> one, two;
  one.reserve(10), two.reserve(10);
  for (int k = 0; k < 10; ++k) {
    one.emplace_back(size_t{8} * 8, uint8_t(k));
    two.emplace_back(size_t{8} * 8, uint8_t(10 + k));
  }
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"video/one.roq", ge::gen3::write_roq(16, 16, 10, cells, one, 0, {})},
                            {"video/two.roq", ge::gen3::write_roq(16, 16, 10, cells, two, 0, {})}},
                           &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  const auto grey = [](int cell) {
    return ge::gen3::roq_colour(uint8_t(10 + cell * 10), 128, 128)[0];
  };
  // Held: past its end the last picture stays, until a key held a moment skips it.
  cl::Cinematic c;
  std::string ask = "one.roq 1";
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 0.0) && ask.empty());
  CHECK(c.hold && !c.loop && c.showing == "one.roq");
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 5.0));
  CHECK(c.at_end && c.picture.rgba[0] == grey(9));
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 60.0) && c.at_end);
  CHECK(!cl::film_step(c, ask, files, synth, true, false, false, 61.0));
  CHECK(!cl::cinematic_on(c));
  // The game's closing films hold their last picture whatever their word.
  std::vector<uint8_t> closing_pak;
  CHECK(ge::vfs::write_pak(
      {{"video/end.roq", ge::gen3::write_roq(16, 16, 10, cells, one, 0, {})},
       {"video/DemoEnd.roq", ge::gen3::write_roq(16, 16, 10, cells, two, 0, {})}},
      &closing_pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak1.pak", std::move(closing_pak), error), error);
  for (const char* closing : {"end.roq", "DemoEnd.roq"}) {
    ask = closing;
    CHECK(cl::film_step(c, ask, files, synth, false, false, false, 70.0) && c.hold);
    CHECK(cl::film_step(c, ask, files, synth, false, false, false, 90.0) && c.at_end);
    CHECK(!cl::film_step(c, ask, files, synth, true, false, false, 91.0));
  }
  // Round and round: after its last picture its first shows again.
  ask = "one.roq 2";
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 100.0));
  CHECK(c.loop && c.picture.rgba[0] == grey(0));
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 100.55));
  CHECK(c.picture.rgba[0] == grey(5));
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 101.2));  // past its end
  CHECK(cl::cinematic_on(c) && c.showing == "one.roq" && c.picture.rgba[0] == grey(0));
  // Another film asked for takes its place at once, and its word is its own.
  ask = "two.roq";
  CHECK(cl::film_step(c, ask, files, synth, false, false, false, 101.3));
  CHECK(c.showing == "two.roq" && !c.loop && c.picture.rgba[0] == grey(10));
  CHECK(!cl::film_step(c, ask, files, synth, false, false, false, 103.0));
  // The title's skip keys: none is down in a console nobody pressed a key in.
  ge::console::Console console;
  CHECK(!cl::film_keys(console));
}

TEST(a_button_held_past_a_second_skips_and_a_missing_movie_is_passed_over) {
  const cl::SearchPath files = packs();
  ge::audio::Synth synth;
  cl::Cinematic c;
  cl::cinematic_start(c, "eou1_.cin");
  CHECK(cl::cinematic_frame(c, files, synth, true, false, false, 0.0));
  CHECK(cl::cinematic_frame(c, files, synth, true, false, false, 0.9));  // too soon
  CHECK(!cl::cinematic_frame(c, files, synth, true, false, false, 1.1));
  CHECK(!cl::cinematic_on(c));
  cl::cinematic_start(c, "eou2_.cin");
  CHECK(!cl::cinematic_frame(c, files, synth, false, false, false, 2.0));
  CHECK(c.said.size() == 1 && c.said[0].find("video/eou2_.cin") != std::string::npos);
}
