// The controls deck in a game's frame (engine/platform/controls_deck.hpp): recorded, played with
// the map and from where the player stands, given back, and refused. No window is opened.
//
// ge:summary Tests: the controls deck records, plays, restores the settings, and refuses a server
// ge:keywords test controls_record controls_play controls_play_here controls_stop controls-deck
// ge:skill input platform testing
#include <filesystem>
#include <fstream>
#include <sstream>

#include "check.hpp"
#include "platform/controls_deck.hpp"

namespace gi = ge::input;
namespace gp = ge::platform;

namespace {

constexpr uint16_t kW = 26, kEscape = 41, kF5 = 62;

// A game: a console, a map, a player W moves.
struct Game {
  ge::console::Console con;
  std::string map = "dm3", refuses;
  double x = 0, sensitivity = 3;
  int loads = 0, loading = 0, puts = 0;
  bool quit = false;
  uint64_t now = gp::now_ns(), clock = 0;
  gi::InputState state;
  gp::InputSnapshot in;
  std::filesystem::path dir;
  gp::ControlsDeck deck;

  explicit Game(const std::filesystem::path& d) : dir(d), deck(con, host()) {
    con.cvars().bind({.name = "sensitivity",
                      .fallback = "3",
                      .flags = ge::console::kArchive,
                      .help = "The mouse's speed."},
                     &sensitivity);
    con.add_command("quit", "Leaves.", [this](auto&, const auto&) { quit = true; });
  }
  gp::ControlsHost host() {
    gp::ControlsHost h;
    h.describe = [this](gi::ControlsStart& s) { s.set_fact("map", map); };
    h.refuses_play = [this] { return refuses; };
    h.load = [this](const gi::ControlsStart& s, const std::vector<uint8_t>&, std::string&) {
      map = s.fact("map");
      loads++;
      loading = 3;
      return true;
    };
    h.ready = [this] { return --loading <= 0; };
    h.put = [this](const gi::ControlsStart& s) {
      puts++;
      x = s.place->at[0];
    };
    h.place = [this]() -> std::optional<gi::ControlsPlace> {
      if (map.empty()) return std::nullopt;
      return gi::ControlsPlace{{x, 0, 0}, {}, {}};
    };
    h.folder = [this] { return dir; };
    h.terminal = [] { return false; };
    return h;
  }
  void frame(gi::Queue q = {}) {
    now += 10'000'000;
    q.read_ns = now;
    const uint64_t t = deck.frame(now, in, q);
    gi::update(state, q);
    if (clock != 0 && state.keys_held[kW]) x += static_cast<double>(t - clock) * 1e-9 * 100;
    CHECK(t >= clock);
    clock = t;
    con.execute("");
  }
  void key(uint16_t k, bool down) {
    gi::Queue q;
    q.push(gi::key_event(now + 10'000'000, 1, k, down));
    frame(q);
  }
  // Until it has ended, at most this many frames.
  void play_out(int most = 400) {
    for (int i = 0; i < most && deck.playing(); i++) frame();
  }
};

std::filesystem::path folder() {
  const auto d = std::filesystem::temp_directory_path() / "ge_controls_test";
  std::filesystem::remove_all(d);
  return d;
}

void record_a_run(Game& g) {
  g.con.execute("bind w +forward; sensitivity 7; controls_record run");
  g.frame();
  CHECK(g.deck.recording());
  g.key(kW, true);
  for (int i = 0; i < 49; i++) g.frame();
  g.key(kW, false);
  g.con.execute("controls_stop");
  g.frame();
  CHECK(!g.deck.recording());
}

}  // namespace

TEST(a_run_is_recorded_and_played_with_its_map_and_place) {
  Game g(folder());
  g.x = 100;
  record_a_run(g);
  const double ran = g.x;
  CHECK(ran > 140);
  g.map = "e1m1";
  g.con.execute("sensitivity 2; bind w +back");
  const auto report = g.dir / "report.json";
  g.con.clear_output();
  g.con.execute("controls_at 0.2 \"echo here\"; controls_play run fast quit report=" +
                report.string());
  g.frame();
  CHECK(g.deck.playing() && g.sensitivity == 7);
  CHECK(g.con.binds().get(ge::console::BindMode::game, "w") == "+forward");
  g.play_out();
  CHECK(g.loads == 1 && g.puts == 1 && g.map == "dm3" && g.quit);
  CHECK(std::abs(g.x - ran) < 0.01);
  CHECK(g.sensitivity == 2 && g.con.binds().get(ge::console::BindMode::game, "w") == "+back");
  std::ifstream in(report);
  std::stringstream text;
  text << in.rdbuf();
  CHECK(text.str().find("\"map\": \"dm3\", \"how\": \"played\"") != std::string::npos);
  bool said = false;
  for (const auto& line : g.con.output()) said |= line == "here";
  CHECK(said);
}

TEST(a_move_on_a_key_goes_from_where_the_player_stands) {
  Game g(folder());
  record_a_run(g);
  const double ran = g.x;
  g.x = 1000;
  g.key(kF5, true);  // the key it is bound to, still down
  g.con.execute("controls_play_here run fast");
  g.play_out();
  CHECK(g.loads == 0 && g.puts == 0);
  CHECK(std::abs(g.x - 1000 - ran) < 0.01);
  g.map.clear();
  g.con.execute("controls_play_here run");
  CHECK(!g.deck.playing());
}

TEST(escape_gives_the_controls_back_and_other_keys_do_not) {
  Game g(folder());
  record_a_run(g);
  g.con.execute("controls_play run");
  for (int i = 0; i < 10; i++) g.frame();
  g.key(kF5, true);
  CHECK(g.deck.playing() && !g.state.keys_held[kF5]);
  g.key(kEscape, true);
  CHECK(!g.deck.playing() && !g.state.keys_held[kW] && !g.in.held[kW]);
  CHECK(!g.state.keys_pressed[kEscape]);
}

TEST(nothing_plays_on_someone_elses_server) {
  Game g(folder());
  record_a_run(g);
  g.refuses = "Recorded controls can't be played on someone else's server.";
  g.con.execute("controls_play run");
  g.frame();
  CHECK(!g.deck.playing() && g.loads == 0);
  g.refuses.clear();
  g.con.execute("controls_play_here run");
  for (int i = 0; i < 3; i++) g.frame();
  CHECK(g.deck.playing());
  g.refuses = "Joined.";
  g.frame();
  CHECK(!g.deck.playing());
  gp::ControlsHost none;
  ge::console::Console con;
  gp::ControlsDeck deck(con, none);
  con.execute("controls_play " + (g.dir / "controls" / "run.controls").string());
  CHECK(!deck.playing());
}
