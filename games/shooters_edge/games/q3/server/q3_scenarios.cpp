// The recorded matches of Quake III Arena's rules (q3_scenarios.hpp): the stage the scripted
// players act on, the scenarios' list, the run that plays the server's part, and the hash. The
// hall is in q3_scenarios_hall.cpp, the plans in q3_scenarios_plans.cpp.
//
// ge:summary Quake III Arena's rules' recorded matches: the stage, the list, the run, the hash
// ge:keywords q3 q3-game scenarios wander recording fold
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

#include "shooters_edge/games/q3/server/q3_scenarios_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_scenarios;

// THE STAGE.

bool Q3Stage::alive(int n) const {
  const Q3Client& c = game->clients[n];
  return in(n) && c.sess.team != gc::kQ3TeamSpectator && c.ps.stats[gc::kQ3StatHealth] > 0;
}

void Q3Stage::join(int n, std::string_view name, std::string_view more, bool local) {
  const std::string from = local ? "localhost" : "10.0.0." + std::to_string(n + 1) + ":27960";
  info[n] = "\\name\\" + std::string(name) + "\\ip\\" + from + std::string(more);
  held[n] = {};
  held[n].weapon = gc::kQ3Machinegun;
  Q3HostAction ask = act(Q3HostAction::connect, n, info[n]);
  ask.flag = true;
  queue->push_back(std::move(ask));
  queue->push_back(act(Q3HostAction::begin, n));
}

void Q3Stage::retell(int n, std::string_view info_text) {
  info[n] = std::string(info_text);
  queue->push_back(act(Q3HostAction::user_info, n, info[n]));
}

void Q3Stage::leave(int n) { queue->push_back(act(Q3HostAction::disconnect, n)); }

void Q3Stage::type(int n, std::string_view line) {
  queue->push_back(act(Q3HostAction::typed, n, std::string(line)));
}

void Q3Stage::console(std::string_view line) {
  queue->push_back(act(Q3HostAction::console, 0, std::string(line)));
}

int Q3Stage::nearest_foe(int n) const {
  const bool sides = game->set.game_type >= gc::kQ3GameTeam;
  const int32_t mine = game->clients[n].sess.team;
  int best = -1;
  float nearest = 0;
  for (int i = 0; i < game->level.max_clients; ++i) {
    if (i == n || !alive(i) || (sides && game->clients[i].sess.team == mine)) continue;
    const float far = sh::length(at(i) - at(n));
    if (best >= 0 && far >= nearest) continue;
    best = i;
    nearest = far;
  }
  return best;
}

void Q3Stage::look_at(int n, sh::Vec3f point, float noise) {
  const gc::Q3PlayerState& ps = game->clients[n].ps;
  sh::Vec3f eye = at(n);
  eye.z += static_cast<float>(ps.view_height);
  sh::Vec3f angles = gc::q3_to_angles(point - eye);
  angles.x += rng.spread() * noise * 0.5f;
  angles.y += rng.spread() * noise;
  held[n].angles[0] = (gc::q3_angle_to_short(angles.x) - ps.delta_angles[0]) & 65535;
  held[n].angles[1] = (gc::q3_angle_to_short(angles.y) - ps.delta_angles[1]) & 65535;
}

namespace detail::q3_scenarios {

// A held command's buttons and moves cleared, its view and weapon kept.
void rest(gc::Q3Command& cmd) {
  cmd.buttons = 0;
  cmd.forward_move = cmd.right_move = cmd.up_move = 0;
}

}  // namespace detail::q3_scenarios

void Q3Stage::wander(int n) {
  gc::Q3Command& cmd = held[n];
  cmd.up_move = 0;
  if ((frame + n * 7) % 20 != 0) return;
  constexpr int8_t kPush[] = {127, 127, 0, -127};
  cmd.forward_move = kPush[rng.next() % 4];
  cmd.right_move = kPush[1 + rng.next() % 3];
  const int32_t leap = rng.next() % 12;
  cmd.up_move = leap == 0 ? int8_t{127} : leap == 1 ? int8_t{-127} : int8_t{0};
  cmd.angles[0] = gc::q3_angle_to_short(rng.spread() * 30);
  cmd.angles[1] = rng.next() * 2;
  const int32_t press = rng.next() % 20;
  cmd.buttons = press < 6    ? gc::kQ3ButtonAttack
                : press == 6 ? gc::kQ3ButtonGesture
                : press == 7 ? gc::kQ3ButtonUseHoldable
                : press == 8 ? gc::kQ3ButtonWalking
                             : 0;
  if (rng.next() % 4 == 0) cmd.weapon = static_cast<uint8_t>(1 + rng.next() % 9);
}

