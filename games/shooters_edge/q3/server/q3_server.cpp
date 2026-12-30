// Quake III Arena's rules as a runner (q3_server.hpp states the rules): a map started and
// settled, a player dropped, the rules frame on the level's clock, the console's lines, and the
// entry points the host and the bots call.
//
// ge:summary Quake III Arena's runner: the map started, the frame, the console, the entry points
// ge:keywords q3 q3-server q3-runner runner-calls map-start frame bot-slots
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#include "shooters_edge/q3/server/q3_server.hpp"
#include "gen3/body_move.hpp"
#include "gen3/bot_server.hpp"
#include "gen3/info_lists.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

#include "shooters_edge/q3/server/q3_server_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_server;

namespace detail::q3_server {

bool q3_start(void* r, const MapSpec& map, std::string& error) {
  Q3Server& s = of(r);
  if (map.brushes == nullptr) {
    error = "Quake III Arena's rules cannot start map '" + map.name +
            "': it has no brushes (MapSpec::brushes). Read the map with brush::read_bsp and "
            "pass it whole.";
    return false;
  }
  const bool restart = s.map != nullptr && map.name == s.map_name;
  if (s.map != nullptr) q3_game_end(s.game);  // each player's session put by for this start
  s.cvars.apply_latched();
  s.game.set.cheats = s.cvars.cheats();  // the console's sv_cheats, as it stands at a map's start
  q3_read_item_settings(s.cvars, s.game.set);
  q3_read_physics(s.cvars, s.game.set);
  s.sv.set.maxclients = s.game.set.max_clients;
  s.map = map.brushes;
  s.tracer = std::make_unique<ge::brush::BrushTracer>(*s.map);
  s.tracer->set_rules(q3_trace_rules(s.game.set));
  s.map_name = map.name;
  s.game.set.map_name = map.name;
  s.pending_map.clear();
  s.restart_at = 0;
  s.stop_reason.clear();
  s.console_read = 0;
  s.game.console.clear();
  s.entities = map.entities;
  const std::string_view entities = map.entities.empty() ? s.map->entity_text : map.entities;
  q3_game_start(s.game, entities, q3_brush_collide(*s.tracer), s.time_ms, s.opt.seed + s.starts++,
                restart);
  for (int i = 0; i < kSettleFrames && s.game.fault.empty(); ++i)
    q3_game_frame(s.game, s.time_ms += kSettleMs);
  s.host_ms = s.time_ms;
  if (!s.game.fault.empty()) {
    error = "Quake III Arena's rules cannot play map '" + map.name + "': " + s.game.fault;
    return false;
  }
  fill_lists(s);
  tell_lists(s);
  for (int slot = 0; slot < sh::kMaxClients; ++slot)  // whoever sat through the change
    if (s.clients[slot].active && !s.clients[slot].own_bot) let_in(s, slot, false);
  q3_ladder_start(s, restart);
  after_call(s);
  return true;
}

// A player seated in `slot` under `name` with `info`'s pairs, let in when a map plays.
void seat(Q3Server& s, int slot, const std::string& name, bool spectator, bool bot,
          const Q3InfoPairs& info) {
  if (slot < 0 || slot >= sh::kMaxClients) return;
  ClientInfo& c = s.clients[slot];
  if (c.active && c.bot == bot) {  // seated again after a map change: the slot is his
    for (const auto& [key, value] : info) set_pair(c, key, value);
    set_pair(c, "name", name);
    if (playing(s, slot)) {
      s.game.user_info[slot] = info_text(c);
      read_hand_settings(s, slot);
      q3_client_userinfo_changed(s.game, slot);
      after_call(s);
    }
    return;
  }
  c = ClientInfo{};
  c.active = true;
  c.spectator = spectator;
  c.bot = bot;
  c.userid = s.next_userid++;
  c.entered_at = s.time_ms * 0.001;
  for (const auto& [key, value] : info) set_pair(c, key, value);
  set_pair(c, "name", name);
  if (s.map == nullptr) return;  // let in when the map starts
  let_in(s, slot, true);
  after_call(s);
}

void q3_connect(void* r, int slot, const std::string& name, bool spectator, bool bot,
                const float* /*parms: a session is the rules' own*/) {
  seat(of(r), slot, name, spectator, bot, {});
}

void q3_drop(void* r, int slot) {
  Q3Server& s = of(r);
  if (!seated(s, slot)) return;
  if (playing(s, slot)) q3_client_disconnect(s.game, slot);
  s.begin_at[slot] = 0;  // a held-back bot's entry goes with it
  s.clients[slot] = ClientInfo{};
  s.hands[slot] = Q3Hand{};
  if (s.map != nullptr) after_call(s);
}

void take_packet(Q3Server& s, const sh::Packet& packet) {
  const int slot = packet.client;
  if (!playing(s, slot)) return;
  Q3Hand& hand = s.hands[slot];
  if (hand.last_sequence != 0 && packet.sequence <= hand.last_sequence) return;
  const uint32_t gap = hand.last_sequence == 0 ? 0 : packet.sequence - hand.last_sequence - 1;
  const int lost = gap > 2 ? 2 : static_cast<int>(gap);
  for (int i = 2 - lost; i <= 2; ++i) {
    s.sv.ran.push_back({slot, packet.cmds[i]});  // for a recording's commands track
    const gc::Q3Command cmd = q3_command_of(s, slot, packet.cmds[i], packet.turns_taken);
    if (s.hand_over)
      s.hand_over(slot, cmd);
    else
      q3_client_command_arrived(s.game, slot, cmd);
  }
  hand.last_sequence = packet.sequence;
}

void q3_frame(void* r, const sh::Packet* packets, int count) {
  Q3Server& s = of(r);
  if (s.map == nullptr || s.paused || !s.stop_reason.empty()) return;
  if (q3_read_feel(s.cvars, s.game.set)) s.tracer->set_rules(q3_trace_rules(s.game.set));
  for (int i = 0; i < count; ++i) take_packet(s, packets[i]);
  s.host_ms += s.sv.set.mintic * 1000;
  const int32_t step = 1000 / std::clamp(s.fps, 10, 125);
  while (s.host_ms + 1e-6 >= s.time_ms + step && s.pending_map.empty()) {
    q3_begin_bots(s);
    q3_game_frame(s.game, s.time_ms += step);
    if (s.restart_at != 0 && s.time_ms > s.restart_at) {
      s.restart_at = 0;
      s.pending_map = s.map_name;
      s.pending_change = MapChange::restart;
    }
    drain(s);
  }
  q3_settle_settings(s.cvars, s.game.set);
  after_call(s);
}

CommandResult q3_client_command(void* r, int slot, const std::string& line) {
  Q3Server& s = of(r);
  if (!playing(s, slot)) return CommandResult::bad;
  const std::vector<std::string_view> words = ge::gen3::split_words(line);
  if (words.empty()) return CommandResult::bad;
  q3_client_typed(s.game, slot, words);
  after_call(s);
  return CommandResult::mod;
}

bool q3_console(void* r, const std::string& line) {
  Q3Server& s = of(r);
  std::vector<std::string_view> words = ge::gen3::split_words(line);
  if (words.empty()) return true;
  if (words[0] == "vstr" && words.size() > 1) {  // a setting's text run, command by command
    bool all = true;
    const bool ended = ge::gen3::run_line(
        line, [&s](std::string_view name) { return setting_text(s, name); },
        [&](std::string_view one) { all = q3_console(r, std::string(one)) && all; });
    if (!ended)
      s.console.push_back("The line \"" + line +
                          "\" runs itself without end. What was left of it was dropped.");
    return all;
  }
  const bool sets = words[0] == "set" || words[0] == "seta" || words[0] == "sets";
  if (sets && words.size() >= 3 && (words.size() > 3 || s.cvars.find(words[1]) == nullptr)) {
    make_setting(s, words);
    return true;
  }
  if (words[0] == "set" && words.size() >= 3) words.erase(words.begin());
  const std::string_view word = words[0];
  if ((word == "map" || word == "devmap") && words.size() >= 2) {
    ask_map(s, word, words[1], MapChange::new_game);
    return true;
  }
  if (word == "kick" && words.size() >= 2) {
    if (!kick_named(s, words[1]))
      s.console.push_back("No player here is named " + ge::gen3::clean_text(words[1]) + ".");
    return true;
  }
  if (word == "botlist") {
    for (std::string& out : q3_bot_list(q3_roster_of(s))) s.console.push_back(std::move(out));
    return true;
  }
  if (word == "map_restart" || word == "restart") {
    ask_restart(s, words);
    return true;
  }
  if (const con::Cvar* setting = s.cvars.find(word); setting != nullptr) {
    if (words.size() >= 2)
      s.cvars.set(word, words[1], con::Source::local);
    else
      s.console.push_back(std::string(word) + " is \"" + setting->value + "\"");
    return true;
  }
  if (s.map == nullptr) return false;
  const bool known = q3_console_typed(s.game, words);
  after_call(s);
  return known;
}

void q3_user_info(void* r, int slot, const std::string& key, const std::string& value) {
  Q3Server& s = of(r);
  if (!seated(s, slot)) return;
  set_pair(s.clients[slot], key, value);
  if (!playing(s, slot)) return;
  s.game.user_info[slot] = info_text(s.clients[slot]);
  read_hand_settings(s, slot);
  q3_client_userinfo_changed(s.game, slot);
  after_call(s);
}

bool q3_pause(void* r, int /*slot*/, bool on) {
  Q3Server& s = of(r);
  if (std::exchange(s.paused, on) == on) return false;
  s.world.paused = on;
  return true;
}

// The players' sessions are put by at the next start, which knows whether it is a restart.
void q3_carry(void* /*r*/) {}

void q3_destroy(void* r) { delete static_cast<Q3Server*>(r); }

uint32_t q3_last_sequence(const void* r, int slot) {
  return static_cast<const Q3Server*>(r)->hands[slot].last_sequence;
}

constexpr RunnerCalls kQ3Calls = {.form = "q3",
                                  .start = &q3_start,
                                  .connect = &q3_connect,
                                  .drop = &q3_drop,
                                  .frame = &q3_frame,
                                  .client_command = &q3_client_command,
                                  .console = &q3_console,
                                  .user_info = &q3_user_info,
                                  .pause = &q3_pause,
                                  .carry = &q3_carry,
                                  .destroy = &q3_destroy,
                                  .own_words = true,
                                  .last_sequence = &q3_last_sequence};

}  // namespace detail::q3_server

