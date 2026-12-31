// What a multiplayer match's players call out (games/rtcw/client/rtcw_voices.hpp).
//
// ge:summary Tests of a multiplayer match's callouts: the lists read, one picked, the line made
// ge:keywords rtcw rtcw_voices voice-chat callout voice-list
// ge:skill audio shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_voices.hpp"

#include <map>
#include <set>

#include "check.hpp"

namespace cl = shooters_edge::client;

namespace {

using Files = std::map<std::string, std::string, std::less<>>;

bool read(const Files& files, cl::RtcwVoices& voices, std::string& why) {
  const auto open = [&files](const std::string& name, std::string& out) {
    const auto at = files.find(name);
    if (at != files.end()) out = at->second;
    return at != files.end();
  };
  return cl::read_rtcw_voices(open, &voices, &why);
}

constexpr const char* kAxis = "scripts/wm_axis_chat.voice";
constexpr const char* kAllies = "scripts/wm_allies_chat.voice";

}  // namespace

TEST(each_side_calls_by_its_own_list_and_one_of_a_words_calls_is_picked) {
  const Files files = {{kAxis, "male\nYes { a.wav \"Ja!\" }\n"}, {kAllies, R"(male
// what they say
Medic
{
  m1.wav "Medic!"  sprites/voiceMedic
  m2.wav "Over here!"
}
Empty { }
)"}};
  cl::RtcwVoices voices;
  std::string why;
  CHECK_MSG(read(files, voices, why), why);
  ge::core::Rng rng = ge::core::make_rng(1);
  const cl::RtcwCall* yes = cl::rtcw_call(voices, 1, "yes", rng);
  CHECK(yes != nullptr && yes->file == "a.wav" && yes->line == "Ja!" && yes->sign.empty());
  CHECK(cl::rtcw_call(voices, 2, "yes", rng) == nullptr);
  CHECK(cl::rtcw_call(voices, 2, "Empty", rng) == nullptr);
  std::set<std::string> said;
  for (int i = 0; i < 40; ++i) {
    const cl::RtcwCall* c = cl::rtcw_call(voices, 2, "MEDIC", rng);
    CHECK(c != nullptr);
    if (c != nullptr) said.insert(c->line + c->sign);
  }
  CHECK(said == (std::set<std::string>{"Medic!sprites/voiceMedic", "Over here!"}));
}

TEST(a_list_that_is_missing_or_broken_is_told_and_the_other_stands) {
  cl::RtcwVoices voices;
  std::string why;
  CHECK(!read({{kAllies, "male No { n.wav \"No.\" }"}}, voices, why));
  CHECK_MSG(why == "scripts/wm_axis_chat.voice is not in the packs", why);
  CHECK(voices.sides[1].size() == 1);
  CHECK(!read({{kAxis, "male"}, {kAllies, "male\nNo { n.wav \"No.\"\n"}}, voices, why));
  CHECK_MSG(why == "scripts/wm_allies_chat.voice: no closing '}' for 'No'", why);
}

TEST(a_line_says_who_called_from_where_and_to_whom) {
  using By = cl::RtcwHeardBy;
  CHECK(cl::rtcw_call_line(By::all, "Joe", "Bunker", '2', "Yes!") == "Joe ^3(Bunker): ^2Yes!");
  CHECK(cl::rtcw_call_line(By::side, "Joe", "", '5', "Yes!") == "(Joe)^3( ): ^5Yes!");
  CHECK(cl::rtcw_call_line(By::one, "Joe", "Sea", '6', "Yes!") == "[Joe]^3[Sea]: ^6Yes!");
  CHECK(cl::rtcw_call_is_taunt("taunt") && !cl::rtcw_call_is_taunt("Medic"));
}
