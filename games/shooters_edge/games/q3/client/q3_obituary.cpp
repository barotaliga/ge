// Quake III Arena's death lines (q3_obituary.hpp): the causes, the weapons and their words, the
// voice's word, the killer's centred line, the feed's templates.
//
// ge:summary q3_death_line, q3_fragged_line and q3_obituaries defined: a table a means
// ge:keywords q3 obituary death-line means-of-death you-fragged templates
// ge:skill shooter ui
// ge:test tests/shooters_edge_q3_obituary_test.cpp
#include "shooters_edge/games/q3/client/q3_obituary.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <utility>

#include "shooters_edge/classic/lent_deaths.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

// How each means is told. `cause`: the level's words, whoever did it. `before` and `after`: the
// words round a killer's name. `feed`: the frag feed's word for the weapon ("" a cause).
struct Told {
  int32_t means;
  const char* cause;
  const char* before;
  const char* after;
  const char* feed;
};

constexpr std::array<Told, 22> kTold = {{
    {gc::kQ3MeansSuicide, "suicides", nullptr, nullptr, ""},
    {gc::kQ3MeansFalling, "cratered", nullptr, nullptr, ""},
    {gc::kQ3MeansCrush, "was squished", nullptr, nullptr, ""},
    {gc::kQ3MeansWater, "sank like a rock", nullptr, nullptr, ""},
    {gc::kQ3MeansSlime, "melted", nullptr, nullptr, ""},
    {gc::kQ3MeansLava, "does a back flip into the lava", nullptr, nullptr, ""},
    {gc::kQ3MeansTargetLaser, "saw the light", nullptr, nullptr, ""},
    {gc::kQ3MeansTriggerHurt, "was in the wrong place", nullptr, nullptr, ""},
    {gc::kQ3MeansGrapple, nullptr, "was caught by", "", "hook"},
    {gc::kQ3MeansGauntlet, nullptr, "was pummeled by", "", "gauntlet"},
    {gc::kQ3MeansMachinegun, nullptr, "was machinegunned by", "", "mg"},
    {gc::kQ3MeansShotgun, nullptr, "was gunned down by", "", "sg"},
    {gc::kQ3MeansGrenade, nullptr, "ate", "'s grenade", "gl"},
    {gc::kQ3MeansGrenadeSplash, nullptr, "was shredded by", "'s shrapnel", "gl"},
    {gc::kQ3MeansRocket, nullptr, "ate", "'s rocket", "rl"},
    {gc::kQ3MeansRocketSplash, nullptr, "almost dodged", "'s rocket", "rl"},
    {gc::kQ3MeansPlasma, nullptr, "was melted by", "'s plasmagun", "pg"},
    {gc::kQ3MeansPlasmaSplash, nullptr, "was melted by", "'s plasmagun", "pg"},
    {gc::kQ3MeansRailgun, nullptr, "was railed by", "", "rg"},
    {gc::kQ3MeansLightning, nullptr, "was electrocuted by", "", "lg"},
    {gc::kQ3MeansBfg, nullptr, "was blasted by", "'s BFG", "bfg"},
    {gc::kQ3MeansBfgSplash, nullptr, "was blasted by", "'s BFG", "bfg"},
}};
// A telefrag and any other kill by a player.
constexpr Told kTelefrag = {gc::kQ3MeansTelefrag, nullptr, "tried to invade", "'s personal space",
                            "telefrag"};
constexpr Told kOther = {gc::kQ3MeansUnknown, nullptr, "was killed by", "", ""};

const Told* told_of(int32_t means) {
  for (const Told& t : kTold)
    if (t.means == means) return &t;
  return means == gc::kQ3MeansTelefrag ? &kTelefrag : nullptr;
}

// One's own weapon: its words, `@` the voice's reflexive word ("herself") and `~` its possessive
// ("her"). Any weapon not listed is the last row's.
struct OwnWords {
  int32_t means;
  std::string_view words;
};
constexpr std::array<OwnWords, 5> kOwnWords = {{
    {gc::kQ3MeansGrenadeSplash, "tripped on ~ own grenade"},
    {gc::kQ3MeansRocketSplash, "blew @ up"},
    {gc::kQ3MeansPlasmaSplash, "melted @"},
    {gc::kQ3MeansBfgSplash, "should have used a smaller gun"},
    {-1, "killed @"},
}};

std::string own_words(int32_t means, gc::Q3Voice voice) {
  constexpr std::array<std::array<std::string_view, 2>, 3> kVoice = {
      {{"himself", "his"}, {"herself", "her"}, {"itself", "its"}}};
  const auto& [self, whose] = kVoice[static_cast<size_t>(voice)];
  const auto row = std::find_if(kOwnWords.begin(), kOwnWords.end() - 1,
                                [&](const OwnWords& w) { return w.means == means; });
  std::string out;
  for (const char c : row->words) {
    if (c == '@')
      out += self;
    else if (c == '~')
      out += whose;
    else
      out += c;
  }
  return out;
}

}  // namespace

