// Quake's monsters' attacks as one code (games/q1/defs/q1_monster_attacks.hpp): what each does on
// which step, played over a host that only writes down what it is told.
//
// ge:summary Quake's monsters' attacks step by step over a recording host
// ge:keywords q1_acts monster-attack one-path cr_monsters knight-charge scrag-spit
// ge:skill classic shooter
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_attacks.hpp"

#if SE_BUILT_Q1
namespace acts = ge::classic::q1_acts;
using acts::Slot;

namespace {

// Writes "<step>:<what>" for each thing done.
struct Host {
  std::string told;
  int at = 0;
  float dist = 50, drawn = 0.5f, kept = 0;

  void add(const std::string& w) { told += std::to_string(at) + ":" + w + " "; }
  float roll() const { return drawn; }
  float foe_dist() const { return dist; }
  static bool sees_foe() { return true; }
  static void aim() {}
  static void charge(float /*dist*/) {}
  static void say(acts::Voice /*v*/, std::string_view /*sound*/) {}
  static void flash(bool /*lit*/) {}
  void pellets(int count, float /*points*/, float /*spread*/) {
    add("pellets" + std::to_string(count));
  }
  void blow(int draws, float factor) {
    add("blow" + std::to_string(draws) + "x" + std::to_string(static_cast<int>(factor)));
  }
  void claws(float /*points*/) { add("claws"); }
  void hurl(const acts::Thrown& t, int n, float /*aside*/) {
    add(std::string(t.model.substr(6)) + std::to_string(n));
  }
  void stroke(float /*reach*/, float /*points*/) { add("stroke"); }
  float claw() const { return kept; }
  void set_claw(float factor) { kept = factor; }
};

// The whole attack: what it did, then its number of steps.
std::string play(std::string_view kind, Slot slot, Host h = {}) {
  for (h.at = 1; acts::step(h, kind, slot, h.at) && h.at < 100;) h.at++;
  return h.told + "/" + std::to_string(h.at);
}

}  // namespace

TEST(each_of_quakes_monsters_attacks_on_its_own_steps) {
  struct Row {
    const char* kind;
    Slot slot;
    const char* told;
  };
  for (const Row& r : {
           Row{"monster_army", Slot::missile, "5:pellets4 /8"},
           Row{"monster_dog", Slot::melee, "3:blow3x8 /5"},
           Row{"monster_knight", Slot::melee, "3:blow3x3 5:blow3x3 /6"},
           Row{"monster_ogre", Slot::missile, "3:grenade.mdl0 /5"},
           Row{"monster_ogre", Slot::melee, "3:blow3x4 4:blow3x4 5:blow3x4 6:blow3x4 /8"},
           Row{"monster_zombie", Slot::missile, "4:zom_gib.mdl0 /6"},
           Row{"monster_wizard", Slot::missile, "4:w_spike.mdl0 9:w_spike.mdl1 /10"},
           Row{"monster_fish", Slot::melee, "3:blow2x3 /5"},
           Row{"monster_demon1", Slot::melee, "3:claws 6:claws /8"},
           Row{"monster_shambler", Slot::missile, "4:stroke 5:stroke 6:stroke /9"},
           Row{"monster_shambler", Slot::melee, "5:blow3x20 /9"},
           Row{"monster_shalrath", Slot::missile, "6:v_spike.mdl0 /9"},
           Row{"monster_enforcer", Slot::missile, "4:laser.mdl0 6:laser.mdl0 /9"},
           Row{"monster_hell_knight", Slot::melee, "3:blow3x3 5:blow3x3 /6"},
       }) {
    const std::string got = play(r.kind, r.slot);
    CHECK_MSG(got == r.told, std::string(r.kind) + ": " + got);
  }
}

TEST(the_death_knight_fans_six_bolts_and_strikes_all_along_its_charge) {
  const auto count = [](const std::string& in, std::string_view w) {
    int n = 0;
    for (size_t i = in.find(w); i != std::string::npos; i = in.find(w, i + 1)) n++;
    return n;
  };
  CHECK(count(play("monster_hell_knight", Slot::missile), "4:k_spike") == acts::kFan);
  CHECK(count(play("monster_hell_knight", Slot::charge), "blow3x2") == 7);
}

TEST(the_shambler_smashes_with_both_hands_one_time_in_three) {
  Host h;
  h.drawn = 0.2f;
  CHECK(play("monster_shambler", Slot::melee, h) == "5:blow3x40 /9");
}
#endif  // SE_BUILT_Q1
