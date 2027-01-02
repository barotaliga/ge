// The window joined to a server of Quake III Arena (q3_remote.hpp).
//
// ge:summary Quake III Arena's join from the window: start, the step and the hands' move
// ge:keywords q3 remote join step hands move growing-recording stage dropped
// ge:skill net shooter
#include "shooters_edge/games/q3/net/q3_remote.hpp"

#include "gen3/text.hpp"
#include "replay/watched_wire.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_loading.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_server_sheet.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::net {

extern const NetModule q3_net_module;

namespace {

namespace gc = ge::classic;

constexpr float kFullKey = kQ3WholeKey;  // a movement key held, running: the hands' units
constexpr int kNoFootsteps = 32;         // the server's flag that silences steps
constexpr int kImpulseNext = 10, kImpulseBefore = 12;  // the shared command's weapon steps
constexpr int32_t kNumberedButtons = (1 << 15) - 1;    // `+button0` .. `+button14`

// A walk asks for at most half the run, whatever the keys add up to.
int8_t key_axis(int units, bool walking) {
  const float share = std::clamp(float(units) / kFullKey, -1.0f, 1.0f);
  const int cap = walking ? 64 : 127;
  return int8_t(std::clamp(int(std::lround(share * 127)), -cap, cap));
}

// The hands' command as the game's: for the server time the newest snapshot has reached by now.
Q3Command hands_move(const Remote& r, const Q3Remote& q, int32_t now_ms) {
  const Q3ClientEnd& end = q.join->end;
  const Q3Snapshot& snap = end.stream.newest;
  Q3Command move = {};
  // Never earlier than the last: a snapshot that came late must not turn the clock back.
  move.server_time = std::max(snap.server_time + (now_ms - q.snapshot_ms), q.move_time + 1);
  // Recorded commands played back keep their own lengths, whenever the snapshots come.
  if (r.by_picture && q.move_time > 0) move.server_time = q.move_time + std::max(q.move_long_ms, 1);
  move.angles[0] = gc::q3_angle_to_short(r.view.x) & 65535;
  move.angles[1] = gc::q3_angle_to_short(r.view.y) & 65535;
  move.angles[2] = gc::q3_angle_to_short(r.view.z) & 65535;
  move.forward_move = key_axis(r.hands.forward, r.walking);
  move.right_move = key_axis(r.hands.side, r.walking);
  move.up_move = key_axis(r.hands.up, r.walking);
  const int buttons = r.hands.buttons | r.taps;
  if (buttons & sh::kButtonJump) move.up_move = 127;
  if (buttons & sh::kButtonAttack) move.buttons |= gc::kQ3ButtonAttack;
  if (buttons & sh::kButtonUse) move.buttons |= gc::kQ3ButtonUseHoldable;
  move.buttons |= ge::classic::take_gen3_buttons() & kNumberedButtons;
  // Anything held is "any key" to the rules: it brings a dead player back and ends a wait. Keys a
  // console, a menu or a chat line has are not held; the talk button says one is up.
  const bool any =
      move.buttons != 0 || move.forward_move != 0 || move.right_move != 0 || move.up_move != 0;
  if (r.keys_caught)
    move.buttons |= gc::kQ3ButtonTalk;
  else if (any)
    move.buttons |= gc::kQ3ButtonAny;
  // Walking keeps the figure's steps quiet and its legs at a walk even while it speeds up.
  if (r.walking) move.buttons |= gc::kQ3ButtonWalking;
  move.weapon = uint8_t(q.hand.wanted > 0 ? q.hand.wanted : snap.player.weapon);
  return move;
}

}  // namespace

Q3Remote& q3_remote(Remote& r) { return *static_cast<Q3Remote*>(remote_state(r, q3_net_module)); }

const Q3Remote& q3_remote(const Remote& r) { return q3_remote(const_cast<Remote&>(r)); }

