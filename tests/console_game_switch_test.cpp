// Switching games in one program (engine/console/game_switch.hpp): the game's layer and scope, the
// shared settings added once, the program reset and the module registered on every load, kept
// state rested, the switch's count, and a config read in the series' meanings.
//
// ge:summary Tests: game layers switched, scope, shared settings once, kept state, series reading
// ge:keywords test console game-layer switch scope kept-state series
// ge:skill console testing
// ge:test tests/console_game_switch_test.cpp
#include <array>
#include <initializer_list>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/game_switch.hpp"

using namespace ge::console;

namespace {

struct Counter : KeptGameState {
  int* hits;
  explicit Counter(int* h) : hits(h) {}
  void rest() override { ++*hits; }
};

// A setting as it should stand: its value and the layer it belongs to ("" when it must be gone).
struct Want {
  const char* name;
  const char* value;
  const char* layer;
};

bool stands(const Cvars& table, std::initializer_list<Want> wants) {
  for (const Want& w : wants) {
    const Cvar* c = table.find(w.name);
    const bool gone = *w.layer == '\0';
    if (gone != (c == nullptr)) return false;
    if (c != nullptr && (c->value != w.value || c->layer != w.layer)) return false;
  }
  return true;
}

// Two games over an engine layer: "alpha" shares `v_spread` with the series and means its own
// `r_hue`; "beta" brings `beta_only`. Each call the switch makes is noted in order.
class TwoGames {
 public:
  Cvars table;
  std::vector<std::string> notes;
  int shared_made{0};
  int alpha_rested{0};
  GameSwitch swap{table, wiring()};

  TwoGames() {
    // The engine's two settings both games meet, each as name, default and help.
    static constexpr std::array<std::array<const char*, 3>, 2> kEngine{
        {{"v_spread", "100", "How far shots spread."}, {"r_hue", "0", "Hue."}}};
    table.set_layer("engine");
    for (const auto& row : kEngine) table.add({.name = row[0], .fallback = row[1], .help = row[2]});
  }

 private:
  void alpha(Cvars& cv) {
    cv.add({.name = "v_spread", .fallback = "90", .help = "Spread.", .overlap = Overlap::same});
    cv.add({.name = "r_hue", .fallback = "2", .help = "Its hue.", .overlap = Overlap::own});
    if (swap.kept("alpha") == nullptr) swap.keep("alpha", std::make_unique<Counter>(&alpha_rested));
  }

  GameSwitchCalls wiring() {
    GameSwitchCalls w;
    w.shared_layer = "classic";
    w.shared_probe = "cl_shared";
    w.add_shared = [this](Cvars& cv) {
      ++shared_made;
      cv.add({.name = "cl_shared", .fallback = "1", .help = "Shared."});
    };
    w.reset_program = [this] { notes.emplace_back("reset"); };
    w.register_game = [this](Cvars& cv, std::string_view id) {
      notes.push_back("register " + std::string(id));
      if (id == "alpha") return alpha(cv);
      cv.add({.name = "beta_only", .fallback = "5", .help = "Beta's."});
    };
    w.after = [this](std::string_view id) { notes.push_back("after " + std::string(id)); };
    return w;
  }
};

}  // namespace

TEST(each_game_has_a_layer_by_id_and_a_scope_by_folder) {
  const bool names[] = {layer_for_game("q2") == "game:q2",
                        names_a_game("game:q2"),
                        !names_a_game("shell"),
                        !names_a_game("gamex"),
                        scope_for_game("BaseQ2", "q2") == "baseq2",
                        scope_for_game("", "Q3") == "q3"};
  for (const bool ok : names) CHECK(ok);
}

TEST(a_game_loads_over_the_shared_settings_in_order) {
  TwoGames g;
  const bool empty_before = g.swap.layer_in_use().empty();
  g.swap.switch_to("alpha", "id1");
  const std::vector<std::string> order{"reset", "register alpha", "after alpha"};
  CHECK(empty_before && g.swap.layer_in_use() == "game:alpha" && g.table.scope() == "id1");
  CHECK(g.notes == order && g.shared_made == 1 && g.table.clashes().empty());
  CHECK(stands(g.table, {{"cl_shared", "1", "classic"},
                         {"v_spread", "90", "game:alpha"},
                         {"r_hue", "2", "game:alpha"}}));
}

TEST(a_switch_drops_the_game_and_counts_what_moved) {
  TwoGames g;
  g.swap.switch_to("alpha", "id1");
  // v_spread and r_hue given back to the engine, beta_only added; the shared settings stay.
  CHECK(g.swap.switch_to("beta", "beta") == 3);
  CHECK(stands(g.table, {{"v_spread", "100", "engine"},
                         {"r_hue", "0", "engine"},
                         {"beta_only", "5", "game:beta"},
                         {"cl_shared", "1", "classic"}}));
  CHECK(g.shared_made == 1 && g.alpha_rested == 1);
  g.swap.switch_to("alpha", "id1");
  CHECK(stands(g.table, {{"beta_only", "", ""}}));
  CHECK(g.alpha_rested == 1);  // its own game is loaded, so it is not rested again
}

TEST(a_config_is_read_in_the_series_meanings_and_the_games_own_values_come_back) {
  TwoGames g;
  g.swap.switch_to("alpha", "id1");
  g.table.set("r_hue", "7", Source::local);       // the game's own value
  g.table.set("v_spread", "110", Source::local);  // the series' setting
  bool series_seen = false;
  g.swap.read_in_series([&g, &series_seen] {
    // The series' hue while reading; the shared v_spread keeps the value the player set.
    series_seen = stands(g.table, {{"r_hue", "0", "engine"}, {"v_spread", "110", "engine"}});
    g.table.set("r_hue", "1", Source::local);
  });
  CHECK(series_seen);
  CHECK(stands(g.table, {{"r_hue", "7", "game:alpha"}}) && g.swap.layer_in_use() == "game:alpha");
}

TEST(reading_with_no_game_loaded_only_reads) {
  TwoGames g;
  int reads = 0;
  g.swap.read_in_series([&reads] { ++reads; });
  CHECK(reads == 1 && g.notes.empty());
}
