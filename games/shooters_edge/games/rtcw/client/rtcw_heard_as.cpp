// Return to Castle Wolfenstein heard as another classic game (rtcw_heard_as.hpp).
//
// ge:summary Return to Castle Wolfenstein's sounds by what they are for, a column for
// ge:summary each older game
// ge:keywords rtcw remix cr_sounds rtcw_heard_as sound-table voice cr_announcer voice-standing
// ge:skill audio classic
// ge:test tests/rtcw_heard_as_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_heard_as.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "gen3/text.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr std::array<std::string_view, 3> kGames = {"q1", "q2", "q3"};

struct Pair {
  std::string_view ours;
  std::array<std::string_view, kGames.size()> theirs;  // in kGames' order; "": it makes none
};

constexpr Pair kFiles[] = {
    // What is picked up.
    {"misc/w_pkup.wav", {"weapons/pkup.wav", "misc/w_pkup.wav", "misc/w_pkup.wav"}},
    {"misc/am_pkup.wav", {"weapons/lock4.wav", "misc/am_pkup.wav", "misc/am_pkup.wav"}},
    {"pickup/armor/body_pickup.wav",
     {"items/armor1.wav", "misc/ar1_pkup.wav", "misc/ar2_pkup.wav"}},
    {"pickup/armor/head_pickup.wav",
     {"items/armor1.wav", "misc/ar3_pkup.wav", "misc/ar1_pkup.wav"}},
    {"items/n_health.wav", {"items/r_item1.wav", "items/n_health.wav", "items/n_health.wav"}},
    {"pickup/health/health_pickup.wav",
     {"items/health1.wav", "items/l_health.wav", "items/l_health.wav"}},
    {"multiplayer/health_pickup.wav",
     {"items/health1.wav", "items/l_health.wav", "items/l_health.wav"}},
    // What every body does.
    {"player/land1.wav", {"player/land.wav", "player/land1.wav", "player/land1.wav"}},
    {"multiplayer/land_hurt.wav",
     {"player/land2.wav", "player/male/fall2.wav", "player/sarge/fall1.wav"}},
    {"player/gibsplt1.wav", {"player/udeath.wav", "misc/udeath.wav", "player/gibsplt1.wav"}},
    {"player/watr_in.wav", {"player/inh2o.wav", "player/watr_in.wav", "player/watr_in.wav"}},
    {"player/watr_out.wav", {"misc/outwater.wav", "player/watr_out.wav", "player/watr_out.wav"}},
    {"player/watr_un.wav", {"", "player/watr_un.wav", "player/watr_un.wav"}},
    {"player/gurp1.wav", {"player/drown1.wav", "player/male/gurp1.wav", "player/gurp1.wav"}},
    {"player/gurp2.wav", {"player/drown2.wav", "player/male/gurp2.wav", "player/gurp2.wav"}},
};

// What a man cries, whoever he is: the file's own name.
constexpr Pair kCries[] = {
    {"jump1.wav", {"player/plyrjmp8.wav", "player/male/jump1.wav", "player/sarge/jump1.wav"}},
    {"fall1.wav", {"player/land2.wav", "player/male/fall1.wav", "player/sarge/fall1.wav"}},
    {"fall2.wav", {"player/land2.wav", "player/male/fall2.wav", "player/sarge/fall1.wav"}},
    {"pain25_1.wav", {"player/pain1.wav", "player/male/pain25_1.wav", "player/sarge/pain25_1.wav"}},
    {"pain50_1.wav", {"player/pain3.wav", "player/male/pain50_1.wav", "player/sarge/pain50_1.wav"}},
    {"pain75_1.wav", {"player/pain5.wav", "player/male/pain75_1.wav", "player/sarge/pain75_1.wav"}},
    {"pain100_1.wav",
     {"player/pain6.wav", "player/male/pain100_1.wav", "player/sarge/pain100_1.wav"}},
    {"death1.wav", {"player/death1.wav", "player/male/death1.wav", "player/sarge/death1.wav"}},
    {"death2.wav", {"player/death2.wav", "player/male/death2.wav", "player/sarge/death2.wav"}},
    {"death3.wav", {"player/death3.wav", "player/male/death3.wav", "player/sarge/death3.wav"}},
    {"gasp.wav", {"player/gasp2.wav", "player/gasp1.wav", "player/sarge/gasp.wav"}},
};