std::string q3_user_info(const JoinConfig& cfg) {
  std::string info;
  const std::string figure = cfg.model.empty() ? std::string("sarge") : cfg.model;
  ge::gen3::packet_info_set(info, "name", cfg.name);
  ge::gen3::packet_info_set(info, "rate", std::to_string(std::max(cfg.rate, 1000)));
  ge::gen3::packet_info_set(info, "snaps", "40");
  ge::gen3::packet_info_set(info, ge::replay::kAskCommands, "1");  // for controls_record
  ge::gen3::packet_info_set(info, "model", figure);
  ge::gen3::packet_info_set(info, "headmodel", figure);
  ge::gen3::packet_info_set(info, "team_model", "james");
  ge::gen3::packet_info_set(info, "team_headmodel", "*james");
  ge::gen3::packet_info_set(info, "handicap", "100");
  ge::gen3::packet_info_set(info, "color1", "4");
  ge::gen3::packet_info_set(info, "color2", "5");
  ge::gen3::packet_info_set(info, "cg_predictItems", "1");
  ge::gen3::packet_info_set(info, "teamtask", "0");
  ge::gen3::packet_info_set(info, "sex", "male");
  if (!cfg.team.empty()) ge::gen3::packet_info_set(info, "team", cfg.team);
  if (cfg.spectator) ge::gen3::packet_info_set(info, "team", "spectator");
  if (!cfg.password.empty()) ge::gen3::packet_info_set(info, "password", cfg.password);
  return info;
}

std::string q3_report_line(std::string_view report, std::string_view map,
                           const std::function<std::string(int client)>& name_of) {
  // A word put in quotes on a console line: no quote and no line break of its own in it.
  const auto quoted = [](std::string_view text) {
    std::string out = " \"";
    for (const char c : ge::gen3::clean_text(text))
      if (c != '"' && c != ';') out += c;
    return out + '"';
  };
  const std::vector<std::string_view> words = ge::gen3::split_words(report);
  std::string line = "menu_own";
  for (const std::string_view w : words) line += " " + std::string(w);
  line += quoted(map);
  const int32_t listed = words.size() > 1 ? ge::gen3::read_int(words[1]) : 0;
  for (int32_t k = 0; k < listed && 9 + 3 * size_t(k) < words.size(); k++)
    line += quoted(name_of(ge::gen3::read_int(words[9 + 3 * size_t(k)])));
  return line;
}

void q3_remote_world(Remote& r, const ge::bsp::Map* level) {
  Q3Remote& q = q3_remote(r);
  q.tracer.reset();
  q.solids.reset();
  Q3Predict fresh;  // what the server told of the level stays
  fresh.fixed_msec = q.predict.fixed_msec;
  fresh.no_footsteps = q.predict.no_footsteps;
  fresh.game_type = q.predict.game_type;
  fresh.worn = q.predict.worn;
  fresh.worn_items = q.predict.worn_items;
  fresh.feel = q.predict.feel;
  fresh.collision = q.predict.collision;
  fresh.body = q.predict.body;
  q.predict = fresh;
  if (level == nullptr || level->models.empty()) return;
  const ge::shooter::CollisionSet* worn = q.predict.collision;
  q.tracer = std::make_shared<ge::bsp::BrushTracer>(
      *level, worn != nullptr ? worn->trace_rules : ge::bsp::TraceRules::q3);
  q.solids = std::make_shared<Q3SolidWorld>();
  q.solids->map = server::q3_brush_collide(*q.tracer);
  q.predict.solids = q.solids.get();
  q.predict.world = q.solids->world();
}

int q3_people_in(const Q3ClientEnd& end) {
  int people = 0;
  for (int k = 0; k < gc::kQ3MaxClients; k++) {
    const std::string& info = end.stream.game.strings[size_t(client::kQ3CsPlayers) + size_t(k)];
    if (!info.empty() && ge::gen3::packet_info_value(info, "skill").empty()) people++;
  }
  return people;
}