void Q3Stage::fight(int n) {
  const Q3Client& c = game->clients[n];
  gc::Q3Command& cmd = held[n];
  if (c.sess.team == gc::kQ3TeamSpectator) return wander(n);
  rest(cmd);
  if (c.ps.stats[gc::kQ3StatHealth] <= 0 || game->level.intermission_time) {
    // The dead press to come back; between maps a press says ready.
    if (frame & 1) cmd.buttons = gc::kQ3ButtonAttack;
    return;
  }
  if ((frame + n * 37) % 120 == 0) cmd.weapon = static_cast<uint8_t>(1 + rng.next() % 9);
  const int foe = nearest_foe(n);
  if (foe < 0) return wander(n);
  look_at(n, at(foe), 5);
  const float far = sh::length(at(foe) - at(n));
  cmd.forward_move = far > 220 ? 127 : far < 120 ? -127 : 0;
  cmd.right_move = ((frame / 30 + n) & 1) ? 127 : -127;
  if (rng.next() % 24 == 0) cmd.up_move = 127;
  if (rng.next() % 5) cmd.buttons |= gc::kQ3ButtonAttack;
}

void Q3Stage::walk_to(int n, sh::Vec3f point) {
  gc::Q3Command& cmd = held[n];
  rest(cmd);
  const sh::Vec3f way = point - at(n);
  const double push = way.x * way.x + way.y * way.y < 64 ? 0.0 : 127.0;  // there: he stands
  const int foe = nearest_foe(n);
  if (foe < 0) {
    look_at(n, point, 0);
    cmd.forward_move = static_cast<int8_t>(push);
    return;
  }
  // Looking at the foe, the push is split between forward and sideways by the angle between
  // the two headings.
  look_at(n, at(foe), 5);
  const float turn = gc::q3_yaw_of(way) - gc::q3_yaw_of(at(foe) - at(n));
  const double radians = static_cast<double>(turn) * 3.14159265358979323846 / 180.0;
  cmd.forward_move = static_cast<int8_t>(push * ge::core::libm::cos(radians));
  cmd.right_move = static_cast<int8_t>(-push * ge::core::libm::sin(radians));
  if (rng.next() % 3) cmd.buttons |= gc::kQ3ButtonAttack;
}

const std::vector<Q3Scenario>& q3_scenarios() {
  static const std::vector<Q3Scenario> all = {
      {"free-for-all", with([](Q3Settings& s) { s.frag_limit = 0; }), 11, 1500, plan_free_for_all},
      {"limit", with([](Q3Settings& s) {
         s.frag_limit = 3;
         s.force_respawn = 2;
         s.quad_factor = 4;
         s.weapon_respawn = 2;
         s.dm_flags = kQ3DfNoFalling;
         s.pmove_fixed = true;
         s.cheats = false;
       }),
       23, 1700, plan_limit},
      {"duel", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameTournament;
         s.frag_limit = 2;
         s.do_warmup = true;
         s.warmup = 4;
       }),
       37, 2200, plan_duel},
      {"teams", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameTeam;
         s.friendly_fire = true;
         s.time_limit = 1;
         s.frag_limit = 0;
         s.team_force_balance = 1;
         s.smooth_clients = false;
       }),
       41, 1500, plan_teams},
      {"flags", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameCaptureTheFlag;
         s.capture_limit = 3;
         s.team_auto_join = true;
         s.speed = 400;
         s.gravity = 600;
         s.knockback = 1500;
         s.do_warmup = true;
         s.warmup = 3;
       }),
       53, 2400, plan_flags},
      {"words", with([](Q3Settings& s) {
         s.frag_limit = 0;
         s.password = "sesame";
         s.max_game_clients = 3;
         s.inactivity = 6;
         s.motd = "mind the lava";
       }),
       67, 1500, plan_words},
      {"tricks", with([](Q3Settings& s) {
         s.frag_limit = 0;
         s.dedicated = true;
         s.synchronous_clients = true;
         s.blood = false;
         s.force_respawn = 3;
         s.next_map = "hall";
       }),
       79, 1700, plan_tricks},
  };
  return all;
}

// THE RUN.

Q3ScenarioRun::Q3ScenarioRun(const Q3Scenario& scenario, const Q3Collide& map)
    : scenario_(scenario), map_(map), game_(std::make_unique<Q3Game>()) {
  game_->set = scenario.set;
  stage_.game = game_.get();
  stage_.queue = &queue_;
  stage_.rng.seed = static_cast<int32_t>(scenario.seed * 2654435761u);
  queue_.push_back(start_at(0, scenario.seed, false));
}

