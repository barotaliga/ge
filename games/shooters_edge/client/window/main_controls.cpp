// THE PLAYER'S CONTROLS RECORDED AND PLAYED BACK in the window (docs/input.md § Your controls
// recorded; platform/controls_deck.hpp has the commands): what the deck asks of the game.
//
// - WHERE THE PLAYER IS. The window's own rules hold him (Quake, QuakeWorld's matches, Quake II:
//   `Listen`), or its own server does (Quake III Arena: host_local.hpp, NetModule::served_player).
//   On a server someone else runs only what the window draws from is known, his place without his
//   speed: enough to play the recording on the same map at home.
// - HOW A PLAY-BACK STARTS: the match as it was started (its rules, `rules`; a server's own words,
//   `host`), as if typed in the console; a single-player game from the save kept beside the
//   recording, monsters and all. It begins once the map is drawn and he has stood in it a moment.
// - THE SAME STEPS. The rules run in steps of their own under the frames; how far into one the
//   recording began is a fact of it (`step`), or each step would fall on other frames.
//
// WHAT DIFFERS. A deathmatch keeps no save: he starts with a fresh player's weapons, and the
// others on the map do what they like.
//
// ge:summary The window's answers to the controls deck: where the player is, a recording's match
// ge:keywords controls_host controls_play controls_record place_player reproduce-bug main-stages
// ge:keywords refuses-play recorded-controls
// ge:skill input shooter
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "input/controls_file.hpp"
#include "input/move_script.hpp"
#include "shooter/controls.hpp"
#include "shooter/hull.hpp"
#include "shooter/rules_world.hpp"
#include "shooters_edge/client/demos/demo_controls.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/client/window/main_internal.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace gi = ge::input;
namespace sv = shooters_edge::server;

constexpr std::string_view kByPicture = "picture";  // the `step` of a watched player's recording
constexpr int kIdleFrames = 120;   // with nothing loading: the map asked for will not come
constexpr int kSettleFrames = 20;  // drawn with the player in the map before a recording is played

bool on_own_server(const net::Remote& r) {
  return r.active && local_is(local_server(), r.server_name);
}

// The state of the window's own server's game; null when none runs or this window is not on it.
void* served_game(const net::Remote& r) {
  if (!on_own_server(r) || r.joined == nullptr || r.joined->served_player == nullptr)
    return nullptr;
  const ge::server::Server* s = local_server().run.server();
  return s != nullptr ? s->state : nullptr;
}

// Whether the window's own rules have him on their map.
bool on_own_rules(const MainEarly& e) {
  const Listen& l = e.listen;
  return !e.remote.active && !e.bench.active && l.server != nullptr && l.map != nullptr &&
         !on_lobby_screen(l);
}

gi::ControlsPlace place_of(const sv::PlayerPlace& p) {
  gi::ControlsPlace out;
  out.at = {p.origin.x, p.origin.y, p.origin.z};
  out.angles = {p.view.x, p.view.y, p.view.z};
  out.velocity = {p.velocity.x, p.velocity.y, p.velocity.z};
  return out;
}

std::string_view liquid_word(int contents) {
  switch (contents) {
    case sh::kContentsWater:
      return "water";
    case sh::kContentsSlime:
      return "slime";
    case sh::kContentsLava:
      return "lava";
    default:
      return "";
  }
}

sh::Vec3f vec(const std::array<double, 3>& v) {
  return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
}

// Whether `name` can be a map's: nothing the console or the file system would read more into.
bool map_name(std::string_view name) {
  return !name.empty() && name.find("..") == std::string_view::npos && name.front() != '/' &&
         std::ranges::all_of(name, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  std::string_view("_-+/.!#@").find(c) != std::string_view::npos;
         });
}

// The window's rules as the console set them, each at its last value; a password stays out.
std::string rules_line(const Listen& l) {
  const auto name_of = [](std::string_view line) { return line.substr(0, line.find(' ')); };
  std::string out;
  for (size_t i = 0; i < l.opt.console.size(); ++i) {
    const std::string& line = l.opt.console[i];
    const bool again =
        std::any_of(l.opt.console.begin() + static_cast<std::ptrdiff_t>(i) + 1, l.opt.console.end(),
                    [&](const std::string& later) { return name_of(later) == name_of(line); });
    if (again || gi::secret_setting(name_of(line)) || line.find_first_of("\n;") != line.npos)
      continue;
    out += (out.empty() ? "" : "; ") + line;
  }
  return out;
}

