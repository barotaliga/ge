// The pairs behind q3_heard.hpp, a row a part: the voices are named by their file alone, since
// each figure has its own folder of them.
//
// ge:summary The table of Quake III Arena's sounds and Quake's and Quake II's of the same part
// ge:keywords q3 cr_sounds q3_heard_as sound-pairs voices steps pickups powers teleport
// ge:skill audio classic
// ge:test tests/shooters_edge_q3_event_sounds_test.cpp
#include "shooters_edge/games/q3/client/q3_heard.hpp"

#include "shooters_edge/profiles/remix_sounds.hpp"

namespace shooters_edge::client {
namespace {

struct Pair {
  std::string_view q3, q1, q2;
};

constexpr Pair kThings[] = {
    {"misc/w_pkup.wav", "weapons/pkup.wav", "misc/w_pkup.wav"},
    {"misc/am_pkup.wav", "weapons/lock4.wav", "misc/am_pkup.wav"},
    {"misc/ar1_pkup.wav", "items/armor1.wav", "misc/ar2_pkup.wav"},  // the shard's in both
    {"misc/ar2_pkup.wav", "items/armor1.wav", "misc/ar1_pkup.wav"},
    {"items/s_health.wav", "items/r_item1.wav", "items/s_health.wav"},
    {"items/n_health.wav", "items/r_item1.wav", "items/n_health.wav"},
    {"items/l_health.wav", "items/health1.wav", "items/l_health.wav"},
    {"items/m_health.wav", "items/r_item2.wav", "items/m_health.wav"},
    {"items/quaddamage.wav", "items/damage.wav", "items/pkup.wav"},
    {"items/invisibility.wav", "items/inv1.wav", "items/pkup.wav"},
    {"items/haste.wav", "items/protect.wav", "items/pkup.wav"},
    {"items/regeneration.wav", "items/suit.wav", "items/pkup.wav"},
    {"items/flight.wav", "items/suit.wav", "items/pkup.wav"},
    {"items/holdable.wav", "items/r_item1.wav", "items/pkup.wav"},
    {"items/respawn1.wav", "items/itembk2.wav", "items/respawn1.wav"},
    {"items/poweruprespawn.wav", "items/itembk2.wav", "items/respawn1.wav"},
    {"world/telein.wav", "misc/r_tele1.wav", "misc/tele1.wav"},
    {"world/teleout.wav", "misc/r_tele2.wav", "misc/tele1.wav"},
};

constexpr Pair kBodies[] = {
    {"player/land1.wav", "player/land.wav", "player/land1.wav"},
    {"player/watr_in.wav", "player/inh2o.wav", "player/watr_in.wav"},
    {"player/watr_out.wav", "misc/outwater.wav", "player/watr_out.wav"},
    {"player/watr_un.wav", "", "player/watr_un.wav"},
    {"player/gurp1.wav", "player/drown1.wav", "player/male/gurp1.wav"},
    {"player/gurp2.wav", "player/drown2.wav", "player/male/gurp2.wav"},
    {"player/gibsplt1.wav", "player/udeath.wav", "misc/udeath.wav"},
    {"player/talk.wav", "misc/talk.wav", "misc/talk.wav"},
    {"player/footsteps/splash1.wav", "misc/water1.wav", "player/wade1.wav"},
    {"player/footsteps/splash2.wav", "misc/water2.wav", "player/wade2.wav"},
    {"player/footsteps/splash3.wav", "misc/water1.wav", "player/wade3.wav"},
    {"player/footsteps/splash4.wav", "misc/water2.wav", "player/wade1.wav"},
};

constexpr Pair kVoices[] = {
    {"jump1.wav", "player/plyrjmp8.wav", "player/male/jump1.wav"},
    {"pain25_1.wav", "player/pain1.wav", "player/male/pain25_1.wav"},
    {"pain50_1.wav", "player/pain3.wav", "player/male/pain50_1.wav"},
    {"pain75_1.wav", "player/pain5.wav", "player/male/pain75_1.wav"},
    {"pain100_1.wav", "player/pain6.wav", "player/male/pain100_1.wav"},
    {"death1.wav", "player/death1.wav", "player/male/death1.wav"},
    {"death2.wav", "player/death2.wav", "player/male/death2.wav"},
    {"death3.wav", "player/death3.wav", "player/male/death3.wav"},
    {"fall1.wav", "player/land2.wav", "player/male/fall1.wav"},
    {"falling1.wav", "", ""},
    {"gasp.wav", "player/gasp2.wav", "player/gasp1.wav"},
    {"drown.wav", "player/h2odeath.wav", "player/male/drown1.wav"},
    {"taunt.wav", "", ""},
};

// A step of any kind of boot: Quake II's four by the step's own number, none in Quake.
std::string_view step_as(std::string_view file, bool q1) {
  constexpr std::string_view kSteps[] = {"player/step1.wav", "player/step2.wav", "player/step3.wav",
                                         "player/step4.wav"};
  if (q1) return {};
  const char n = file.size() > 5 ? file[file.size() - 5] : '1';
  return kSteps[n >= '1' && n <= '4' ? n - '1' : 0];
}

}  // namespace

std::string_view q3_heard_as(std::string_view name, std::string_view game) {
  if (game == "rtcw") return profiles::heard_as(name, game);
  const bool q1 = game == "q1";
  if (!q1 && game != "q2") return name;
  for (const Pair& p : kThings)
    if (p.q3 == name) return q1 ? p.q1 : p.q2;
  for (const Pair& p : kBodies)
    if (p.q3 == name) return q1 ? p.q1 : p.q2;
  constexpr std::string_view kPlayer = "player/", kSteps = "player/footsteps/";
  if (name.starts_with(kSteps)) return step_as(name, q1);
  const size_t folder = name.find('/', kPlayer.size());
  if (!name.starts_with(kPlayer) || folder == std::string_view::npos) return name;
  const std::string_view file = name.substr(folder + 1);
  for (const Pair& p : kVoices)
    if (p.q3 == file) return q1 ? p.q1 : p.q2;
  return name;
}

}  // namespace shooters_edge::client