namespace {

// How often a fading game speed is told to the window's own server, in seconds of the wall clock.
constexpr double kFadeTellS = 0.05;

// A spectator just joined asks for the next player, and sees through his eyes from then on.
void follow_first(Remote& r, Q3Remote& q) {
  Q3ClientEnd& end = q.join->end;
  if (!r.first_follow.on || end.snapshots == 0) return;
  int players = 0;
  for (int k = 0; k < gc::kQ3MaxClients; k++) {
    const std::string& info = end.stream.game.strings[size_t(client::kQ3CsPlayers) + size_t(k)];
    if (!info.empty() &&
        ge::gen3::packet_info_value(info, "t") != std::to_string(gc::kQ3TeamSpectator))
      players++;
  }
  const auto& me = q3_player_of(end.stream);
  const bool follows = (me.move_flags & gc::kQ3MfFollow) != 0;
  if (!follows && me.move_type != gc::kQ3MoveSpectator) return;  // not let in to watch yet
  if (follow_due(r, !follows, players)) ge::gen3::client_command(end, "follownext");
}

// cg_timescaleFadeSpeed: while set, the game speed of the server this window runs fades toward
// cg_timescaleFadeEnd, told to it a few times a second and once more on arriving. Only the
// window's own server: another's speed is not the player's to change.
void fade_timescale(Remote& r, Q3Remote& q, double wall_s, double now_s) {
  if (!r.own_server || !r.setting || r.ignore.con == nullptr) return;
  const float speed = std::strtof(r.setting("cg_timescaleFadeSpeed").c_str(), nullptr);
  const std::string end_text = r.setting("cg_timescaleFadeEnd");
  const float end = end_text.empty() ? 1.0f : std::strtof(end_text.c_str(), nullptr);
  if (speed == 0 || q.timescale == end) return;
  q.timescale = q3_timescale_fade(q.timescale, end, speed, wall_s * q.timescale);
  if (q.timescale != end && q.timescale_told_s >= 0 && now_s - q.timescale_told_s < kFadeTellS)
    return;
  q.timescale_told_s = now_s;
  char line[48];
  std::snprintf(line, sizeof line, "hostline timescale %g", double(q.timescale));
  r.ignore.con->execute(line);
}

}  // namespace

float q3_timescale_fade(float now, float end, float speed, double game_s) {
  const float by = std::fabs(speed) * float(game_s);
  if (now < end) return std::min(now + by, end);
  return std::max(now - by, end);
}

namespace {

// Whose physics the server's players move by (its `sv_physics`, told in the system info as the
// level starts and whenever it changes): the run ahead's too, its map traced by that set's rules.
void follow_physics(Q3Remote& q, const std::string& system) {
  std::string told = ge::gen3::packet_info_value(system, "sv_physics");
  if (told == q.physics) return;
  q.physics = std::move(told);
  const auto* worn = shooters_edge::profiles::q3_physics_as(q.physics);
  q.predict.feel = worn != nullptr ? worn->feel : ge::classic::Q3Feel{};
  q.predict.collision =
      worn != nullptr ? ge::shooter::collision_by_number(worn->collision) : nullptr;
  if (q.tracer != nullptr)
    q.tracer->set_rules(q.predict.collision != nullptr ? q.predict.collision->trace_rules
                                                       : ge::bsp::TraceRules::q3);
}

// WHAT THE GAME HANDS THE SHARED JOIN (net/gen3_remote.hpp).
struct Q3RemoteGame : Gen3RemoteGame<Q3EndGame, Q3Remote> {
  static constexpr const ge::gen3::PackGame& kPacks = kQ3PackGame;
  static constexpr bool kEntersLoaded = true;

  static Q3Remote& state(Remote& r) { return q3_remote(r); }

  static std::string user_info(Remote& r, const JoinConfig& cfg) {
    std::string info = q3_user_info(cfg);
    // The game's own settings of the player, where the window holds them.
    if (r.setting)
      for (const char* key : {"snaps", "handicap", "color1", "color2", "cl_anonymous"})
        if (const std::string value = r.setting(key); !value.empty())
          ge::gen3::packet_info_set(info, key, value);
    return info;
  }