struct Host {
  MainEarly& e;
  MainRun* const& stages;
  std::string map = {};  // the map being loaded for a recording ("": none, it began in a menu)
  int before = 0;        // the maps entered, or the servers started, before it was asked for
  int stood = 0;         // frames he has stood in it, drawn
  int idle = 0;          // frames in which nothing loads and the map is not there
  bool served = false;
  gi::FitStep moves = {};  // the watched player's movement

  std::string game() const {
    return stages != nullptr && stages->adapter.game != nullptr
               ? std::string(stages->adapter.game->id)
               : std::string();
  }

  // Whether a player is being watched: in a demo of his choosing, on a TV stream or as a spectator.
  // The demo behind the title is nobody's choice: there his own keys are recorded.
  bool watching() const {
    if (stages == nullptr) return false;
    if (e.remote.active) return net::remote_watching(e.remote);
    return e.bench.active && e.bench.paced && !(stages->on_title && e.game_menu.open());
  }
  std::vector<gi::Watched> watched() const {
    if (!watching()) return {};
    return e.watched.take();
  }

  // What it takes to play the watched match's map oneself: its rules, in a match of the window's
  // own, each of its pictures one command as his were.
  void describe_watched(gi::ControlsStart& s) const {
    watched_facts(e.remote.active ? e.remote.demo : e.bench.demo, stages->args.game, s);
  }

  void describe(gi::ControlsStart& s) const {
    if (watching() && e.watched.any()) return describe_watched(s);
    const Listen& l = e.listen;
    s.set_fact("game", game());
    if (stages != nullptr && !stages->args.game.empty()) s.set_fact("folder", stages->args.game);
    if (e.remote.active) {
      s.set_fact("map", e.remote.demo.state.map);
      s.set_fact("host", on_own_server(e.remote) ? local_server().asked : "");
    } else if (l.map != nullptr && l.server != nullptr) {
      s.set_fact("map", l.map->name);
      s.set_fact("rules", rules_line(l));
      char step[32];
      std::snprintf(step, sizeof step, "%.6f ms", l.owed * 1e3);
      s.set_fact("step", step);
    }
  }

  std::vector<uint8_t> state() const {
    std::vector<uint8_t> out;
    std::string error;
    if (!on_own_rules(e) || !listen_save_problem(e.listen).empty() ||
        !listen_save(e.listen, out, error, 0))
      out.clear();  // a match, or a moment that is not saved: the map from its start
    return out;
  }

  std::string refuses() {
    if (idle > kIdleFrames) {
      idle = 0;
      return "The map " + map + " did not load, so it can't be played.";
    }
    if (e.remote.active && !on_own_server(e.remote))
      return "Recorded controls can't be played on someone else's server. Leave it first.";
    if (e.remote.rulesets != nullptr)
      if (const ge::console::Ruleset* r = e.remote.rulesets->current();
          r != nullptr && r->name != "default")
        return "The ruleset " + std::string(r->name) +
               " doesn't allow recorded controls. Type ruleset default first.";
    return "";
  }

  // The match he hosts has turned him to where the recording began, and his window hears of it a
  // picture or more later. Until then his own look is the old one, and steering by it would turn
  // him a second time.
  struct Turning {
    sh::Vec3f to, view, held;
  };
  mutable std::optional<Turning> turning{};

  // Where he looks in the match he hosts.
  sh::Vec3f look_in(const net::Remote& r) const {
    const sh::Vec3f shown = r.view + r.held_turn;
    if (!turning) return shown;
    constexpr float kHeard = 2;  // degrees
    const auto apart = [](float a, float b) { return std::abs(std::remainder(a - b, 360.0F)); };
    const Turning& t = *turning;
    const bool heard = apart(r.held_turn.y, t.held.y) > 0.01F ||
                       apart(r.held_turn.x, t.held.x) > 0.01F ||
                       (apart(shown.y, t.to.y) < kHeard && apart(shown.x, t.to.x) < kHeard);
    if (!heard) return t.to + (r.view - t.view);
    turning.reset();
    return shown;
  }

