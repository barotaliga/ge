// The controls deck in a game's frame (engine/platform/controls_deck.hpp): recorded, played with
// the map and from where the player stands, given back, and refused. No window is opened.
//
// ge:summary Tests: the controls deck records, plays, restores the settings, and refuses a server
// ge:keywords test controls_record controls_play controls_play_here controls_stop controls-deck
// ge:skill input platform testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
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
  std::string map = "dm3", refuses, config;
  double x = 0, sensitivity = 3;
  std::vector<gi::Watched> watched;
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
    h.ready = [this] {
      if (loading == 2) con.execute(config);  // a data folder opened meanwhile
      return --loading <= 0;
    };
    h.put = [this](const gi::ControlsStart& s) {
      puts++;
      x = s.place->at[0];
    };
    h.place = [this]() -> std::optional<gi::ControlsPlace> {
      if (map.empty()) return std::nullopt;
      return gi::ControlsPlace{{x, 0, 0}, {}, {}};
    };
    h.sense = [this]() -> std::optional<gi::ControlsSense> {
      if (map.empty()) return std::nullopt;
      gi::ControlsSense now_he;
      now_he.place.at[0] = x;
      now_he.on_ground = true;
      now_he.health = 100;
      return now_he;
    };
    h.watched = [this] { return watched; };
    h.hands = [] { return gi::WatchHands{.settings = {}, .degrees_a_count = {0.1, 0.1}}; };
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

TEST(a_movement_script_is_played_with_its_log_and_its_report) {
  Game g(folder());
  std::filesystem::create_directories(g.dir / "controls");
  const auto report = g.dir / "out.json";
  const auto play = [&](std::string_view script, const std::string& words) {
    std::ofstream(g.dir / "controls" / "walk.controls") << script;
    g.con.execute("controls_play walk fast log=0.1 report=" + report.string() + " " + words);
    for (int i = 0; i < 400 && (i == 0 || g.deck.playing()); i++) g.frame();
    std::ostringstream out;
    out << std::ifstream(report).rdbuf();
    return out.str();
  };
  const std::string head =
      "ge-moves 1\nmap: e1m3\nbind w +forward\nset sensitivity 5\nstart 40 0 0\n";
  std::string out = play(head + "hold w\nuntil x > 60\nrelease w\nrun sensitivity 9\n", "");
  CHECK_MSG(out.find("\"how\": \"played\"") != std::string::npos, out);
  CHECK(g.map == "e1m3" && g.x > 60 && g.x < 64);
  CHECK(g.sensitivity == 3);  // his own again, whatever the script set
  CHECK(!g.state.keys_held[kW]);

  out = play(head + "hold w\nuntil x > 900 for 1\n", "");
  CHECK_MSG(out.find("\"why\": \"line 7: until x > 900 for 1: not so after 1 seconds.") !=
                std::string::npos,
            out);
  CHECK(out.find("\"line\": 7") != std::string::npos);
  // The player's config read again while the map loads: his own after it, the script's during it.
  g.config = "sensitivity 6; bind w +back";
  out = play(head + "check x < 50\nhold w\nuntil x > 60\n", "");
  CHECK_MSG(out.find("\"how\": \"played\"") != std::string::npos, out);
  CHECK(g.sensitivity == 6);
  CHECK(g.con.binds().get(ge::console::BindMode::game, "w") == "+back");
  CHECK(!g.quit);
  // From where he stands: no map, no place.
  const int loads = g.loads;
  g.x = 500;
  std::ofstream(g.dir / "controls" / "walk.controls") << head + "hold w\nwait 200\n";
  g.con.execute("controls_play_here walk fast");
  for (int i = 0; i < 50; i++) g.frame();
  CHECK(g.loads == loads && g.x > 515 && g.x < 525);
  // The run recorded as it is played: what a film makes a movement of.
  play(head + "hold w\nuntil x > 140\n", "record=ran");
  std::ostringstream ran;
  ran << std::ifstream(g.dir / "controls" / "ran.controls").rdbuf();
  gi::ControlsFile made;
  std::string error;
  CHECK_MSG(gi::read_controls(ran.str(), made, error), error);
  CHECK(made.complete && made.start.place && made.start.place->at[0] == 40);
  const auto last = made.frames.empty() ? std::nullopt : made.frames.back().place;
  CHECK(last && last->at[0] > 138 && last->at[0] < 146);
  CHECK(!g.deck.recording());
  // A script with a mistake never starts.
  std::ofstream(g.dir / "controls" / "walk.controls") << "ge-moves 1\njump\n";
  g.con.execute("controls_play walk quit");
  g.frame();
  CHECK(!g.deck.playing());
  g.frame();
  CHECK(g.quit);
}

