// THE WINDOW JOINED TO A SERVER OF A THIRD-GENERATION GAME: everything of the join that is not the
// game's own, as templates over the kit's client end. The shared remote (remote.hpp) asks a
// game's network row (net_module.hpp) to start, step and stop its join; a game on the kit answers
// with these over its `Gen3RemoteGame`.
//
// HOW IT IS MADE: the client end (gen3/client_end.hpp, behind gen3_host.hpp's join, so a server
// of ours carries it inside the engine's link when it offers) records what it plays from the
// join's first game state, and the window's drawn recording (`Remote::demo`) reads those blocks as
// they come, by the game's own recording reader. So the window draws a game it plays exactly as
// it draws a recording it watches: one reader, one state, nothing the game's screen or the map's
// drawing must know of the difference. The same blocks, from the newest level on, are what
// `record` writes (match_record.hpp; the file's ending is the network row's).
//
// THE CLOCK owes whole milliseconds and pays down a quarter second at most. A move goes out a
// window frame, never two within `kMoveGapMs`, and few while the level loads; none on the step a
// level is told, while its map is fetched, or while the server stands.
//
// THE MENU'S STAND: on a server of ours on this machine (the link taken, the address this
// machine's), the menu going up or down is told to the server (`menupause 1|0`), which stands
// while nobody else is in. The window then stands with it as a game of one's own does: no move
// sent, the clock it times moves by held, the server's silence not counted (`Remote::own_server`,
// `Remote::standing`).
//
// A SERVER THAT CHECKS FILES is told the window's packs (`Remote::packs_from`) at each game state,
// and what the window lacks is fetched first (gen3_remote_fetch.hpp). A pack of the player's own
// that the server does not name is neither proved nor read until the join ends (`hold_files`). What
// is drawn falls between the last two snapshots (gen3_remote_draw.hpp).
//
// WHAT A GAME HANDS IN (`Gen3RemoteGame`, a struct of static functions the game derives from it;
// its state derives from `Gen3Remote`). It must give:
//   End, State               the end game, and its state on a remote
//   kPacks                   its part of the packs (gen3/packs.hpp `PackGame`)
//   state(r)                 its state on `r` (net_module.hpp `remote_state`)
//   user_info(r, cfg)        the player as the connect carries them
//   read_begin(d), read(d, error)   its recording reader over the drawn recording
//   turn(player)             the turn the server holds for the player, degrees
//   move(r, q, now_ms)       the hands as its command
//   view_ms(view, ms)        the server's time of a snapshot's view; false: it is not the game's
//   between(was, is, t, out) its scene drawn between two snapshots' views
// and may give, the base's doing nothing (or what is said there):
//   kMoveGapMs               8: 125 moves a second at most
//   kEntersLoaded            false: its reader gives a frame for a snapshot made before the player
//                            entered (`Demo::before_entry`), so a window loads the level first
//   weapon_key(r, q, key)    a weapon key pressed, before the clock moves
//   snapshot(r, q)           a new snapshot is in `end.stream.newest`
//   level(r, q)              a game state came: its own settings off the config strings
//   told(r, q)               every step, after the events: settings told while the level runs
//   playing(r, q, wall_s)    every step in the level, before the move
//   people(end)              the people in the game, for the stand (none counted: it stands)
//   stuffed(r, q, line)      a line the server ran on the client, as the reader found it
//   started(r, q)            the join was begun; stopped(r, q) and it was let go
//   settings(r, q)           its own settings its end reads; tell_info(r, tell) and user info
//   ahead(r, q, fresh, wall_s, said)   the player run ahead: `st.eye`, `st.kick` and the view
//                            placed, and true, or false to be drawn as the server sent them
//
// ge:summary The window's join of a third-generation game's server, over the kit's client end:
// ge:summary start, step, stop, the settings told, the recording read, the menu's stand,
// ge:summary the packets counted
// ge:keywords gen3-remote gen3_remote_start gen3_remote_step gen3_remote_stop gen3remotegame
// ge:keywords remote-client connect join-server hooks usercmd growing-recording lagometer
// ge:keywords menupause menu-stand activeaction com_errormessage gen3_remote_settings
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_remote_test.cpp tests/shooters_edge_q3_remote_servers_test.cpp
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "hops/forward/forward.hpp"
#include "hud/net_graph.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/net/gen3_remote_draw.hpp"
#include "shooters_edge/net/gen3_remote_fetch.hpp"
#include "shooters_edge/net/gen3_voice.hpp"
#include "shooters_edge/net/joined_end.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"