void q3_set_player_info(Q3Server& s, int slot, const std::string& key, const std::string& value) {
  detail::q3_server::q3_user_info(&s, slot, key, value);
}

Q3Server::Q3Server() : own(std::make_unique<Q3Game>()), game(*own) {
  turns_by_offset = true;
  pitch_limit = gc::q3_short_to_angle(ge::gen3::kSteepest);
}
Q3Server::Q3Server(Q3Game& borrowed) : game(borrowed) {}
Q3Server::~Q3Server() = default;

void q3_bind_settings(ge::console::Cvars& cvars, Q3Settings& set) {
  bind_rules(cvars, set);
  q3_bind_team_arena_settings(cvars, set);
}

void q3_read_item_settings(const ge::console::Cvars& cvars, Q3Settings& set) {
  const con::Cvar* wear = cvars.find("sv_wear");
  set.wear = wear != nullptr ? q3_wear(wear->value) : nullptr;
  set.worn_items = set.wear != nullptr ? set.wear->items : nullptr;
  const auto told = [&](std::string_view name) {
    const con::Cvar* c = cvars.find(name);
    return c != nullptr ? c->value : std::string();
  };
  set.grapple = told("sv_grapple");
  set.techs = told("sv_techs");
  constexpr std::string_view kWord = "disable_";
  set.disabled_items.clear();
  for (const con::Cvar* held : cvars.sorted()) {
    const std::string_view name = held->name;
    if (name.size() > kWord.size() && name.starts_with(kWord) &&
        ge::gen3::read_int(held->value) != 0)
      set.disabled_items.emplace_back(name.substr(kWord.size()));
  }
}