// A step's commands and its frame, after whatever the plan asks for.
void Q3ScenarioRun::plan_frame() {
  ++stage_.frame;
  stage_.time += 50;
  scenario_.plan(stage_);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    // One to three commands a frame, by the player's number.
    const int commands = 1 + n % 3;
    for (int i = 1; i <= commands; ++i) {
      gc::Q3Command cmd = stage_.held[n];
      cmd.server_time = stage_.time - 50 + 50 * i / commands;
      Q3HostAction move = act(Q3HostAction::command, n);
      move.cmd = cmd;
      queue_.push_back(std::move(move));
    }
  }
  queue_.push_back(frame_at(stage_.time));
}

// Whether the match is in a state to be done `a`: nothing is asked of a client that is not there.
bool Q3ScenarioRun::wanted(const Q3HostAction& a) const {
  const Q3Connected state = game_->clients[a.client].pers.connected;
  switch (a.kind) {
    case Q3HostAction::begin:
    case Q3HostAction::disconnect:
      return state != Q3Connected::no;
    case Q3HostAction::user_info:
    case Q3HostAction::command:
    case Q3HostAction::typed:
      return state == Q3Connected::yes;
    case Q3HostAction::connect:
      return state == Q3Connected::no || !a.flag;
    default:
      return true;
  }
}

void Q3ScenarioRun::apply(const Q3HostAction& a) {
  Q3Game& g = *game_;
  switch (a.kind) {
    case Q3HostAction::start:
      q3_game_start(g, q3_scenario_entities(), map_, a.time, a.seed, a.flag);
      break;
    case Q3HostAction::end:
      q3_game_end(g);
      break;
    case Q3HostAction::connect:
      g.user_info[a.client] = a.text;
      refusal_ = q3_client_connect(g, a.client, a.flag, false);
      break;
    case Q3HostAction::begin:
      q3_client_begin(g, a.client);
      break;
    case Q3HostAction::user_info:
      g.user_info[a.client] = a.text;
      q3_client_userinfo_changed(g, a.client);
      break;
    case Q3HostAction::command:
      q3_client_command_arrived(g, a.client, a.cmd);
      break;
    case Q3HostAction::typed: {
      const std::vector<std::string_view> words = ge::gen3::split_words(a.text);
      q3_client_typed(g, a.client, words);
      break;
    }
    case Q3HostAction::console: {
      const std::vector<std::string_view> words = ge::gen3::split_words(a.text);
      q3_console_typed(g, words);
      break;
    }
    case Q3HostAction::frame:
      q3_game_frame(g, a.time);
      break;
    case Q3HostAction::disconnect:
      q3_client_disconnect(g, a.client);
      break;
  }
}

// The server's part of a restart (`restart`) or of the next map: the match ended and started
// again, three frames run, everyone who was there connected and begun again, a frame more.
void Q3ScenarioRun::queue_restart(bool restart) {
  std::deque<Q3HostAction> todo;
  ++starts_;
  int32_t time = stage_.time;
  Q3HostAction stop = act(Q3HostAction::end);
  stop.flag = restart;
  todo.push_back(std::move(stop));
  todo.push_back(start_at(time, scenario_.seed + starts_, restart));
  for (int i = 0; i < 3; ++i, time += 100) todo.push_back(frame_at(time));
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (game_->clients[n].pers.connected == Q3Connected::no) continue;
    todo.push_back(act(Q3HostAction::connect, n, game_->user_info[n]));
    todo.push_back(act(Q3HostAction::begin, n));
  }
  todo.push_back(frame_at(time));
  stage_.time = time;
  // Whatever was still to come of the frame the request fell in is dropped: its clients are
  // connecting anew.
  queue_ = std::move(todo);
}

// What the rules asked of the server's console since the last look.
void Q3ScenarioRun::react() {
  const std::vector<std::string>& lines = game_->console;
  while (console_seen_ < lines.size()) {
    const std::vector<std::string_view> words = ge::gen3::split_words(lines[console_seen_++]);
    if (words.empty()) continue;
    if (words[0] == "map_restart") return queue_restart(true);
    if (words[0] == "vstr" && words.size() > 1 && words[1] == "nextmap")
      return queue_restart(false);
    if (words[0] == "clientkick" && words.size() > 1) {
      const int32_t n = ge::gen3::read_int(words[1]);
      if (n >= 0 && n < gc::kQ3MaxClients) queue_.push_front(act(Q3HostAction::disconnect, n));
    }
  }
}