  static void tell_info(Remote& r, const Tell& tell) {
    const std::string figure = r.setting("model");
    tell("model", figure);
    // A head of its own, else the figure's.
    const std::string head = r.setting("headmodel");
    tell("headmodel", head.empty() ? figure : head);
    tell("password", r.setting("password"));
    for (const char* key : {"snaps", "handicap", "color1", "color2", "cl_anonymous", "team_model",
                            "team_headmodel", "cg_predictItems", "teamtask", "sex"})
      tell(key, r.setting(key));
    // The team overlay wants the mates' places and health sent; without it they need not be.
    const std::string overlay = std::atoi(r.setting("cg_drawteamoverlay").c_str()) > 0 ? "1" : "0";
    tell("teamoverlay", overlay);
    if (r.told && r.setting("teamoverlay") != overlay) r.told("teamoverlay", overlay);
  }

  static void read_begin(client::Demo& d) { client::q3_play_begin(d); }
  static client::DemoRead read(client::Demo& d, std::string& error) {
    return client::next_q3(d, error);
  }

  static sh::Vec3f turn(const gc::Q3PlayerState& me) {
    return {gc::q3_short_to_angle(me.delta_angles[0]), gc::q3_short_to_angle(me.delta_angles[1]),
            gc::q3_short_to_angle(me.delta_angles[2])};
  }

  static Q3Command move(Remote& r, Q3Remote& q, int32_t now_ms) { return hands_move(r, q, now_ms); }

  static bool view_ms(const client::DemoModuleView* view, double& ms) {
    const auto* own = dynamic_cast<const client::Q3DemoView*>(view);
    if (own != nullptr) ms = own->scene.time_ms;
    return own != nullptr;
  }
  static void between(const client::DemoModuleView& was, const client::DemoModuleView& is, float t,
                      std::shared_ptr<client::DemoModuleView>& out) {
    client::q3_view_between(was, is, t, out);
  }

  // A weapon key is the weapon the next moves ask for; 10 and 12 are the next and the one
  // before, as in the series' other games.
  static void weapon_key(Remote&, Q3Remote& q, int key) {
    const gc::Q3PlayerState me = q3_player_of(q.join->end.stream);
    if (key == kImpulseNext || key == kImpulseBefore)
      gc::q3_hand_step(q.hand, me, key == kImpulseNext ? 1 : -1);
    else if (key < kImpulseNext)
      gc::q3_hand_pick(q.hand, me, key);
  }

  // What the snapshot says happened to the player: a new life, a weapon picked up, an empty
  // click.
  static void snapshot(Remote& r, Q3Remote& q) {
    gc::q3_hand_look(q.hand, q3_player_of(q.join->end.stream),
                     !r.setting || r.setting("cg_autoswitch") != "0");
  }

  static void playing(Remote& r, Q3Remote& q, double wall_s) {
    fade_timescale(r, q, wall_s, double(r.now_us) * 1e-6);
    follow_first(r, q);
  }

  static int people(const Q3ClientEnd& end) { return q3_people_in(end); }