bool q3_read_feel(const ge::console::Cvars& cvars, Q3Settings& set) {
  const con::Cvar* physics = cvars.find("sv_physics");
  const profiles::Q3Physics* worn =
      physics != nullptr ? profiles::q3_physics_as(physics->value) : nullptr;
  const std::string_view id =
      worn != nullptr ? sh::collision_by_number(worn->collision)->id : std::string_view();
  if (id == set.physics) return false;
  set.physics = id;
  set.feel = worn != nullptr ? worn->feel : gc::Q3Feel{};
  set.worn_speed = worn != nullptr ? static_cast<float>(worn->speed) : 0;
  set.collision = worn != nullptr ? sh::collision_by_number(worn->collision) : nullptr;
  return true;
}

void q3_read_physics(const ge::console::Cvars& cvars, Q3Settings& set) {
  q3_read_feel(cvars, set);
  const con::Cvar* body = cvars.find("sv_body");
  set.body = body != nullptr ? sh::body_boxes(body->value) : nullptr;
  if (set.body == &sh::kQ3Body) set.body = nullptr;  // the game's own
}

ge::brush::TraceRules q3_trace_rules(const Q3Settings& set) {
  return (set.collision != nullptr ? *set.collision : sh::q3_collision()).trace_rules;
}

void q3_settle_settings(ge::console::Cvars& cvars, const Q3Settings& set) {
  if (set.list_entities) return;
  if (con::Cvar* asked = cvars.find("g_listentity"); asked != nullptr && asked->number != 0)
    cvars.set(*asked, "0", con::Source::code);
}