TEST(a_held_key_records_until_it_is_let_go) {
  Game g(folder());
  g.con.execute("bind w +forward; bind f5 +controls_record; bind f6 \"+controls_record hop\"");
  const auto hold = [&](const char* key) {
    g.con.key(key, true);
    g.con.execute("");
    g.frame();
    CHECK(g.deck.recording());
    for (int i = 0; i < 4; i++) g.key(kW, i % 2 == 0);
    g.con.key(key, false);
    g.con.execute("");
    g.frame();
    CHECK(!g.deck.recording());
  };
  hold("f5");
  hold("f6");
  hold("f6");
  // Down and up before a picture came: nothing.
  g.con.key("f5", true);
  g.con.key("f5", false);
  g.con.execute("");
  g.frame();
  CHECK(!g.deck.recording());
  std::vector<std::string> names;
  for (const auto& e : std::filesystem::directory_iterator(g.dir / "controls"))
    names.push_back(e.path().filename().string());
  std::ranges::sort(names);
  CHECK(names.size() == 3 && names[0].starts_with("dm3-"));
  CHECK(names[1] == "hop-2.controls" && names[2] == "hop.controls");
}

TEST(the_player_watched_in_a_demo_is_recorded_and_played) {
  Game g(folder());
  gi::Watched w;
  w.player = 2;
  w.name = "Fifi";
  w.place.at[0] = 300;
  g.watched = {w};
  g.con.execute("controls_record fifi");
  g.frame();
  CHECK(!g.deck.recording());  // no commands in it, and this game has no movement to try
  w.has_commands = true;
  g.watched = {w};
  g.con.execute("controls_record fifi");
  g.frame();
  CHECK(g.deck.recording());
  for (int i = 0; i < 40; i++) {
    w.t += 0.01;
    w.place.at[0] += 1;
    w.commands = {{.seconds = 0.01, .forward = 1, .also = {}}};
    g.watched = {w};
    g.key(kW, i % 2 == 0);  // the watcher's own hands are no part of it
  }
  w.player = 5;
  g.watched = {w};
  g.frame();
  CHECK(!g.deck.recording());
  g.watched.clear();
  g.con.execute("controls_play fifi fast");
  g.frame();
  g.play_out();
  CHECK_MSG(std::abs(g.x - 340) < 0.5, std::to_string(g.x));
  // From where he stands: only near its start, and on its map.
  g.x = 200;
  g.con.execute("controls_play_here fifi fast");
  g.frame();
  CHECK(!g.deck.playing());
  g.x = 310;
  g.con.execute("controls_play_here fifi fast");
  g.frame();
  CHECK(g.deck.playing());
  g.play_out();
  CHECK(g.x > 340);
  g.x = 310;
  g.map = "dm6";
  g.con.execute("controls_play_here fifi fast");
  g.frame();
  CHECK(!g.deck.playing());
}

TEST(a_followed_way_that_is_blocked_is_given_up) {
  Game g(folder());
  std::filesystem::create_directories(g.dir / "controls");
  std::ofstream way(g.dir / "controls" / "way.controls");
  way << "ge-controls 1\nmap: dm3\nplay: follow\nstart 300 0 0 look 0 0 move 300 0 0\n";
  for (int i = 1; i <= 8; i++)
    way << "wait 250\nplayer " << 300 + i * 75 << " 0 0 look 0 0 move 300 0 0\n";
  way << "end\n";
  way.close();
  const auto report = g.dir / "way.json";
  g.con.execute("controls_play way fast report=" + report.string());
  g.frame();
  g.play_out();
  std::ostringstream out;
  out << std::ifstream(report).rdbuf();
  CHECK_MSG(out.str().find("\"how\": \"given up\"") != std::string::npos, out.str());
  CHECK(out.str().find("\"followed\": true, \"lost\": true") != std::string::npos);
  g.con.execute("controls_play way fast exact report=" + report.string());
  g.frame();
  g.play_out();
  std::ostringstream again;
  again << std::ifstream(report).rdbuf();
  CHECK_MSG(again.str().find("\"how\": \"played\"") != std::string::npos, again.str());
}