  // A new level: the old one's brushes are the window's to drop, and the server's step and
  // footsteps are told again.
  static void level(Remote& r, Q3Remote& q) {
    const auto& strings = q.join->end.stream.game.strings;
    const std::string& server_info = strings[size_t(kQ3CsServerInfo)];
    const std::string& system = strings[size_t(kQ3CsSystemInfo)];
    const auto number = [](const std::string& info, const char* key) {
      return std::atoi(ge::gen3::packet_info_value(info, key).c_str());
    };
    // What the loading picture says of the level: the server's, unless it is the window's own.
    client::q3_loading_told() = {
        .map = q.loading,
        .greeting = client::greeting_of(server_info, strings[size_t(server::kQ3CsMessage)],
                                        r.server_name, strings[size_t(server::kQ3CsMotd)]),
        .server_info = server_info,
        .system_info = system,
        .local = r.own_server};
    q.tracer.reset();
    q.solids.reset();
    q.predict = Q3Predict{};
    q.synchronous = number(system, "g_synchronousClients") != 0;
    if (number(system, "pmove_fixed") != 0) q.predict.fixed_msec = number(system, "pmove_msec");
    q.physics.clear();  // the run ahead was made anew: `follow_physics` reads it again
    q.predict.body = ge::shooter::body_boxes(ge::gen3::packet_info_value(system, "sv_body"));
    if (const auto* wear =
            shooters_edge::server::q3_wear(ge::gen3::packet_info_value(system, "sv_wear"))) {
      q.predict.worn = &wear->clock;
      q.predict.worn_items = wear->items;
    }
    q.predict.no_footsteps = (number(server_info, "dmflags") & kNoFootsteps) != 0;
    q.predict.game_type = number(server_info, "g_gametype");
  }

  static void told(Remote&, Q3Remote& q) {
    follow_physics(q, q.join->end.stream.game.strings[size_t(kQ3CsSystemInfo)]);
  }

  // The single-player report the server sent this machine's player: shown by the window's console.
  static void stuffed(Remote& r, Q3Remote&, const std::string& line) {
    const client::DemoState& st = r.demo.state;
    if (line.starts_with("postgame "))
      r.own_run.push_back(q3_report_line(line, st.map, [&st](int client) {
        return client >= 0 && size_t(client) < st.names.size() ? st.names[size_t(client)]
                                                               : std::string();
      }));
  }

  // SERVER INFO reads the server's own info (q3_server_sheet.hpp), never asks it in words.
  static void started(Remote& r, Q3Remote&) {
    r.sheet.info = [&r] { return q3_remote_server_info(r); };
    r.sheet.from_info = &q3_sheet_from_info;
  }
  static void stopped(Remote& r, Q3Remote&) {
    r.sheet.info = nullptr;
    r.sheet.from_info = nullptr;
  }