std::unique_ptr<Q3Server> make_q3_server(const Q3ServerOptions& opt) {
  auto s = std::make_unique<Q3Server>();
  s->opt = opt;
  add_settings(*s);
  s->sv.set.maxclients = s->game.set.max_clients;
  return s;
}

std::unique_ptr<Q3Server> q3_borrowed_server(Q3Game& game, const Q3ServerOptions& opt,
                                             const con::Cvars& settings) {
  auto s = std::make_unique<Q3Server>(game);
  s->opt = opt;
  s->settings = &settings;
  s->sv.set.maxclients = game.set.max_clients;
  return s;
}

void q3_borrowed_level(Q3Server& s, std::shared_ptr<const ge::brush::Map> map,
                       const std::string& name, bool restart) {
  s.map = std::move(map);
  s.entities.clear();
  s.tracer = s.map ? std::make_unique<ge::brush::BrushTracer>(*s.map, q3_trace_rules(s.game.set))
                   : nullptr;
  s.map_name = name;
  s.sv.set.maxclients = s.game.set.max_clients;
  if (s.map == nullptr) return;
  ++s.starts;  // a new start, as on the window's server: the bots' brains load the map's bot map
  fill_lists(s);
  tell_lists(s);
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {  // the bots that sat through the change
    if (!s.clients[slot].active) continue;
    if (s.clients[slot].bot) {
      let_in(s, slot, false);
    } else {  // the owner's player: mirrored again once the owner lets him in
      s.clients[slot] = ClientInfo{};
      s.hands[slot] = Q3Hand{};
    }
  }
  q3_ladder_start(s, restart);
  q3_borrowed_after(s);
}

void q3_borrowed_hand_in(Q3Server& s, int32_t time_ms, const sh::Packet* packets, int count) {
  s.time_ms = time_ms;
  s.host_ms = time_ms;
  if (s.map == nullptr) return;
  q3_begin_bots(s);
  for (int i = 0; i < count; ++i) take_packet(s, packets[i]);
}