// Four steps of each kind of ground here, and four through water. Quake's men are heard in water
// alone; Quake II and Quake III Arena have one plain set beside.
std::string_view step_as(std::string_view name, size_t game) {
  constexpr std::string_view kSteps[2][4] = {
      {"player/step1.wav", "player/step2.wav", "player/step3.wav", "player/step4.wav"},
      {"player/footsteps/step1.wav", "player/footsteps/step2.wav", "player/footsteps/step3.wav",
       "player/footsteps/step4.wav"}};
  constexpr std::string_view kWades[2][4] = {
      {"misc/water1.wav", "misc/water2.wav", "misc/water1.wav", "misc/water2.wav"},
      {"player/wade1.wav", "player/wade2.wav", "player/wade3.wav", "player/wade1.wav"}};
  constexpr std::string_view kEnd = ".wav";
  const char last = name.size() > kEnd.size() ? name[name.size() - kEnd.size() - 1] : '1';
  const size_t n = last >= '1' && last <= '4' ? size_t(last - '1') : 0;
  if (name.find("splash") != std::string_view::npos) return game == 2 ? name : kWades[game][n];
  return game == 0 ? std::string_view() : kSteps[game - 1][n];
}

// The player's health and view, the blows he took and the hits he landed.
void own_fight_told(const DemoState& s, const RtcwDemoView& v, VoiceStanding& out) {
  constexpr float kFrom = 64;  // map units back along the blow: only its way is known
  const RtcwOwnFight& f = v.fight;
  out.health = v.player.stats[gc::kRtcwStatHealth];
  out.dead = out.health <= 0;
  out.eye = s.eye;
  out.view_angles = s.angles;
  out.hits = f.hits;
  out.hurts = f.hurts;
  out.blows = f.blows;
  out.blow_cost = f.cost;
  out.blow_from = s.eye - ge::shooter::Vec3f{f.way[0], f.way[1], f.way[2]} * kFrom;
}

}  // namespace

std::string_view rtcw_heard_as(std::string_view name, std::string_view game) {
  const auto at = std::ranges::find(kGames, game);
  if (at == kGames.end()) return name;
  const auto column = size_t(at - kGames.begin());
  for (const Pair& p : kFiles)
    if (ge::gen3::same_text(p.ours, name)) return p.theirs[column];
  constexpr std::string_view kMen = "player/", kSteps = "player/footsteps/";
  const bool cries = name.starts_with('*');
  if (name.starts_with(kSteps)) return step_as(name, column);
  if (!cries && !name.starts_with(kMen)) return name;
  const std::string_view what = name.substr(cries ? 1 : name.rfind('/') + 1);
  for (const Pair& p : kCries)
    if (ge::gen3::same_text(p.ours, what)) return p.theirs[column];
  return name;
}

bool rtcw_voice_standing(const DemoState& s, VoiceStanding& out) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  if (v == nullptr) return false;
  out = {};
  out.seen = true;
  out.level = s.levels;
  out.time_ms = v->time_ms;
  own_fight_told(s, *v, out);
  // The campaign is no match: nothing is announced and no medal given.
  if (v->release != gc::RtcwRelease::kMulti || !v->match.texts) return true;
  const hud::RtcwMatchTexts& t = *v->match.texts;
  using Stage = hud::RtcwMatchStage;
  out.in_game = true;
  out.played_ms = v->time_ms - t.begun;
  out.starts_ms = t.stage == Stage::counting ? t.counts_to : 0;
  out.warm_up = t.stage == Stage::counting || t.stage == Stage::warmup || t.stage == Stage::waiting;
  out.ending = t.stage == Stage::shown || s.intermission;
  out.teams = true;
  out.time_limit = int32_t(t.limit_minutes);
  // A medal is given by the kill, and a match's points are given for much else. Nobody leads a
  // match of two sides, so the others' are not told.
  out.score = v->fight.kills;
  out.melee = v->fight.weapon == gc::kRtcwWeaponKnife;
  out.precise =
      v->fight.weapon == gc::kRtcwWeaponMauser || v->fight.weapon == gc::kRtcwWeaponSniperrifle;
  out.precise_rounds = v->fight.rounds;
  return true;
}

}  // namespace shooters_edge::client