  std::optional<gi::ControlsPlace> place() const {
    const net::Remote& r = e.remote;
    if (r.active && r.demo.state.map.empty()) return std::nullopt;  // still joining
    if (sv::PlayerPlace p; void* const game = served_game(r)) {
      if (!r.joined->served_player(r, game, p) || p.dead) return std::nullopt;
      p.view = look_in(r);
      return place_of(p);
    }
    if (r.active) {
      if (stages == nullptr || !stages->late.place_seen.on) return std::nullopt;
      const PlaceSeen& seen = stages->late.place_seen;
      return place_of({seen.at, seen.angles, {}});
    }
    if (!on_own_rules(e)) return std::nullopt;
    const PlayerState me = player_state(e.listen);
    if (me.dead) return std::nullopt;
    return place_of({me.origin, e.listen.view, me.velocity});
  }

  // How he stands and how far the mouse turns him, for a movement script and the log. On someone
  // else's server nothing plays, so nothing is asked.
  std::optional<gi::ControlsSense> sense() const {
    if (stages == nullptr) return std::nullopt;
    const net::Remote& r = e.remote;
    sv::PlayerPlace p;
    if (void* const game = served_game(r)) {
      if (r.demo.state.map.empty() || !r.joined->served_player(r, game, p)) return std::nullopt;
      p.view = look_in(r);
    } else {
      if (!on_own_rules(e) || e.listen.server->world.entities.size() < 2) return std::nullopt;
      const PlayerState me = player_state(e.listen);
      const sh::WorldEntity& in = e.listen.server->world.entities[1];
      p = {.origin = me.origin, .view = e.listen.view, .velocity = me.velocity};
      p.eye = me.view_ofs.z;
      p.health = me.health;
      p.on_ground = me.on_ground;
      p.dead = me.dead;
      p.liquid = in.waterlevel > 0 ? in.watertype : 0;
    }
    gi::ControlsSense out;
    out.place = place_of(p);
    out.eye = p.eye;
    out.on_ground = p.on_ground;
    out.dead = p.dead;
    out.in = liquid_word(p.liquid);
    out.health = p.health;
    const sh::MouseDegrees turn = sh::mouse_degrees(e.controls);
    out.degrees_a_count = {turn.right, turn.down};
    return out;
  }

  bool load(const gi::ControlsStart& s, const std::vector<uint8_t>& save, std::string& why) {
    if (stages == nullptr) {
      why = "The game is still starting.";
      return false;
    }
    MainRun& r = *stages;
    if (const std::string_view of = s.fact("game"); of != game()) {
      why = "This was recorded in another game (" + std::string(of) +
            "). Start that game, then play it.";
      return false;
    }
    r.attract_at_start = r.menu_at_start = false;  // nothing of the title's over it
    map = s.fact("map");
    stood = idle = 0;
    served = false;
    if (map.empty()) return true;
    if (!map_name(map)) {
      why = "The recording names no map that can be loaded.";
      return false;
    }
    ge::console::Console& con = e.console;
    if (r.adapter.game->module_rules) {  // a match of the game's own server, started afresh
      const std::string_view host = s.fact("host");
      const std::string_view word = host.substr(0, host.find(' '));
      const bool named = word == "hostdedicated" || word == "hostspmap";
      std::string rules = named ? std::string(host.substr(word.size())) : std::string();
      if (rules.find_first_of("\n;") != std::string::npos) rules.clear();
      served = true;
      before = local_server().starts;
      local_stop(local_server());
      con.append((named ? std::string(word) : std::string("hostdedicated")) + " " + map + rules);
      return true;
    }
    before = e.listen.entries;
    if (e.remote.active) con.append("disconnect");
    con.append(std::string(s.fact("rules")));
    e.listen.opt.new_game = s.fact("rules").find("deathmatch 1") == std::string_view::npos;
    if (save.empty()) {
      con.append("map " + map);
    } else {
      r.late.load_bytes = save;
      r.late.load_ask = "the game as it was recorded";
    }
    return true;
  }