bool Q3ScenarioRun::next(Q3HostAction& done) {
  for (;;) {
    if (!game_->fault.empty()) return false;
    if (queue_.empty()) {
      if (stage_.frame >= scenario_.frames) return false;
      plan_frame();
    }
    done = std::move(queue_.front());
    queue_.pop_front();
    if (!wanted(done)) continue;
    apply(done);
    react();
    return true;
  }
}

// THE HASH.

namespace {

uint64_t fold(uint64_t hash, const void* data, size_t size) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001b3ull;
  return hash;
}
uint64_t fold(uint64_t hash, std::string_view text) {
  const uint32_t size = static_cast<uint32_t>(text.size());
  return fold(fold(hash, &size, sizeof size), text.data(), text.size());
}
uint64_t fold(uint64_t hash, int32_t word) { return fold(hash, &word, sizeof word); }
uint64_t fold(uint64_t hash, sh::Vec3f v) {
  const float parts[3] = {v.x, v.y, v.z};
  return fold(hash, parts, sizeof parts);
}

}  // namespace

uint64_t q3_game_fold(uint64_t hash, const Q3Game& g, Q3Seen& seen) {
  hash = fold(hash, g.level.entity_count);
  for (int32_t n = 0; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    hash = fold(hash, static_cast<int32_t>(e.in_use));
    if (!e.in_use) continue;
    hash = fold(hash, &e.s, sizeof e.s);
    const Q3Shared& r = e.r;
    for (const int32_t word : {static_cast<int32_t>(r.linked), r.sv_flags, r.single_client,
                               static_cast<int32_t>(r.brush_model), r.contents, r.owner})
      hash = fold(hash, word);
    for (const sh::Vec3f v : {r.mins, r.maxs, r.absmin, r.absmax, r.origin, r.angles})
      hash = fold(hash, v);
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    hash = fold(hash, &g.clients[n].ps, sizeof g.clients[n].ps);
  for (const std::string& text : g.config) hash = fold(hash, text);
  for (; seen.out < g.out.size(); ++seen.out)
    hash = fold(fold(hash, g.out[seen.out].client), g.out[seen.out].text);
  for (; seen.console < g.console.size(); ++seen.console)
    hash = fold(hash, g.console[seen.console]);
  for (; seen.drops < g.drops.size(); ++seen.drops)
    hash = fold(fold(hash, g.drops[seen.drops].client), g.drops[seen.drops].text);
  for (; seen.portals < g.portals.size(); ++seen.portals)
    hash = fold(fold(hash, g.portals[seen.portals].entity),
                static_cast<int32_t>(g.portals[seen.portals].open));
  hash = fold(hash, std::string_view(g.log).substr(seen.log));
  seen.log = g.log.size();
  return hash;
}

std::vector<std::string> q3_game_recording(const Q3Collide& map, int every,
                                           std::vector<Q3Played>* played) {
  std::vector<std::string> lines;
  for (const Q3Scenario& scenario : q3_scenarios()) {
    Q3ScenarioRun run(scenario, map);
    Q3Played how;
    Q3Seen seen;
    uint64_t hash = 0xcbf29ce484222325ull;
    int frames = 0;
    const auto line = [&] {
      const Q3Game& g = run.game();
      char buf[256];
      std::snprintf(buf, sizeof buf, "%s %04x %016llx %x %x %x %x %x", scenario.name,
                    static_cast<unsigned>(frames), static_cast<unsigned long long>(hash),
                    static_cast<unsigned>(g.level.time),
                    static_cast<unsigned>(g.level.entity_count),
                    static_cast<unsigned>(g.level.playing_clients),
                    static_cast<unsigned>(g.out.size()), static_cast<unsigned>(g.log.size()));
      lines.emplace_back(buf);
    };
    Q3HostAction done;
    bool lined = false;
    while (run.next(done)) {
      hash = q3_game_fold(hash, run.game(), seen);
      lined = false;
      if (done.kind == Q3HostAction::start) ++(done.flag ? how.restarts : how.starts);
      if (done.kind != Q3HostAction::frame) continue;
      if (++frames % every == 0) {
        line();
        lined = true;
      }
    }
    if (!lined) line();
    const Q3Game& g = run.game();
    if (!g.fault.empty()) lines.push_back(std::string(scenario.name) + " fault");
    if (!played) continue;
    how.log = g.log;
    how.fault = g.fault;
    how.drops = static_cast<int>(g.drops.size());
    how.red = g.level.team_scores[gc::kQ3TeamRed];
    how.blue = g.level.team_scores[gc::kQ3TeamBlue];
    played->push_back(std::move(how));
  }
  return lines;
}

}  // namespace shooters_edge::server