namespace shooters_edge::net {

template <class EG>
struct Gen3Remote : Gen3Fetching, Gen3Drawn {
  std::unique_ptr<Gen3Join<EG>> join;  // joined to a server (null: not)
  JoinedEnd shared;                    // what the shared remote reads of any module's end
  Gen3Talker voice;                    // voice chat with a server of ours (gen3_voice.hpp)
  int64_t frames = 0;                  // frames drawn from its stream
  int32_t loading_from_ms = -1;        // entering (`enters_loaded`): since when it loads, -1 no
  int32_t snapshot_ms = 0;             // the join's clock when the newest snapshot came
  int32_t move_ms = 0;                 // and when the last move was made
  int32_t move_long_ms = 0;            // how long after the one before it
  int32_t move_time = 0;               // the last move's server time: the next is later
  bool in_level = false;               // the player has been in this game state's level
  bool told_menu = false;              // the server was last told the menu is up (`menupause 1`)
  uint64_t snapshots_seen = 0;
  // THE LAGOMETER'S FEED. Each snapshot that came is one packet of `shared.net`, with the ping
  // the server says the player has; the server's messages that never came before it are its lost
  // ones, and one whose base was no longer held is stale. Beside it: whether the newest snapshot
  // was held back for the player's rate (and how many were), and how far the frame drawn now is
  // from the newest snapshot, in ms of the join's clock (negative: none yet).
  int64_t net_sequence = 0, net_read = 0;  // the channel's sequence and messages read, then
  uint64_t thrown_seen = 0;
  bool rate_delayed = false;
  uint64_t rate_delayed_count = 0;
  int32_t snapshot_age_ms = -1;
};

// The base of what a game hands in: every part that may be left out.
template <class EG, class St>
struct Gen3RemoteGame {
  using End = EG;
  using State = St;
  using Tell = std::function<void(const char* key, const std::string& value)>;
  static constexpr int kMoveGapMs = 8;  // 125 moves a second at most
  static constexpr bool kEntersLoaded = false;
  static void weapon_key(Remote&, State&, int) {}
  static void snapshot(Remote&, State&) {}
  static void level(Remote&, State&) {}
  static void told(Remote&, State&) {}
  static void playing(Remote&, State&, double) {}
  static int people(const ge::gen3::ClientEnd<EG>&) { return 0; }
  static void stuffed(Remote&, State&, const std::string&) {}
  static void started(Remote&, State&) {}
  static void stopped(Remote&, State&) {}
  static void settings(Remote&, State&) {}
  static void tell_info(Remote&, const Tell&) {}
  static bool ahead(Remote&, State&, bool, double, std::vector<std::string>&) { return false; }
};

namespace gen3_remote_detail {

inline constexpr int kMostMs = 250;  // a stalled window pays down a quarter second, no more
inline constexpr int32_t kMostLoadingMs = 20000;  // the longest wait to enter a loaded level
inline constexpr int32_t kLoadingMoveMs = 50;     // while the level loads the server wants little

inline ClientStage shared_stage(ge::gen3::ClientStage s) {
  switch (s) {
    case ge::gen3::ClientStage::idle:
      return ClientStage::dropped;
    case ge::gen3::ClientStage::asking:
      return ClientStage::challenge;
    case ge::gen3::ClientStage::connecting:
      return ClientStage::connect;
    case ge::gen3::ClientStage::connected:
    case ge::gen3::ClientStage::primed:
      return ClientStage::signon;
    case ge::gen3::ClientStage::active:
      return ClientStage::active;
  }
  return ClientStage::dropped;
}

// A setting's number; `unset` when the window has none or it reads empty.
inline int setting_number(const Remote& r, const char* name, int unset) {
  const std::string value = r.setting ? r.setting(name) : std::string();
  return value.empty() ? unset : std::atoi(value.c_str());
}

// A setting's text, "" when the window has none.
inline std::string setting_text(const Remote& r, const char* name) {
  return r.setting ? r.setting(name) : std::string();
}

// A debugging switch of the window's settings is on: set to anything but 0.
inline bool switched_on(const Remote& r, const char* name) {
  const std::string value = setting_text(r, name);
  return !value.empty() && value != "0";
}

// The join's clock moved on by the whole milliseconds owed.
inline void run_clock(Remote& r, double wall_s) {
  r.owed_s += wall_s;
  int ticks = 0;
  while (r.owed_s >= 1e-3) {
    r.owed_s -= 1e-3;
    if (ticks++ < kMostMs) r.now_us += 1000;
  }
}

inline void say_lines(const std::string& text, std::vector<std::string>& said) {
  for (size_t at = 0; at < text.size();) {
    const size_t stop = std::min(text.find('\n', at), text.size());
    if (stop > at) said.push_back(text.substr(at, stop - at));
    at = stop + 1;
  }
}

// The blocks the end kept since the last call, read into the drawn recording. True when a frame
// came out.
template <class G>
bool read_kept(Remote& r, typename G::State& q, std::vector<std::string>& said) {
  client::Demo& d = r.demo;
  std::vector<uint8_t>& kept = q.join->end.recording.bytes;
  if (d.pos > 0) {  // what is read is let go: the file is only what is still to read
    d.bytes.erase(d.bytes.begin(),
                  d.bytes.begin() + std::ptrdiff_t(std::min(d.pos, d.bytes.size())));
    d.pos = 0;
  }
  d.bytes.insert(d.bytes.end(), kept.begin(), kept.end());
  // The level so far for `record` (net/match_record.hpp): the same blocks, from the newest
  // game state on.
  ge::gen3::ClientRecording& rec = q.join->end.recording;
  if (std::vector<uint8_t>* level = q.shared.level_record) {
    const size_t state = level->size() + size_t(std::max<int64_t>(rec.state_at, 0));
    level->insert(level->end(), kept.begin(), kept.end());
    if (rec.state_at >= 0) {  // a level's first byte, and the moment it was
      q.shared.level_from = state;
      ge::classic::mark_game_state_start(*level, state, ge::classic::recorded_start_now());
    }
  }
  rec.state_at = -1;
  kept.clear();
  bool fresh = false;
  for (;;) {
    std::string error;
    d.ended = false;  // its end is only as far as the server has sent
    const client::DemoRead read = G::read(d, error);
    if (read == client::DemoRead::frame) {
      fresh = true;
      continue;
    }
    if (read == client::DemoRead::error)
      said.push_back("The server's message could not be read: " + error);
    break;
  }
  d.ended = false;
  return fresh;
}

// What came this step, as the lagometer counts it, and the game's hook for a new snapshot.
template <class G>
void note_snapshot(Remote& r, typename G::State& q, int32_t now_ms,
                   std::vector<std::string>& said) {
  const auto& end = q.join->end;
  if (end.snapshots_thrown != q.thrown_seen) {
    for (uint64_t n = q.thrown_seen; n < end.snapshots_thrown; n++)
      ge::hud::net_arrived(q.shared.net, -1, true);
    q.thrown_seen = end.snapshots_thrown;
  }
  if (end.snapshots == q.snapshots_seen) return;
  q.snapshots_seen = end.snapshots;
  q.snapshot_ms = now_ms;
  const auto& newest = end.stream.newest;
  if (setting_text(r, "cl_showtimedelta") == "1")
    said.push_back("time delta " + std::to_string(newest.server_time - now_ms));
  G::snapshot(r, q);
  // The lagometer's packet: the server's messages that never came since the last snapshot
  // (the channel's sequence moved further than messages were read), then this one.
  const int64_t moved = int64_t(end.channel.incoming_sequence) - q.net_sequence;
  const int64_t read = int64_t(end.messages_in) - q.net_read;
  if (q.net_sequence > 0 && moved > read && moved - read < ge::hud::kNetPackets)
    ge::hud::net_lost(q.shared.net, uint32_t(moved - read));
  q.net_sequence = end.channel.incoming_sequence;
  q.net_read = int64_t(end.messages_in);
  q.rate_delayed = (newest.flags & ge::gen3::kSnapRateDelayed) != 0;
  if (q.rate_delayed) ge::hud::net_choked(q.shared.net, 1);
  ge::hud::net_arrived(q.shared.net, double(end.ping_ms));
  q.rate_delayed_count += q.rate_delayed ? 1 : 0;
}

// The menu's stand: told to a server of ours here; while it stands, so does the window.
template <class G>
void stand_with_menu(Remote& r, typename G::State& q) {
  using Stage = ge::gen3::ClientStage;
  auto& end = q.join->end;
  r.own_server = q.join->tunnel != nullptr && ge::gen3::this_machine(r.server);
  const bool menu = r.own_server && r.menu_up && end.stage == Stage::active;
  if (menu != q.told_menu && end.stage >= Stage::primed) {
    ge::gen3::client_command(end, menu ? "menupause 1" : "menupause 0");
    q.told_menu = menu;
  }
  r.standing = q.told_menu && G::people(end) <= 1;
}

// The player enters the level with his first move. A window enters once it has loaded the level
// and drawn it (`Remote::enters_loaded`, `drawn_level`), as a mod's own program has made its
// settings by then: a mod's server may put a player out, seconds after he enters, who did not
// send them. Never longer than `kMostLoadingMs` of its clock.
template <class G>
bool still_loading(Remote& r, typename G::State& q, int32_t now_ms) {
  if (!r.demo.before_entry || q.join->end.stage != ge::gen3::ClientStage::primed) {
    q.loading_from_ms = -1;
    return false;
  }
  if (q.loading_from_ms < 0) q.loading_from_ms = now_ms;
  return r.drawn_level != r.demo.state.levels && now_ms - q.loading_from_ms < kMostLoadingMs;
}

// The hands' move, when one is due.
template <class G>
void send_move(Remote& r, typename G::State& q, int32_t now_ms) {
  using Stage = ge::gen3::ClientStage;
  auto& end = q.join->end;
  // Recorded commands played back are sent each on its own, however short.
  const int32_t in_game = r.by_picture ? 1 : G::kMoveGapMs;
  const int32_t gap = end.stage == Stage::active ? in_game : kLoadingMoveMs;
  // While the window fetches what the level needs it makes no move, so the server holds the
  // player out of the level; it hears from the window all the same. Nor before the proof a
  // server that checks packs waits for: it would put the player out.
  const bool fetching = !q.fetching.empty() || end.proof_owed ||
                        q.repo.state == ge::shooter::MapRepoState::running ||
                        q.sites.fetch.state == ge::shooter::MapRepoState::running;
  // Nor on the step a level is told: what the window lacks of it is settled below, and a move
  // sent first would put the player in the level before its map is in.
  const bool level_told = std::any_of(end.events.begin(), end.events.end(), [](const auto& e) {
    return e.kind == ge::gen3::ClientEvent::Kind::game_state;
  });
  const bool loading = !fetching && !level_told && still_loading<G>(r, q, now_ms);
  if (end.stage >= Stage::primed && !r.standing && !fetching && !level_told && !loading &&
      now_ms - q.move_ms >= gap) {
    q.move_long_ms = now_ms - q.move_ms;
    q.move_ms = now_ms;
    const typename G::End::Command move = G::move(r, q, now_ms);
    q.move_time = move.server_time;
    ge::gen3::client_move(end, move, now_ms);
    r.taps = 0;
  } else if (r.standing || fetching || loading) {
    ge::gen3::client_idle(end, now_ms);
  }
}

// What the player says, with a voice key held or by voice_mode, and to whom (gen3_voice.hpp).
template <class G>
void speak(Remote& r, typename G::State& q) {
  auto& end = q.join->end;
  const bool talking = !r.standing && remote_talking(r);
  const std::string target = talking ? remote_voice_route(r) : "";
  gen3_voice_step(q.voice, end, q.shared, talking, target, int(end.stream.game.client));
}

// The window's files held to what the server joined lets through: while it checks packs, its own
// packs alone and the loose files of its kinds.
inline void hold_files(const ge::gen3::PackGame& game, Remote& r, std::string_view system_info,
                       const std::string& map) {
  if (r.pure_files != nullptr)
    *r.pure_files = ge::gen3::packet_info_value(system_info, "sv_pure") == "1" &&
                    !(r.hosted_here && r.hosted_here());
  if (r.shut_packs && r.packs_from != nullptr)
    r.shut_packs(gen3_shut(game, *r.packs_from, system_info, map));
}

// The window's packs made those of the join's program, and the end told of them when they changed.
template <class G>
void hold_program(Remote& r, typename G::State& q) {
  if (!remote_mount_program(r) || r.packs_from == nullptr) return;
  auto& end = q.join->end;
  hold_packs(G::kPacks, r, end);
  hold_files(G::kPacks, r, end.stream.game.strings[size_t(ge::gen3::kCsSystemInfo)], q.loading);
}

// A game state came: the level's name, what the server holds the window to, the game's own part.
template <class G>
void level_told(Remote& r, typename G::State& q) {
  const auto& strings = q.join->end.stream.game.strings;
  q.loading = ge::gen3::packet_info_value(strings[size_t(ge::gen3::kCsServerInfo)], "mapname");
  const std::string& system = strings[size_t(ge::gen3::kCsSystemInfo)];
  hold_files(G::kPacks, r, system, q.loading);
  // The server's cheat switch is the window's while joined: off holds every cheat setting
  // at its default (let go when the join ends), on lets them move as on a level of one's own.
  if (r.ignore.con != nullptr) {
    ge::console::Cvars& cvars = r.ignore.con->cvars();
    const bool cheats = std::atoi(ge::gen3::packet_info_value(system, "sv_cheats").c_str()) != 0;
    cvars.hold_cheats(!cheats);
    if (cheats) cvars.set("sv_cheats", "1", ge::console::Source::local);
  }
  G::level(r, q);
  hold_program<G>(r, q);  // before what the window lacks of the level is looked for
  q.move_time = 0;
  q.in_level = false;
}

// A server's words for putting a player out or keeping him waiting, as one plain line: no colour
// marks, the line breaks as blanks, and not the colon a game module starts them with (it follows
// the player's name in the server's own line to everyone).
inline std::string reason_words(std::string_view text) {
  std::string line(text);
  std::replace(line.begin(), line.end(), '\n', ' ');
  line = ge::gen3::clean_text(line);
  const size_t first = line.find_first_not_of(" :");
  if (first == std::string::npos) return {};
  return line.substr(first, line.find_last_not_of(' ') - first + 1);
}

// The end's events of this step, read and let go.
template <class G>
void take_events(Remote& r, typename G::State& q, Gen3Over& over, std::vector<std::string>& said) {
  using Kind = ge::gen3::ClientEvent::Kind;
  auto& end = q.join->end;
  const std::string& system = end.stream.game.strings[size_t(ge::gen3::kCsSystemInfo)];
  for (ge::gen3::ClientEvent& e : end.events) {
    if (e.kind == Kind::refused) {
      over.refused = reason_words(e.text);
    } else if (e.kind == Kind::printed) {
      say_lines(e.text, said);
    } else if (e.kind == Kind::dropped) {
      over.dropped =
          reason_words(e.text) + gen3_unproved_words(G::kPacks, r, system, q.loading, e.text);
      over.gone = true;
      over.banner = e.broken;
    } else if (e.kind == Kind::game_state) {
      level_told<G>(r, q);
      // The map from the server's map repositories first, when it names them and the window
      // lacks it; the packs are asked for once that is over.
      if (!gen3_repo_start(G::kPacks, r, q, system, said))
        gen3_ask_packs(G::kPacks, r, q, end, system, over, said);
    } else if (e.kind == Kind::unfetched && !q.fetching.empty()) {
      gen3_pack_refused(G::kPacks, r, q, end, e.text, over, said);
    } else if (e.kind == Kind::fetched && !q.fetching.empty()) {
      gen3_pack_came(G::kPacks, r, q, end, system, over, said);
    }
  }
  end.events.clear();
}

// What a server still asked says to it, told once a wording: it is full, it wants a password (the
// join goes on asking, as the server may yet let the player in). Or that none has come at all.
template <class EG>
void tell_waiting(const Remote& r, Gen3Join<EG>& join, const std::string& refused,
                  std::vector<std::string>& said) {
  constexpr int kSilentAsks = 4;
  if (!refused.empty() && refused != join.answered) {
    join.answered = refused;
    said.push_back(r.server_name + " answers: " + refused);
    said.push_back("Still asking to join. To stop, type disconnect.");
  }
  if (join.silence_told || join.dialling || join.end.stage != ge::gen3::ClientStage::asking ||
      !join.answered.empty() || join.end.tries <= kSilentAsks)
    return;
  join.silence_told = true;
  said.push_back(
      r.server_name +
      " has not answered yet. It may be down, or the address may be wrong. Still asking.");
}

// The stage told on: the shared remote's, and a line when it is news. True when the join is over
// (its reason kept for the main page).
template <class G>
bool tell_stage(Remote& r, typename G::State& q, const Gen3Over& over,
                std::vector<std::string>& said) {
  // Dialling the route, the game's end has not begun: that is still connecting.
  const ClientStage stage = over.gone          ? ClientStage::dropped
                            : q.join->dialling ? ClientStage::challenge
                                               : shared_stage(q.join->end.stage);
  q.shared.stage = stage;
  q.shared.frames = q.frames;
  const std::string& words = over.dropped.empty() ? over.refused : over.dropped;
  if (stage != r.said) {
    const bool news = remote_stage_news(r.said, stage);
    const bool never_joined = r.said == ClientStage::challenge || r.said == ClientStage::connect;
    r.said = stage;
    std::string line = (over.gone && never_joined ? std::string("couldn't join ")
                                                  : std::string(remote_stage_words(stage))) +
                       r.server_name;
    if (over.gone && !words.empty()) line += ": " + words;
    if (news && !(over.gone && over.banner)) said.push_back(line);
  }
  if (!over.gone) return false;
  // As the game tells a link it broke off: the reason alone, between two rows of stars.
  if (over.banner) {
    said.push_back("********************");
    said.push_back("ERROR: " + over.dropped);
    said.push_back("********************");
  }
  hold_files(G::kPacks, r, "", "");
  r.own_server = r.standing = false;
  r.why = words.empty() ? "the connection was lost" : words;
  // The reason waits for the main page, which shows it over the root until a key is pressed.
  if (r.told) r.told("com_errorMessage", r.why);
  return true;
}

// Everything between the last two snapshots, one snapshot behind the newest (cl_lerp).
template <class G>
void draw_between(Remote& r, typename G::State& q, double now_s, std::vector<std::string>& said) {
  r.lerped = 0;
  if (!r.lerp || r.frame_old_s < 0 || r.frame_new_s <= r.frame_old_s) return;
  client::DemoState& st = r.demo.state;
  double old_ms = 0, new_ms = 0;
  const bool timed = G::view_ms(q.view_old.get(), old_ms) && G::view_ms(q.view_new.get(), new_ms);
  const auto t =
      static_cast<float>(timed ? gen3_drawn_share(q, old_ms, new_ms, r.frame_new_s, now_s) : 1.0);
  // cg_stats: each frame's snapshot count and how far it is drawn between the last two.
  if (switched_on(r, "cg_stats"))
    said.push_back("Frame " + std::to_string(q.frames) + " drawn " + ge::core::num::to_fixed(t, 2) +
                   " of the way");
  r.lerped = gen3_drawn_between(st.entities, r.ents_old, r.ents_new, t) +
             gen3_drawn_between(st.players, r.players_old, r.players_new, t);
  // The game's scene: its figures, items, missiles and carried lights.
  if (q.view_old && q.view_new) {
    G::between(*q.view_old, *q.view_new, t, q.view_drawn);
    st.module_view = q.view_drawn;
    r.lerped++;
  }
  // The eye too, until the player's own moves place it.
  gen3_eye_between(r, q, st, t);
}

}  // namespace gen3_remote_detail

// The window's settings told to the server when one moved while joined (the name, the rate, the
// game's own keys, and every user info setting the player made), sent as the whole user info
// again; and what the end itself reads of the settings. Returns whether anything was sent.
template <class G>
bool gen3_remote_settings(Remote& r) {
  using gen3_remote_detail::setting_number;
  typename G::State& q = G::state(r);
  if (q.join == nullptr || !r.setting) return false;
  auto& end = q.join->end;
  std::string info = end.config.info;
  bool moved = false;
  const typename G::Tell tell = [&](const char* key, const std::string& value) {
    if (value.empty() || ge::gen3::info_get(info, key) == value) return;
    moved = ge::gen3::packet_info_set(info, key, value) || moved;
  };
  tell("name", r.setting("name"));
  if (const int rate = setting_number(r, "rate", 0); rate > 0)
    tell("rate", std::to_string(std::max(rate, 1000)));
  G::tell_info(r, tell);
  // And every user info setting the player made, a mod's own keys among them.
  if (r.made_user_info)
    for (const auto& [key, value] : r.made_user_info()) tell(key.c_str(), value);
  if (moved) ge::gen3::client_set_info(end, info);
  // And what the end itself reads: the packets a second and the drawn time's nudge. An unset
  // setting leaves the end's own value.
  ge::gen3::ClientConfig& own = end.config;
  if (r.c2spps > 0) own.max_packets = r.c2spps;
  q.time_nudge_ms = std::clamp(setting_number(r, "cl_timenudge", 0), -30, 30);
  own.packet_repeats = std::clamp(setting_number(r, "cl_packetdup", own.packet_repeats), 0, 5);
  own.no_delta = setting_number(r, "cl_nodelta", own.no_delta ? 1 : 0) != 0;
  // The window's own `showpackets` is these games' two at their least; `showdrop` their drops.
  const bool packets = setting_number(r, "showpackets", 0) != 0;
  own.show_net = std::max(setting_number(r, "cl_shownet", 0), packets ? 1 : 0);
  own.show_send = packets || setting_number(r, "cl_showsend", 0) != 0;
  own.show_drop = setting_number(r, "showdrop", 0) != 0;
  if (const int seconds = setting_number(r, "cl_timeout", -1); seconds >= 0)
    own.timeout_ms = seconds == 0 ? 0x7fffffff : int32_t(std::min(seconds, 86400)) * 1000;
  G::settings(r, q);
  return moved;
}

// The game's client started over `r.transport` to `r.server` with the player's settings; `q` is
// the game's state made anew, what it keeps across joins put back (`Gen3Remote::join` null).
template <class G>
void gen3_remote_start(Remote& r, const JoinConfig& cfg) {
  using EG = typename G::End;
  typename G::State& q = G::state(r);
  q.join = std::make_unique<Gen3Join<EG>>();
  r.demo = client::Demo{};  // the last join's level left behind
  G::read_begin(r.demo);
  q.voice.wanted = cfg.voice;
  if (r.told) r.told("cl_currentserveraddress", ge::net::to_string(r.server));
  const auto clock = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
  ge::gen3::ClientConfig cc;
  cc.qport = uint16_t(clock ^ (clock >> 16));
  if (const int asked = gen3_remote_detail::setting_number(r, "net_qport", 0);
      asked > 0 && asked < 65536)
    cc.qport = uint16_t(asked);  // net_qport: the player's own number
  cc.info = G::user_info(r, cfg);
  // The ruleset kept, as every game of ours tells its server (classic/rulesets.hpp).
  if (!cfg.ruleset.empty() && cfg.ruleset != "default")
    ge::gen3::packet_info_set(cc.info, ge::classic::ruleset_info_key(true), cfg.ruleset);
  // The window's packs as they are when a level is told: a game started straight onto a server
  // joins before its files are open and handed over, and would prove to a server that checks them
  // that it has none.
  cc.prove_later = true;  // once nothing the level needs is left to fetch (gen3_ask_packs)
  cc.packs_for = [&r](std::string_view, ge::gen3::PackList& packs) {
    if (r.packs_from == nullptr) return;
    packs.packs = ge::gen3::packs_mounted(G::kPacks, *r.packs_from);
    ge::gen3::packs_want(packs.packs, *r.packs_from, "");
  };
  // Through forwarders (`cl_proxyaddr`): the shared connect made the first hop the address and
  // put the rest of the route, the server last, in `prx`.
  std::vector<ge::net::Address> rest;
  std::string route_error;
  if (!cfg.prx.empty() && ge::forward::parse_route(cfg.prx, rest, route_error) && !rest.empty()) {
    std::vector<ge::net::Address> hops = {r.server};
    hops.insert(hops.end(), rest.begin(), rest.end() - 1);
    gen3_join_start_through(*q.join, *r.transport, cc, hops, rest.back(), true, clock | 1, 0);
  } else {
    gen3_join_start(*q.join, *r.transport, cc, r.server, true, clock | 1, 0);
    if (!cfg.prx.empty()) {
      q.join->failed = true;
      q.join->route_failed = "The route in cl_proxyaddr does not read: " + route_error;
    }
  }
  r.join_shown = [&r](client::JoinShown& shown) {
    typename G::State& now = G::state(r);
    return gen3_join_shown(now, now.join.get(), r.server_name, r.now_us, shown);
  };
  q.join->end.notes.push_back(r.server_name + " resolved to " + ge::net::to_string(r.server));
  (void)gen3_remote_settings<G>(r);      // the settings, before the connect carries the info
  ge::gen3::client_record(q.join->end);  // from the first game state on: what the window draws
  q.shared.stage = ClientStage::challenge;
  remote_record_restart(r);  // the level kept for `record`
  r.active = true;
  r.now_us = 0;
  r.owed_s = 0;
  r.levels = 0;
  r.drawn_level = 0;
  r.said = ClientStage::challenge;
  r.why.clear();
  r.map_nowhere.clear();
  q.sites.map_sources = cfg.map_sources;
  q.sites.web = cfg.web;
  r.world = nullptr;
  r.predicted = false;
  r.lerped = 0;
  r.ents_old.clear();
  r.ents_new.clear();
  r.players_old.clear();
  r.players_new.clear();
  r.frame_old_s = r.frame_new_s = -1;
  G::started(r, q);
}

// Its goodbye sent at once, and the end let go.
template <class G>
void gen3_remote_stop(Remote& r) {
  typename G::State& q = G::state(r);
  gen3_remote_detail::hold_files(G::kPacks, r, "", "");
  r.own_server = r.standing = false;
  r.join_shown = nullptr;
  G::stopped(r, q);
  if (!q.join) return;
  ge::gen3::client_disconnect(q.join->end, int32_t(r.now_us / 1000));
  gen3_join_flush(*q.join, r.now_us);
  q.join.reset();
}

// One window frame of `wall_s` s (remote.hpp's `remote_step` for a server of the game).
template <class G>
RemoteStep gen3_remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  namespace d = gen3_remote_detail;
  using Stage = ge::gen3::ClientStage;
  typename G::State& q = G::state(r);
  auto& end = q.join->end;
  d::hold_program<G>(r, q);
  if (const int key = std::exchange(r.hands.impulse, std::uint8_t{0});
      key != 0 && end.snapshots != 0)
    G::weapon_key(r, q, key);