  bool ready() {
    if (map.empty()) return ++stood > kSettleFrames;
    if (stages == nullptr) return false;
    MainRun& r = *stages;
    bool in = r.world != nullptr;
    if (served) {
      in = in && local_server().starts > before && served_game(e.remote) != nullptr &&
           e.remote.demo.state.map == map && !busy(r.demo_load);
    } else {
      // A match with a lobby waits on its screen: he joins the warmup as F4 does.
      if (e.listen.entries > before && e.listen.room != nullptr && on_lobby_screen(e.listen))
        listen_lobby(e.listen, "togglewarmup");
      in = in && e.listen.entries > before && r.late.world_current && !e.listen.map_changed &&
           !busy(r.loader) && on_own_rules(e) && e.listen.map->name == map;
    }
    const bool coming = busy(r.loader) || busy(r.demo_load) || !e.next_map.empty() ||
                        !r.late.load_ask.empty() || !r.folder_ask.empty() || r.copy_in.running() ||
                        (served && local_server().run.running());
    idle = in || coming ? 0 : idle + 1;
    const bool stands = in && place();
    if (served && in && !stands && e.remote.joined->serve_past_opening != nullptr) {
      to_game();  // the level waits under no menu
      e.remote.joined->serve_past_opening(e.remote, served_game(e.remote));
    }
    stood = stands ? stood + 1 : 0;
    return stood > kSettleFrames;
  }

  // Commands played one a picture may hold a key for a part of one: counted for the play-back where
  // the game's own keys are not (taken back in main_frame.cpp).
  void lend_parts(bool by_picture) const {
    if (by_picture && !e.controls.held_parts && stages != nullptr)
      e.controls.held_parts = stages->late.parts_lent = true;
  }

  void put(const gi::ControlsStart& s) {
    if (stages != nullptr) stages->late.play_begins = true;
    if (!s.place) return;
    const sv::PlayerPlace p{vec(s.place->at), vec(s.place->angles), vec(s.place->velocity)};
    if (void* const game = served_game(e.remote)) {
      e.remote.by_picture = s.fact("step") == kByPicture;
      lend_parts(e.remote.by_picture);
      if (e.remote.joined->serve_player_at != nullptr)
        if (e.remote.joined->serve_player_at(e.remote, game, p))
          turning = Turning{p.view, e.remote.view, e.remote.held_turn};
      return;
    }
    Listen& l = e.listen;
    if (!on_own_rules(e) || l.rules == nullptr) return;
    const sv::GameModule* m = sv::rules_module(*l.rules);
    if (m == nullptr || m->place_player == nullptr || !m->place_player(*l.rules, 0, p)) {
      e.console.print("This game's rules can't put you where the recording began.");
      return;
    }
    l.view = p.view;
    l.by_picture = s.fact("step") == kByPicture;
    lend_parts(l.by_picture);
    l.owed = std::clamp(std::strtod(std::string(s.fact("step")).c_str(), nullptr) * 1e-3, 0.0, 0.1);
    l.taps = 0;
  }

  gi::WatchHands hands() {
    moves = e.watched.moves();  // over the map he is on, for a source that has no commands
    const WatchedRow* const row = e.watched.row();
    if (row == nullptr) return {};
    gi::WatchHands h = row->hands();
    if (const double own = e.watched.picture(); own > 0) h.picture = own;
    return h;
  }

  gi::FitBody moved(const gi::FitBody& body, const gi::FitKeys& keys, double seconds) const {
    return moves ? moves(body, keys, seconds) : body;
  }

  void to_game() const {
    e.con_view.set_open(false);
    if (!e.game_menu.open()) return;
    e.game_menu.hide();
    if (stages != nullptr && (e.listen.map != nullptr || e.remote.active)) stages->on_title = false;
  }

  std::filesystem::path folder() const {  // beside the screenshots
    return std::filesystem::path(e.gpu_debug.shot.folder()).parent_path();
  }
};

}  // namespace

ge::platform::ControlsHost controls_host(MainEarly& early, MainRun* const& stages) {
  const auto h = std::make_shared<Host>(Host{.e = early, .stages = stages, .turning = {}});
  return {.describe = [h](gi::ControlsStart& s) { h->describe(s); },
          .state = [h] { return h->state(); },
          .refuses_play = [h] { return h->refuses(); },
          .load = [h](const gi::ControlsStart& s, const std::vector<uint8_t>& save,
                      std::string& why) { return h->load(s, save, why); },
          .ready = [h] { return h->ready(); },
          .put = [h](const gi::ControlsStart& s) { h->put(s); },
          .place = [h] { return h->place(); },
          .sense = [h] { return h->sense(); },
          .watched = [h] { return h->watched(); },
          .hands = [h] { return h->hands(); },
          .moves = [h](const gi::FitBody& body, const gi::FitKeys& keys,
                       double seconds) { return h->moved(body, keys, seconds); },
          .to_game = [h] { h->to_game(); },
          .folder = [h] { return h->folder(); },
          .terminal = {}};
}

}  // namespace shooters_edge::client::detail::main_window
