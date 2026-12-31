// Return to Castle Wolfenstein's named sounds (games/rtcw/client/rtcw_sound_scripts.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's .sounds files: words, turns, faults
// ge:keywords rtcw rtcw_sound_scripts sound-script sounds-file named-sound
// ge:skill audio classic testing
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"

#include <map>

#include "check.hpp"

namespace cl = shooters_edge::client;

namespace {

constexpr std::string_view kBangs = R"(
// two bangs and a rumble
Bang { channel Weapon
  sound a.wav
  sound b.wav
  sound c.wav }
rumble
{
  global streaming looping
  sound far/rumble.wav shake 0.2 1024 2000
}
short { shake 0.5 100
  channel voice sound s.wav }
)";

cl::RtcwSoundBook book_of(std::string_view text) {
  cl::RtcwSoundBook book;
  std::string why;
  CHECK(book.read("t.sounds", text, &why));
  CHECK(why.empty());
  return book;
}

}  // namespace

TEST(a_script_says_how_its_recordings_are_played) {
  cl::RtcwSoundBook book = book_of(kBangs);
  CHECK(book.scripts().size() == 3);
  const cl::RtcwSoundScript* bang = book.find("bang");
  CHECK(bang != nullptr && bang->channel == cl::RtcwChannel::kWeapon && !bang->everywhere);
  const cl::RtcwSoundScript* rumble = book.find("RUMBLE");
  CHECK(rumble != nullptr && rumble->everywhere && rumble->streamed && rumble->looped);
  CHECK(rumble != nullptr && rumble->shake == 0.2f && rumble->shake_radius == 1024 &&
        rumble->shake_ms == 2000);
  CHECK(book.find("nothing") == nullptr);
}

TEST(a_shake_without_a_time_lasts_by_its_strength) {
  cl::RtcwSoundBook book = book_of(kBangs);
  const cl::RtcwSoundScript* s = book.find("short");
  CHECK(s != nullptr && s->shake_ms == 575 && s->channel == cl::RtcwChannel::kVoice);
  CHECK(s != nullptr && s->recordings.size() == 1);
}

TEST(recordings_take_turns_from_the_last_listed) {
  cl::RtcwSoundBook book = book_of(kBangs);
  cl::RtcwSoundScript& bang = *book.find("bang");
  CHECK(cl::rtcw_sound_pick(bang, 100) == "c.wav");
  CHECK(cl::rtcw_sound_pick(bang, 200) == "b.wav");
  CHECK(cl::rtcw_sound_pick(bang, 300) == "a.wav");
  CHECK(cl::rtcw_sound_pick(bang, 400) == "c.wav");
  book.restart();
  CHECK(cl::rtcw_sound_pick(bang, 500) == "c.wav");
}

TEST(a_name_defined_again_is_the_later_one) {
  cl::RtcwSoundBook book = book_of("x { sound 1.wav }\nX { sound 2.wav }");
  CHECK(book.scripts().size() == 1);
  CHECK(cl::rtcw_sound_pick(*book.find("x"), 1) == "2.wav");
}

TEST(a_fault_names_the_file_and_the_script) {
  for (const std::string_view text : {"x { sound 1.wav", "x sound 1.wav }", "{ }", "x { y { } }"}) {
    cl::RtcwSoundBook book;
    std::string why;
    CHECK(!book.read("t.sounds", text, &why));
    CHECK(why.find("t.sounds") == 0);
  }
}

TEST(the_listed_files_are_read_and_a_missing_one_is_told) {
  const std::map<std::string, std::string> pack = {
      {"sound/scripts/filelist.txt", "// all\none.sounds\ngone.sounds\ntwo.sounds"},
      {"sound/scripts/one.sounds", "a { sound a.wav }"},
      {"sound/scripts/two.sounds", "b { sound b.wav }"}};
  cl::RtcwSoundBook book;
  std::string why;
  const auto open = [&](const std::string& path, std::string& text) {
    const auto at = pack.find(path);
    if (at != pack.end()) text = at->second;
    return at != pack.end();
  };
  CHECK(!cl::read_rtcw_sound_book(open, &book, &why));
  CHECK(why.find("gone.sounds") != std::string::npos);
  CHECK(book.find("a") != nullptr && book.find("b") != nullptr);
}

TEST(a_name_with_an_ending_is_a_file) {
  CHECK(cl::rtcw_sound_is_file("sound/world/door.wav"));
  CHECK(!cl::rtcw_sound_is_file("teslaZap"));
}