void q3_borrowed_after(Q3Server& s) {
  if (s.map == nullptr) return;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {  // the owner's players, as the match holds
    ClientInfo& c = s.clients[slot];
    if (c.active && c.bot) continue;
    const bool in =
        slot < s.game.set.max_clients && s.game.clients[slot].pers.connected != Q3Connected::no;
    if (!in) {
      if (c.active) s.clients[slot] = ClientInfo{}, s.hands[slot] = Q3Hand{};
      continue;
    }
    if (!c.active) {
      c.active = true;
      c.userid = s.next_userid++;
      c.entered_at = s.time_ms * 0.001;
    }
    c.spectator = s.game.clients[slot].sess.team == gc::kQ3TeamSpectator;
    set_pair(c, "name", std::string(ge::gen3::info_get(s.game.user_info[slot], "name")));
  }
  note_turns(s);
  fill_rows(s);
  mirror_pool(s);
}

RulesRunner q3_runner(std::unique_ptr<Q3Server> s) {
  Q3Server* p = s.release();
  return {&kQ3Calls, p, p};
}

Q3Server* q3_of(const RulesRunner& r) {
  return r.calls == &kQ3Calls ? static_cast<Q3Server*>(r.rules) : nullptr;
}

std::vector<Q3BotInfo> q3_roster_of(const Q3Server& s) {
  const con::Cvar* file = q3_settings_of(s).find("g_botsFile");
  return q3_bot_roster(s.opt.read, file != nullptr ? std::string_view(file->value) : "",
                       s.opt.list);
}

bool q3_bots_enabled(const Q3Server& s) {
  if (s.game.module) return false;  // a mod's own rules seat their own bots
  return ge::gen3::bot_server_settings(q3_settings_of(s)).enabled;
}

int32_t q3_take_bot_slot(Q3Server& s) {
  for (int slot = 0; slot < s.game.set.max_clients && slot < sh::kMaxClients; ++slot) {
    if (s.clients[slot].active) continue;
    if (s.bot_seat != nullptr && !s.bot_seat(s.bot_ctx, RulesCommon::BotSeat::take, slot, "", ""))
      continue;
    ClientInfo& c = s.clients[slot];
    c = ClientInfo{};
    c.active = true;
    c.bot = true;
    c.own_bot = true;
    c.address = "bot";
    c.userid = s.next_userid++;
    c.entered_at = s.time_ms * 0.001;
    s.hands[slot] = Q3Hand{};
    return slot;
  }
  return -1;
}

void q3_give_back_bot_slot(Q3Server& s, int slot) {
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].own_bot) return;
  s.clients[slot] = ClientInfo{};
  s.hands[slot] = Q3Hand{};
  if (s.bot_seat != nullptr) s.bot_seat(s.bot_ctx, RulesCommon::BotSeat::leave, slot, "", "");
}

void q3_seat_bot(Q3Server& s, int slot, const std::string& name, const Q3InfoPairs& info,
                 int32_t begin_ms) {
  const bool newcomer = slot >= 0 && slot < sh::kMaxClients && !s.clients[slot].active;
  // Held back: connected now (its name and figure in every game's lists at once), in the world
  // later. A full queue lets it in at once, and the console says so.
  if (newcomer && begin_ms > 0 && q3_bots_waiting(s) >= kQ3BeginQueue) {
    s.game.printed += "^3Unable to delay spawn\n";
    begin_ms = 0;
  }
  if (newcomer) s.begin_at[slot] = begin_ms > 0 ? s.game.level.time + begin_ms : 0;
  seat(s, slot, name, false, true, info);
  // A bot that joins a game under way on a machine that plays it too: every player's game loads
  // the figures it put off (a pause now beats a newcomer drawn as another).
  const Q3Level& level = s.game.level;
  if (newcomer && s.map != nullptr && !s.game.set.dedicated && level.time - level.start_time > 1000)
    q3_send(s.game, -1, "loaddefered");
}