  d::run_clock(r, wall_s);
  const int32_t now_ms = int32_t(r.now_us / 1000);
  gen3_join_frame(*q.join, r.now_us);
  d::note_snapshot<G>(r, q, now_ms, said);
  d::stand_with_menu<G>(r, q);
  if (end.stage == Stage::active) G::playing(r, q, wall_s);
  if (r.standing) {
    q.snapshot_ms = now_ms;
    end.last_packet_ms = now_ms;
  }
  q.snapshot_age_ms = q.snapshots_seen > 0 ? now_ms - q.snapshot_ms : -1;
  d::speak<G>(r, q);
  d::send_move<G>(r, q, now_ms);
  gen3_join_flush(*q.join, r.now_us);
  // `activeAction`: a command line run once, on the first frame the player is in the level.
  if (end.stage == Stage::active && !q.in_level) {
    q.in_level = true;
    if (const std::string act = d::setting_text(r, "activeaction"); !act.empty()) {
      r.own_run.push_back(act);
      if (r.told) r.told("activeaction", "");
    }
  }

  for (std::string& line : std::exchange(end.notes, {})) said.push_back(std::move(line));
  Gen3Over over;
  d::take_events<G>(r, q, over, said);
  G::told(r, q);
  const std::string& system = end.stream.game.strings[size_t(ge::gen3::kCsSystemInfo)];
  if (q.repo.state == ge::shooter::MapRepoState::running && gen3_repo_step(r, q, said) &&
      !over.gone)
    gen3_ask_packs(G::kPacks, r, q, end, system, over, said);
  if (q.sites.fetch.state == ge::shooter::MapRepoState::running && !over.gone)
    if (const SitesStep sites = gen3_sites_step(G::kPacks, r, q.sites, system, said);
        sites != SitesStep::waiting)
      gen3_sites_over(G::kPacks, r, q, end, system, sites == SitesStep::came, over, said);
  gen3_tell_fetch(r, q, end);
  // The map repositories the server names, for the settings page's map row (remote_sheet.hpp).
  r.sheet.map_repo_told = ge::gen3::packet_info_value(system, "sv_mapRepo");
  remote_sheet_repo_step(r.sheet, double(r.now_us) * 1e-6);
  if (over.gone && end.stage != Stage::idle) {
    ge::gen3::client_disconnect(end, now_ms);
    gen3_join_flush(*q.join, r.now_us);
  }
  if (!q.join->route_failed.empty()) {
    over.dropped = q.join->route_failed;
    over.gone = true;
    over.banner = false;
  }
  if (q.join->failed) over.gone = true;
  if (!over.gone) d::tell_waiting(r, *q.join, over.refused, said);
  if (d::tell_stage<G>(r, q, over, said)) {
    remote_disconnect(r);
    return RemoteStep::dropped;
  }