  // The player run ahead of the server, every window frame.
  static bool ahead(Remote& r, Q3Remote& q, bool fresh, double wall_s,
                    std::vector<std::string>& said);
};

bool Q3RemoteGame::ahead(Remote& r, Q3Remote& q, bool, double wall_s,
                         std::vector<std::string>& said) {
  const Q3ClientEnd& end = q.join->end;
  client::Demo& d = r.demo;
  client::DemoState& st = d.state;
  sh::Vec3f drawn;
  q.predict.items = !r.setting || r.setting("cg_predictItems") != "0";
  q.predict.off = q.synchronous || (r.setting && r.setting("cg_nopredict") == "1");
  const std::string decay = r.setting ? r.setting("cg_errordecay") : std::string();
  q.predict.error_decay_ms = decay.empty() ? 100 : std::atoi(decay.c_str());
  const int64_t misses_were = q.predict.misses, puts_were = q.predict.puts;
  const bool ran = q.tracer && !st.intermission && q3_predict_step(q.predict, end, wall_s, drawn);
  // cg_showmiss: each answer the run ahead missed is printed with its size, and each time the
  // server put the player somewhere at once.
  if (gen3_remote_detail::switched_on(r, "cg_showmiss")) {
    if (q.predict.puts != puts_were) said.emplace_back("Run ahead: put somewhere new");
    if (q.predict.misses != misses_were)
      said.push_back("Run ahead missed by " + ge::core::num::to_fixed(q.predict.miss_units, 2));
  }
  if (!ran || !q.predict.predicted) return false;
  r.replayed = q.predict.replayed;
  const float* at = q.predict.state.origin;
  r.prediction = {at[0], at[1], at[2]};
  st.eye = {drawn.x, drawn.y, drawn.z + float(q.predict.state.view_height)};
  // What the run ahead did (a jump, a landing, a step) is heard now, not a snapshot later.
  q.heard_ahead += client::q3_hear_ahead(d, q.predict.state);
  // A landing's dip, a step's and a crouch's glide.
  st.eye.z += client::q3_eye_glide(d, q.predict.state.command_time);
  // The stride, the run's tilt and a blow's kick, off the run ahead every frame.
  float lift = 0;
  st.kick = client::q3_view_kick(d, q.predict.state, st.angles, q.predict.state.command_time, lift);
  st.eye.z += lift;
  // And seen: the held weapon sways by the run ahead's stride and speed, every frame, not
  // stepped by the snapshots. With weapons predicted, the weapon in hand, its clock and its
  // rounds are the run ahead's too, so the round a shot takes leaves the count when the
  // button goes down.
  if (st.module_view) {
    if (!q.view_ahead || q.view_ahead.use_count() != 1)
      q.view_ahead = std::make_shared<client::Q3DemoView>();
    *q.view_ahead = static_cast<const client::Q3DemoView&>(*st.module_view);
    const gc::Q3PlayerState& ahead = q.predict.state;
    for (client::Q3SceneFigure& fig : q.view_ahead->scene.figures) {
      if (!fig.own) continue;
      fig.bob_cycle = ahead.bob_cycle;
      // The flash of a shot run ahead, from the frame it was made (a snapshot later otherwise).
      if (const int32_t flash = client::q3_flash_ahead_ms(d, ahead.command_time); flash >= 0)
        fig.flash_ms = flash;
      for (size_t k = 0; k < 3; k++) fig.pose.velocity[k] = ahead.velocity[k];
    }
    // An item the run ahead picked up is gone from the frame until the snapshots say.
    std::erase_if(q.view_ahead->scene.items, [&q](const client::Q3SceneItem& item) {
      return std::find(q.predict.taken.begin(), q.predict.taken.end(), item.entity) !=
             q.predict.taken.end();
    });
    // The player's own lightning, as far towards the view's aim as cg_trueLightning asks.
    if (r.setting)
      client::q3_scene_true_bolt(q.view_ahead->scene, st.angles,
                                 std::strtof(r.setting("cg_trueLightning").c_str(), nullptr));
    st.module_view = q.view_ahead;
  }
  if (r.weapon.predict && st.module_view) {
    gc::Q3PlayerState& shown = q.view_ahead->player;
    const gc::Q3PlayerState& ahead = q.predict.state;
    shown.weapon = ahead.weapon;
    shown.weapon_state = ahead.weapon_state;
    shown.weapon_time = ahead.weapon_time;
    std::copy(std::begin(ahead.ammo), std::end(ahead.ammo), std::begin(shown.ammo));
    st.module_view = q.view_ahead;
    st.stats[client::kStatActiveWeapon] = ahead.weapon;
    st.stats[client::kStatAmmo] = ahead.weapon >= 0 && ahead.weapon < gc::kQ3MaxWeapons
                                      ? ahead.ammo[size_t(ahead.weapon)]
                                      : 0;
  }
  return true;
}

}  // namespace

bool q3_remote_user_info(Remote& r) { return gen3_remote_settings<Q3RemoteGame>(r); }

void q3_remote_start(Remote& r, const JoinConfig& cfg) {
  Q3Remote& q = q3_remote(r);
  std::shared_ptr<Q3Sweep> sweep = std::move(q.sweep);  // a sweep outlives the join
  q = Q3Remote{};
  q.sweep = std::move(sweep);
  r.first_follow = {.on = cfg.spectator};
  gen3_remote_start<Q3RemoteGame>(r, cfg);
}

RemoteStep q3_remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  return gen3_remote_step<Q3RemoteGame>(r, wall_s, said);
}

void q3_remote_stop(Remote& r) { gen3_remote_stop<Q3RemoteGame>(r); }

}  // namespace shooters_edge::net