std::string q3_death_line(int32_t means, std::string_view victim, std::string_view killer, bool own,
                          gc::Q3Voice voice) {
  std::string line(victim);
  line += ' ';
  const Told* t = told_of(means);
  if (t != nullptr && t->cause != nullptr) return line + t->cause + '.';
  if (own) return line + own_words(means, voice) + '.';
  if (killer.empty()) return line + "died.";
  if (t == nullptr) t = &kOther;
  line += t->before;
  line += ' ';
  line += killer;
  line += t->after;
  return line;
}

std::string q3_lent_death_line(const server::Q3Wear* wear, int32_t means, std::string_view victim,
                               std::string_view killer, bool own) {
  constexpr std::pair<int32_t, int32_t> kSlotOf[] = {
      {gc::kQ3MeansGauntlet, gc::kQ3Gauntlet},
      {gc::kQ3MeansMachinegun, gc::kQ3Machinegun},
      {gc::kQ3MeansShotgun, gc::kQ3Shotgun},
      {gc::kQ3MeansGrenade, gc::kQ3GrenadeLauncher},
      {gc::kQ3MeansGrenadeSplash, gc::kQ3GrenadeLauncher},
      {gc::kQ3MeansRocket, gc::kQ3RocketLauncher},
      {gc::kQ3MeansRocketSplash, gc::kQ3RocketLauncher},
      {gc::kQ3MeansPlasma, gc::kQ3PlasmaGun},
      {gc::kQ3MeansPlasmaSplash, gc::kQ3PlasmaGun},
      {gc::kQ3MeansRailgun, gc::kQ3Railgun},
      {gc::kQ3MeansLightning, gc::kQ3LightningGun},
  };
  for (const auto& [m, weapon] : kSlotOf)
    if (m == means)
      if (const gc::LentArm* arm = server::q3_lent_arm(wear, weapon))
        return gc::lent_death_line(*arm, victim, killer, own);
  return {};
}

std::string q3_fragged_line(std::string_view victim, bool teams, int rank, bool tied, int score) {
  std::string line = "You fragged ";
  line += victim;
  if (teams) return line;
  return line + '\n' + hud::q3_place_words(rank + 1, tied) + " place with " + std::to_string(score);
}

void q3_obituaries(ge::shooter::ObituaryBook& book) {
  for (const Told& t : kTold) {
    if (t.cause != nullptr) {
      book.add("world_", q3_death_line(t.means, "%1", "", false, gc::Q3Voice::male));
      continue;
    }
    book.add(std::string("obit_") + t.feed, q3_death_line(t.means, "%1", "%2", false, {}));
  }
  book.add("obit_telefrag", q3_death_line(gc::kQ3MeansTelefrag, "%1", "%2", false, {}));
  book.add("obit_", q3_death_line(gc::kQ3MeansUnknown, "%1", "%2", false, {}));
  // One's own, each voice; the feed's word is the weapon's that did it.
  constexpr std::array<std::pair<int32_t, const char*>, 5> kOwn = {{
      {gc::kQ3MeansGrenadeSplash, "gl"},
      {gc::kQ3MeansRocketSplash, "rl"},
      {gc::kQ3MeansPlasmaSplash, "pg"},
      {gc::kQ3MeansBfgSplash, "bfg"},
      {gc::kQ3MeansUnknown, ""},
  }};
  for (const auto& [means, word] : kOwn)
    for (const gc::Q3Voice v : {gc::Q3Voice::male, gc::Q3Voice::female, gc::Q3Voice::neuter})
      book.add(std::string("self_") + word, q3_death_line(means, "%1", "", true, v));
  book.add("world_", q3_death_line(gc::kQ3MeansUnknown, "%1", "", false, {}));
  // Another game's weapons in the slots (`cr_items`), under their own names.
  if (const server::Q3Wear* lent = server::q3_lent_wear("rtcw"))
    for (int w = 1; w < gc::kQ3WeaponCount; ++w)
      if (const gc::LentArm* arm = server::q3_lent_arm(lent, w)) {
        book.add("obit_" + std::string(arm->name), gc::lent_death_line(*arm, "%1", "%2", false));
        book.add("self_" + std::string(arm->name), gc::lent_death_line(*arm, "%1", "", true));
      }
}

namespace {

struct Voices {
  const gc::content::SearchPath* files = nullptr;
  std::map<std::string, gc::Q3Voice, std::less<>> read;  // by figure, once each
};
Voices& voices() {
  static Voices v;
  return v;
}

}  // namespace

gc::Q3Voice q3_figure_voice(std::string_view figure) {
  Voices& v = voices();
  if (v.files == nullptr || figure.empty()) return gc::Q3Voice::male;
  if (const auto it = v.read.find(figure); it != v.read.end()) return it->second;
  gc::Q3AnimTable table;
  std::string why;
  const gc::Q3Voice voice = gc::content::open_q3_anim_table(*v.files, figure, table, why)
                                ? table.voice
                                : gc::Q3Voice::male;
  v.read.emplace(std::string(figure), voice);
  return voice;
}

void q3_read_voices_from(const gc::content::SearchPath* files) {
  Voices& v = voices();
  v.files = files;
  v.read.clear();
}

}  // namespace shooters_edge::client