  client::DemoState& st = r.demo.state;
  st.prints.clear();
  st.effects.clear();
  st.started.clear();
  st.stopped.clear();
  st.voice.clear();
  // The level waits for its map or its packs: nothing of it is read yet.
  if (!q.fetching.empty() || q.repo.state == ge::shooter::MapRepoState::running ||
      q.sites.fetch.state == ge::shooter::MapRepoState::running) {
    end.recording.bytes.clear();
    end.recording.state_at = -1;
    return RemoteStep::waiting;
  }
  r.demo.before_entry = G::kEntersLoaded && r.enters_loaded;
  const bool fresh = d::read_kept<G>(r, q, said);
  for (const std::string& line : std::exchange(r.demo.stuffed, {})) G::stuffed(r, q, line);
  std::erase_if(st.voice, [](const client::DemoVoice& v) { return v.own; });
  const double now_s = double(r.now_us) * 1e-6 + r.owed_s;
  client::drop_ignored_chat(r.ignore, st);  // the ignore lists (client/chat/chat_ignore.hpp)
  remote_fair_step(r, st.prints, now_s);    // f_ruleset answered (remote_rulesets.hpp)
  if (fresh) {
    q.frames++;
    gen3_keep_snapshot(r, q, st, now_s, end.stage == Stage::primed);
  }
  if (q.view_new) st.module_view = q.view_new;  // as read, until it is drawn between below
  // The drawn view: the hands' angles and the turn the server holds for the player.
  if (!st.intermission && end.stream.newest.valid)
    st.angles = r.view + (r.held_turn = G::turn(end.stream.newest.player));
  if (st.map.empty()) return RemoteStep::waiting;
  if (st.levels != r.levels) {
    if (!fresh) return RemoteStep::waiting;
    r.levels = st.levels;
    return RemoteStep::new_level;
  }
  d::draw_between<G>(r, q, now_s, said);
  if (fresh) q.kick_told = st.kick;  // the snapshot's own, for a frame not run ahead
  r.predicted = false;
  r.predicted = G::ahead(r, q, fresh, wall_s, said);
  gen3_ease_kick(q, st, r.predicted, now_s);
  return fresh || r.predicted ? RemoteStep::frame : RemoteStep::waiting;
}

}  // namespace shooters_edge::net