int q3_bots_waiting(const Q3Server& s) {
  int n = 0;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) n += s.begin_at[slot] != 0 ? 1 : 0;
  return n;
}

void q3_begin_bots(Q3Server& s) {
  if (s.map == nullptr) return;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    if (s.begin_at[slot] == 0 || s.begin_at[slot] > s.game.level.time) continue;
    s.begin_at[slot] = 0;
    if (!playing(s, slot) || s.game.clients[slot].pers.connected != Q3Connected::connecting)
      continue;
    q3_client_begin(s.game, slot);
    if (s.game.set.game_type != gc::kQ3GameSinglePlayer) continue;
    // In single player the announcer names the bot as it enters: its skin's announce sound (the
    // model's when the skin is the default one), heard by everyone.
    std::string model = ge::gen3::info_get(s.game.user_info[slot], "model");
    const size_t cut = model.rfind('/');
    std::string skin = cut == std::string::npos ? model : model.substr(cut + 1);
    if (cut != std::string::npos) model.resize(cut);
    if (ge::gen3::small_text(skin) == "default") skin = model;
    if (skin.empty()) continue;
    Q3Ent& te = q3_temp_entity(s.game, {}, gc::kQ3EvGlobalSound);
    te.s.event_parm = q3_sound_index(s.game, "sound/player/announce/" + skin + ".wav");
    te.r.sv_flags |= kQ3SvBroadcast;
  }
}

gc::Q3Command q3_command_of(Q3Server& s, int slot, const sh::MoveCmd& cmd, int64_t turns_taken) {
  Q3Hand& hand = s.hands[slot];
  keep_hand(hand, s.game.clients[slot].ps, cmd.impulse);
  hand.command_time = std::clamp(hand.command_time + cmd.msec, s.time_ms - kClockBehindMs,
                                 s.time_ms + kClockAheadMs);
  gc::Q3Command out{};
  out.server_time = hand.command_time;
  const float named[3] = {cmd.angles.x, cmd.angles.y, cmd.angles.z};
  int32_t view[3];
  const bool says = turns_taken >= 0 && s.opt.clients_take_view;
  bool taken = turns_taken < 0 && hand.forced;
  for (int k = 0; k < 3; ++k) {
    view[k] = gc::q3_angle_to_short(named[k]) & kTurnMask;
    const auto off = static_cast<int16_t>(view[k] - hand.forced_angles[k]);
    taken = taken && off >= -kTakenWithin && off <= kTakenWithin;
  }
  if (says) {  // the move's own limit, so it never answers with a turn
    const int32_t down = std::clamp<int32_t>(static_cast<int16_t>(view[0]), -ge::gen3::kSteepest,
                                             ge::gen3::kSteepest);
    view[0] = down & kTurnMask;
    int16_t added[3];
    s.taken_offset(slot, turns_taken, added);
    std::copy(added, added + 3, hand.spent);
    if (turns_taken >= int64_t{s.turns[slot].count}) hand.forced = false;
  } else if (taken) {  // his client looks where the rules turned him: the turn is his own view now
    hand.forced = false;
    std::copy(hand.delta_seen, hand.delta_seen + 3, hand.spent);
  }
  for (int k = 0; k < 3; ++k) out.angles[k] = (view[k] - hand.spent[k]) & kTurnMask;
  if (cmd.buttons & sh::kButtonAttack) out.buttons |= gc::kQ3ButtonAttack;
  if (cmd.buttons & sh::kButtonUse) out.buttons |= gc::kQ3ButtonUseHoldable;
  out.buttons |= hand.buttons;
  out.weapon = hand.choice.wanted;
  out.forward_move = axis(cmd.forward);
  out.right_move = axis(cmd.side);
  out.up_move = (cmd.buttons & sh::kButtonJump) ? int8_t{127} : axis(cmd.up);
  return out;
}

}  // namespace shooters_edge::server
