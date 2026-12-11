// Quake III Arena's recording read into the shared demo state (q3_demo_play.hpp).
//
// ge:summary Quake III Arena's recording into the shared demo state: frames, lists, entities, lines
// ge:keywords q3 demo dm_68 next_q3 playback demo-state scores entity-event general-sound
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include "shooters_edge/q3/client/q3_demo_play.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/q3/client/q3_announcer.hpp"
#include "shooters_edge/q3/client/q3_cvars.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_effects.hpp"
#include "shooters_edge/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/q3/client/q3_hosted_sounds.hpp"
#include "shooters_edge/q3/client/q3_hud_feed.hpp"
#include "shooters_edge/q3/client/q3_obituary.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_held.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/defs/q3_view.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"

namespace shooters_edge::client {

extern const ClientModule q3_client_module;  // q3_module.cpp

namespace {

namespace gc = ge::classic;
using gc::protocol::info_get;

constexpr size_t kSlots = 32;        // the shared state's players
constexpr int32_t kPainGapMs = 500;  // between one player's cries of pain
constexpr size_t kAheadKept = 16;    // the player's own events heard ahead that are remembered
constexpr float kMuzzleAhead = 14;   // a bullet's tracer starts this far ahead of the eye
constexpr float kStandingEye = 26, kCrouchedEye = 12;  // another's eye over its place
constexpr int kWorldEntity = gc::kQ3MaxEntities - 2;   // a sound of no one's

struct Play final : DemoModuleState {
  Q3DemoReader reader;  // `reader.file` is set from the demo's bytes at each read
  // A mod's own client game draws this stream: its sounds are heard, ours for events and the
  // announcer are not (q3_hosted_sounds.hpp).
  bool hosted = false;
  std::string long_string;  // a long config string's pieces so far
  // The swaps the server told by word (`remapShader from to time`), in the shader state's form,
  // drawn after the shader state's own.
  std::string said_swaps;
  // Each entity's event as last seen (0: none, or the entity was out of the snapshot), so an
  // event is acted on once.
  std::array<int32_t, gc::kQ3MaxEntities> event = {};
  // When each speaker that sounds by itself sounds next (game time, ms; 0: when first seen).
  std::array<int32_t, gc::kQ3MaxEntities> speaker_next = {};
  // What the game's own view carries from frame to frame: the last scores, the last death.
  std::vector<Q3ScoreLine> scores;
  int32_t team_scores[2] = {};
  int32_t killer = -1, killed_at = 0;
  // The player's own events heard so far (the state's count of them, the event put on from
  // outside), and when each player last cried out in pain.
  int32_t own_events = 0, own_outside = 0;
  // Those of them heard ahead of the server, by their count (`kAheadKept` of them), and the
  // count past the last of them.
  std::array<int32_t, kAheadKept> ahead = {};
  int32_t ahead_to = 0;
  // The watched player's last hard landing: when (0 never) and how far it dips the view.
  int32_t landed = 0;
  float land_dip = 0;
  // The eye's glides: a crouch's change of height as the snapshots show it, and the run ahead's
  // own step up and change of height (when each began, 0 never, and how far).
  int32_t ducked = 0, ducked_ahead = 0, stepped = 0;
  float duck_change = 0, duck_change_ahead = 0, step_change = 0;
  int32_t height = 0, height_ahead = 0;  // the eye's height as last read
  bool height_read = false, height_ahead_read = false;
  // The last blow's kick on the view, and the state's count of blows as last read.
  gc::Q3Blow blow;
  int32_t damage_seen = 0;
  std::array<int32_t, gc::kQ3MaxClients> pained = {};
  // Each player firing (a held beam) as of the last frame read: a lightning gun's shot is heard
  // only when its firing starts.
  std::array<bool, gc::kQ3MaxClients> firing = {};
  // The announcer's: how the watched player (`stood_for`, -1 none yet) stood a frame ago, and
  // what has been said this level.
  Q3Standing stood;
  int32_t stood_for = -1;
  Q3Announced announced;
  Q3CountDown count_down;
  // The warnings' (`warn`): the watched player's ammunition (q3_ammo_warning) and the game time
  // as of the last frame, -1 before one.
  int32_t ammo_warning = 0;
  int32_t warned_at = -1;
  int32_t fights = 0;  // the match restarted in place without a warm-up: "FIGHT!" this many times
  Q3AnnouncerLine line;
  std::vector<Q3LiveEffect> effects;                // what events left to be seen, while each lives
  std::array<int32_t, gc::kQ3MaxEntities> fired{};  // ms: when its weapon last fired; 0 never
  std::array<int32_t, gc::kQ3MaxEntities> healed{};  // ms: when it last used a medkit; 0 never
  // The `fired` a scene has shown new, and that scene's clock.
  std::array<int32_t, gc::kQ3MaxEntities> flashed{}, flashed_at{};
  std::array<int32_t, gc::kQ3MaxEntities> returned{};  // ms: when an item came back; 0 never
  // Overload's obelisks: when each was first seen destroyed (0: standing), and whether the sound
  // of its coming back has been heard since.
  std::array<int32_t, gc::kQ3MaxEntities> base_down{};
  std::array<bool, gc::kQ3MaxEntities> base_rung{};
  bool forced = false;      // the figures were last written as `cg_forceModel` has them
  bool level_shot = false;  // the level's picture is taken next: no HUD till another level
  // The team's lines said so far, and the last few of them (line n at n's place in the ring).
  int32_t team_said = 0;
  std::array<std::string, kQ3TeamSaidKept> team_lines;
  std::vector<Q3TeamMate> mates;  // as the last `tinfo` told
  std::unique_ptr<DemoModuleState> clone() const override { return std::make_unique<Play>(*this); }
};

Play* play_of(Demo& d) { return static_cast<Play*>(d.module_state.state.get()); }

// A sound the server lists, as the window's sound list holds it: under the sound folder.
std::string listed_sound(std::string_view name) {
  if (name.starts_with("sound/")) name.remove_prefix(6);
  return std::string(name);
}

// A hum's place in the level's sound list: the hums follow the sounds the server names, in the
// order `q3_hums` gives them. 0: no hum.
int hum_index(std::string_view name) {
  if (name.empty()) return 0;
  const std::span<const std::string_view> hums = q3_hums();
  for (size_t i = 0; i < hums.size(); i++)
    if (hums[i] == name) return kQ3NamedSounds + int(i);
  return 0;
}

int model_index(DemoState& s, std::string_view name) {
  if (name.empty()) return 0;
  // The named models first hold the low indexes; what is appended comes after them.
  for (size_t i = size_t(kQ3NamedModels); i < s.models.size(); i++)
    if (s.models[i] == name) return int(i);
  s.models.emplace_back(name);
  return int(s.models.size() - 1);
}

const char* team_name(int team) {
  switch (team) {
    case gc::kQ3TeamRed:
      return "red";
    case gc::kQ3TeamBlue:
      return "blue";
    default:
      return "";
  }
}

// A server setting the level stated, by its name in any case ("" when not stated).
std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [name, value] : s.serverinfo) {
    if (name.size() == key.size() &&
        std::equal(name.begin(), name.end(), key.begin(),
                   [](char a, char b) { return (a | 0x20) == (b | 0x20); })) {
      return value;
    }
  }
  return {};
}

// A slot's whole figure (q3_figure_key): its body and skin, its head and the head's skin, and in a
// team game its side and the name of its team, which the server states for each side.
std::string figure_key(const DemoState& s, size_t slot, std::string_view body,
                       std::string_view head) {
  namespace cc = gc::content;
  cc::Q3FigureAsk ask;
  const auto split = [](std::string_view both, std::string& name, std::string& skin) {
    const size_t slash = both.find('/');
    name = std::string(both.substr(0, slash));
    skin = slash == std::string_view::npos ? "default" : std::string(both.substr(slash + 1));
  };
  split(body, ask.model, ask.skin);
  split(head, ask.head_model, ask.head_skin);
  if (net::q3_number(stated(s, "g_gametype")) >= gc::kQ3GameTeam) {
    const bool blue = s.teams[slot] == "blue";
    ask.side = blue ? cc::Q3Side::blue : cc::Q3Side::red;
    ask.team = stated(s, blue ? "g_blueteam" : "g_redteam");
  }
  return cc::q3_figure_key(ask);
}

void read_player(DemoState& s, size_t slot, const std::string& info) {
  s.names[slot] = info_get(info, "n");
  const int team = net::q3_number(info_get(info, "t"));
  s.teams[slot] = team_name(team);
  s.spectator[slot] = !info.empty() && team == gc::kQ3TeamSpectator;
  const std::string look = info_get(info, "model");
  const size_t slash = look.find('/');
  s.figures[slot] = look.substr(0, slash);
  s.skins[slot] = slash == std::string::npos ? std::string() : look.substr(slash + 1);
  s.figure_keys[slot] =
      info.empty() ? std::string() : figure_key(s, slot, look, info_get(info, "hmodel"));
  s.top[slot] = net::q3_number(info_get(info, "c1"));
  s.bottom[slot] = net::q3_number(info_get(info, "c2"));
}

// `cg_forceModel`: every player worn as one figure, so no other figure need be read. In a team
// game that is the game's team figure in the skin each player's own look names (his team's); else
// the watched player's own figure and skin. Off again, each wears his own.
void wear_figures(DemoState& s, Play& p) {
  const bool force = q3_force_figures();
  if (!force && !p.forced) return;
  p.forced = force;
  const std::vector<std::string>& told = p.reader.stream.game.strings;
  const auto look_of = [&told](size_t slot, const char* key = "model") {
    return info_get(told[size_t(kQ3CsPlayers) + slot], key);
  };
  const bool teams =
      net::q3_number(info_get(told[size_t(net::kQ3CsServerInfo)], "g_gametype")) >= gc::kQ3GameTeam;
  const size_t own = size_t(p.reader.stream.game.client);
  const std::string own_look = own < kSlots ? look_of(own) : std::string();
  const std::string own_head = own < kSlots ? look_of(own, "hmodel") : std::string();
  // A look's skin: what follows the slash ("": none).
  const auto skin_of = [](const std::string& look) {
    const size_t slash = look.find('/');
    return slash == std::string::npos ? std::string() : look.substr(slash + 1);
  };
  // A name with its skin, when there is one.
  const auto look_with = [](std::string name, const std::string& skin) {
    if (!skin.empty()) name.append("/").append(skin);
    return name;
  };
  for (size_t slot = 0; slot < kSlots; slot++) {
    if (s.names[slot].empty()) continue;
    const std::string look = look_of(slot);
    std::string figure = look.substr(0, look.find('/'));
    std::string skin = skin_of(look);
    std::string head = look_of(slot, "hmodel");
    if (force && teams) {  // the team figure, each part in the skin the player's own look names
      figure = "sarge";
      const std::string head_skin = skin_of(head);
      head = look_with(figure, head_skin);
    } else if (force) {
      figure = own_look.substr(0, own_look.find('/'));
      skin = skin_of(own_look);
      head = own_head;
    }
    s.figures[slot] = figure;
    s.skins[slot] = skin;
    s.figure_keys[slot] = figure_key(s, slot, look_with(figure, skin), head);
  }
}

void read_server_info(DemoState& s, const std::string& info) {
  s.serverinfo.clear();
  for (size_t at = 0; at < info.size() && info[at] == '\\';) {
    const size_t key_end = info.find('\\', at + 1);
    if (key_end == std::string::npos) break;
    size_t value_end = info.find('\\', key_end + 1);
    if (value_end == std::string::npos) value_end = info.size();
    s.serverinfo.emplace_back(info.substr(at + 1, key_end - at - 1),
                              info.substr(key_end + 1, value_end - key_end - 1));
    at = value_end;
  }
  s.map = info_get(info, "mapname");
}

// A level's start: everything of the last one let go, the lists read off the config strings.
void new_level(Demo& d, Play& p) {
  DemoState& s = d.state;
  const net::Q3GameState& g = p.reader.stream.game;
  s.levels++;
  s.title = g.strings[size_t(kQ3CsMessage)];
  s.cdname = g.strings[size_t(kQ3CsMusic)];  // its music line: an intro and a loop
  read_server_info(s, g.strings[size_t(net::kQ3CsServerInfo)]);
  s.models.assign(size_t(kQ3NamedModels), std::string());
  s.sounds.assign(size_t(kQ3NamedSounds), std::string());
  for (int i = 1; i < kQ3NamedModels; i++)
    s.models[size_t(i)] = g.strings[size_t(kQ3CsModels) + size_t(i)];
  for (int i = 1; i < kQ3NamedSounds; i++)
    s.sounds[size_t(i)] = listed_sound(g.strings[size_t(kQ3CsSounds) + size_t(i)]);
  for (const std::string_view hum : q3_hums()) s.sounds.emplace_back(hum);
  p.stood_for = -1;
  p.level_shot = false;
  p.announced = {};
  p.count_down = {};
  p.line = {};
  for (size_t i = 0; i < kSlots; i++) read_player(s, i, g.strings[size_t(kQ3CsPlayers) + i]);
  s.entities.assign(size_t(gc::kQ3MaxEntities), DemoEntity{});
  s.players.assign(kSlots, DemoEntity{});
  s.frags.fill(0);
  s.ping.fill(0);
  s.player = g.client;
  s.intermission = false;
  s.centre.clear();
  p.event.fill(0);
  p.effects.clear();
  p.returned.fill(0);
  p.long_string.clear();
  p.scores.clear();
  p.team_scores[0] = p.team_scores[1] = 0;
  p.killer = -1, p.killed_at = 0;
  // What the level stood with is listed now, so the list grows no more when a door or an item
  // first comes into sight (a longer list has the window read its world again).
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  for (const net::Q3EntityState& b : g.baselines) {
    if (b.solid == kQ3SolidBrush && b.model > 0) model_index(s, "*" + std::to_string(b.model));
    if (b.type != gc::kQ3KindItem || b.model <= 0 || size_t(b.model) >= items.size()) continue;
    for (const auto& model : items[size_t(b.model)].models) model_index(s, model);
  }
}

// The scores a server sends when asked: a count, the two teams' scores, then fourteen numbers a
// player, the first three his slot, score and ping.
void read_scores(DemoState& s, Play& p, const std::vector<std::string>& words) {
  const int count = words.size() > 1 ? net::q3_number(words[1]) : 0;
  const auto word = [&](size_t at) { return at < words.size() ? net::q3_number(words[at]) : 0; };
  p.team_scores[0] = word(2);
  p.team_scores[1] = word(3);
  p.scores.clear();
  for (int i = 0; i < count && i < 64; i++) {
    const size_t at = size_t(i) * 14 + 4;
    if (at + 2 >= words.size()) break;
    const int slot = word(at);
    if (slot < 0 || slot >= 64) continue;
    p.scores.push_back({slot, word(at + 1), word(at + 2), word(at + 3), word(at + 5)});
    if (size_t(slot) >= kSlots) continue;
    s.frags[size_t(slot)] = word(at + 1);
    s.ping[size_t(slot)] = word(at + 2);
  }
}

// The team mates the server tells of: a count, then six numbers a mate. A short line keeps the
// mates it holds whole.
void read_mates(Play& p, const std::vector<std::string>& words) {
  const auto number = [&words](size_t i) {
    return i < words.size() ? int32_t(net::q3_number(words[i])) : 0;
  };
  const size_t told = size_t(std::clamp(number(1), 0, int32_t(kQ3TeamMatesMost)));
  p.mates.clear();
  for (size_t i = 0; i < told && 2 + i * 6 + 5 < words.size(); ++i) {
    const size_t at = 2 + i * 6;
    const int32_t client = number(at);
    if (client < 0 || client >= gc::kQ3MaxClients) continue;
    p.mates.push_back(
        {client, number(at + 1), number(at + 2), number(at + 3), number(at + 4), number(at + 5)});
  }
}

// The match starts again in place: what the last one left on the walls and in the air is gone,
// the announcer may warn of the limits again, and with no warm-up to come it is fought at once.
void restart(DemoState& s, Play& p) {
  p.effects.clear();
  p.announced = {};
  const net::Q3GameState& g = p.reader.stream.game;
  if (net::q3_number(g.strings[size_t(kQ3CsWarmUp)]) != 0) return;
  ++p.fights;
  if (p.hosted) return;  // the mod's client game calls it itself
  DemoSound fight;
  fight.entity = g.client;
  fight.origin = s.eye;
  fight.attenuation = 0.0f;
  fight.channel = kQ3ChanAnnouncer;
  fight.name = "feedback/fight.wav";
  s.started.push_back(fight);
}

// Which of a team vote's two string sets the recording's player reads: 0 red's, 1 blue's, -1
// none (off a team, or watching).
int own_vote_side(const net::Q3GameState& g) {
  if (g.client < 0 || g.client >= 64) return -1;  // the players' strings
  const int team =
      net::q3_number(info_get(g.strings[size_t(kQ3CsPlayers) + size_t(g.client)], "t"));
  return team == gc::kQ3TeamRed ? 0 : team == gc::kQ3TeamBlue ? 1 : -1;
}

// A vote's line beeps each time its time or one of its counts changes while it stands; a team's
// only for its own players.
bool vote_beeps(const net::Q3GameState& g, int index) {
  int since = -1;
  if (index == kQ3CsVoteTime || index == kQ3CsVoteYes || index == kQ3CsVoteNo)
    since = kQ3CsVoteTime;
  else if (const int side = own_vote_side(g); side >= 0)
    for (const int first : {kQ3CsTeamVoteTime, kQ3CsTeamVoteYes, kQ3CsTeamVoteNo})
      if (index == first + side) since = kQ3CsTeamVoteTime + side;
  return since >= 0 && net::q3_number(g.strings[size_t(since)]) != 0;
}

// The words a server sends the client game, its own and the connection's (a long string's pieces
// on their way); any other is told as unknown. Those read nowhere yet are still the game's words.
bool known_word(std::string_view word) {
  constexpr std::string_view kWords[] = {
      "print",      "chat",        "tchat",    "cp",          "cs",          "scores",
      "tinfo",      "map_restart", "postgame", "remapShader", "loaddefered", "clientLevelShot",
      "disconnect", "bcs0",        "bcs1",     "bcs2"};
  return std::ranges::find(kWords, word) != std::end(kWords);
}

void take_command(Demo& d, Play& p, std::string text) {
  DemoState& s = d.state;
  const int index = net::q3_take_string_command(p.reader.stream.game, p.long_string, text);
  if (index >= 0) {
    const std::string& value = p.reader.stream.game.strings[size_t(index)];
    if (index == net::kQ3CsServerInfo) read_server_info(s, value);
    if (index == kQ3CsMessage) s.title = value;
    if (index == kQ3CsMusic) s.cdname = value;
    if (index > kQ3CsModels && index < kQ3CsModels + kQ3NamedModels)
      s.models[size_t(index - kQ3CsModels)] = value;
    if (index > kQ3CsSounds && index < kQ3CsSounds + kQ3NamedSounds)
      s.sounds[size_t(index - kQ3CsSounds)] = listed_sound(value);
    if (index >= kQ3CsPlayers && size_t(index - kQ3CsPlayers) < kSlots)
      read_player(s, size_t(index - kQ3CsPlayers), value);
    // The mod's client game beeps for itself.
    if (!p.hosted && vote_beeps(p.reader.stream.game, index)) {
      DemoSound beep;
      beep.entity = p.reader.stream.game.client;
      beep.origin = s.eye;
      beep.attenuation = 0.0f;
      beep.channel = kQ3ChanLocal;
      beep.name = "player/talk.wav";
      s.started.push_back(beep);
    }
    return;
  }
  std::vector<std::string> words;
  net::q3_words(text, words);
  if (words.empty()) return;
  const std::string rest = words.size() > 1 ? words[1] : std::string();
  if (words[0] == "print")
    s.prints.push_back({2, rest});
  else if (words[0] == "tchat" || (words[0] == "chat" && !q3_play_switches().team_chats_only))
    s.prints.push_back({3, rest + "\n"});
  if (words[0] == "tchat")
    p.team_lines[size_t(p.team_said++ % kQ3TeamSaidKept)] = rest;
  else if (words[0] == "cp")
    s.centre = rest;
  else if (words[0] == "scores")
    read_scores(s, p, words);
  else if (words[0] == "tinfo")
    read_mates(p, words);
  else if (words[0] == "map_restart")
    restart(s, p);
  else if (words[0] == "clientLevelShot")
    p.level_shot = true;
  else if (words[0] == "remapShader" && words.size() == 4)
    p.said_swaps += words[1] + "=" + words[2] + ":" + words[3] + "@";
  else if (words[0] == "postgame")  // the single-player report, for the window's console
    d.stuffed.push_back(text);
  else if (!p.hosted && !known_word(words[0]))
    s.prints.push_back({2, "Unknown client game command: " + words[0] + "\n"});
}

// A sound's file kept for as long as the program runs, so a started sound may name it. Two
// recordings may be read at once (a server's hot spot worker beside a viewer), so the set is
// locked; a name's place in it never moves.
const char* kept_name(std::string name) {
  static std::mutex lock;
  static std::set<std::string, std::less<>> names;
  const std::lock_guard<std::mutex> hold(lock);
  return names.insert(std::move(name)).first->c_str();
}

// A death's means in the hot spot file's words, in the means' own order: a weapon's word (its
// blast the same as its shot), what the map did, the victim's own doing; "world" for the rest.
constexpr const char* kMeansWord[] = {
    "world", "sg",    "gauntlet", "mg",    "gl",       "gl",    "rl",
    "rl",    "pg",    "pg",       "rg",    "lg",       "bfg",   "bfg",
    "water", "slime", "lava",     "world", "telefrag", "world", "self",
};
static_assert(gc::kQ3MeansSuicide + 1 == std::size(kMeansWord) && gc::kQ3MeansShotgun == 1 &&
              gc::kQ3MeansLava == 16 && gc::kQ3MeansTelefrag == 18);

const char* means_word(int32_t means) {
  return means >= 0 && size_t(means) < std::size(kMeansWord) ? kMeansWord[means] : "world";
}

// A death told: its line for the console (and so the frag feed), and "You fragged ..." centred
// for the watched player when they did it to another.
void tell_death(DemoState& s, const Play& p, const gc::Q3PlayerState& me,
                const net::Q3EntityState& e) {
  const int32_t victim = e.other_entity, killer = e.other_entity2;
  if (victim < 0 || size_t(victim) >= kSlots) return;
  const bool by_player = killer >= 0 && size_t(killer) < kSlots;
  const std::string& name = s.names[size_t(victim)];
  // The figure's voice words a death by one's own weapon.
  s.prints.push_back(
      {1, q3_death_line(e.event_parm, name.empty() ? "noname" : name,
                        by_player ? std::string_view(s.names[size_t(killer)]) : "",
                        killer == victim, q3_figure_voice(s.figures[size_t(victim)])) +
              "\n"});
  if (!by_player || killer != me.client || killer == victim) return;
  const std::vector<std::string>& told = p.reader.stream.game.strings;
  const bool teams =
      net::q3_number(info_get(told[size_t(net::kQ3CsServerInfo)], "g_gametype")) >= gc::kQ3GameTeam;
  constexpr int kTied = 0x4000;  // the place's bit that says it is shared
  s.centre = q3_fragged_line(name, teams, me.persistant[gc::kQ3PersRank] & ~kTied,
                             (me.persistant[gc::kQ3PersRank] & kTied) != 0,
                             me.persistant[gc::kQ3PersScore]);
}

// What happened to an entity, or to the watched player, this frame.
struct Happened {
  int32_t entity = 0;  // who carries it
  int32_t event = 0, parm = 0;
  int32_t weapon = 0;
  bool quad = false;
  int32_t voice = -1;  // the player whose voice it speaks with (-1: nobody's)
  bool own = false;    // the watched player's own, off their state
  ge::shooter::Vec3f at;
};

// Each event's name for the debugging print, by its number (`Q3Event`'s order).
constexpr std::array<std::string_view, size_t(gc::kQ3EventCount)> kEventWords = [] {
  std::array<std::string_view, size_t(gc::kQ3EventCount)> w{};
  const auto name = [&w](gc::Q3Event e, std::string_view word) { w[size_t(e)] = word; };
  name(gc::kQ3EvNone, "nothing");
  name(gc::kQ3EvFootstep, "footstep");
  name(gc::kQ3EvFootstepMetal, "footstep on metal");
  name(gc::kQ3EvFootSplash, "foot splash");
  name(gc::kQ3EvFootWade, "foot wade");
  name(gc::kQ3EvSwim, "swim stroke");
  name(gc::kQ3EvStep4, "step up 4");
  name(gc::kQ3EvStep8, "step up 8");
  name(gc::kQ3EvStep12, "step up 12");
  name(gc::kQ3EvStep16, "step up 16");
  name(gc::kQ3EvFallShort, "short fall");
  name(gc::kQ3EvFallMedium, "medium fall");
  name(gc::kQ3EvFallFar, "far fall");
  name(gc::kQ3EvJumpPad, "jump pad");
  name(gc::kQ3EvJump, "jump");
  name(gc::kQ3EvWaterTouch, "feet in water");
  name(gc::kQ3EvWaterLeave, "feet out of water");
  name(gc::kQ3EvWaterUnder, "head under water");
  name(gc::kQ3EvWaterClear, "head out of water");
  name(gc::kQ3EvItemPickup, "item picked up");
  name(gc::kQ3EvGlobalItemPickup, "item picked up, heard by all");
  name(gc::kQ3EvNoAmmo, "out of ammo");
  name(gc::kQ3EvChangeWeapon, "weapon changed");
  name(gc::kQ3EvFireWeapon, "weapon fired");
  for (int32_t i = 0; i <= 15; ++i) w[size_t(gc::kQ3EvUseItem0) + size_t(i)] = "held item used";
  name(gc::kQ3EvItemRespawn, "item back");
  name(gc::kQ3EvItemPop, "item popped");
  name(gc::kQ3EvPlayerTeleportIn, "teleported in");
  name(gc::kQ3EvPlayerTeleportOut, "teleported out");
  name(gc::kQ3EvGrenadeBounce, "grenade bounced");
  name(gc::kQ3EvGeneralSound, "sound");
  name(gc::kQ3EvGlobalSound, "sound heard by all");
  name(gc::kQ3EvGlobalTeamSound, "team call");
  name(gc::kQ3EvBulletHitFlesh, "bullet hit a body");
  name(gc::kQ3EvBulletHitWall, "bullet hit a wall");
  name(gc::kQ3EvMissileHit, "missile hit a body");
  name(gc::kQ3EvMissileMiss, "missile hit a wall");
  name(gc::kQ3EvMissileMissMetal, "missile hit metal");
  name(gc::kQ3EvRailTrail, "rail");
  name(gc::kQ3EvShotgun, "shotgun blast");
  name(gc::kQ3EvBullet, "bullet");
  name(gc::kQ3EvPain, "pain");
  name(gc::kQ3EvDeath1, "death 1");
  name(gc::kQ3EvDeath2, "death 2");
  name(gc::kQ3EvDeath3, "death 3");
  name(gc::kQ3EvObituary, "obituary");
  name(gc::kQ3EvPowerupQuad, "quad hit");
  name(gc::kQ3EvPowerupBattleSuit, "battle suit hit");
  name(gc::kQ3EvPowerupRegeneration, "regeneration");
  name(gc::kQ3EvGibPlayer, "gibbed");
  name(gc::kQ3EvScorePlum, "score plum");
  name(gc::kQ3EvProximityMineStick, "mine stuck");
  name(gc::kQ3EvProximityMineTrigger, "mine set off");
  name(gc::kQ3EvKamikaze, "kamikaze");
  name(gc::kQ3EvObeliskExplode, "obelisk blown up");
  name(gc::kQ3EvObeliskPain, "obelisk hit");
  name(gc::kQ3EvInvulnerabilityImpact, "invulnerability hit");
  name(gc::kQ3EvJuiced, "juiced");
  name(gc::kQ3EvLightningBolt, "lightning bolt");
  name(gc::kQ3EvDebugLine, "debug line");
  name(gc::kQ3EvStopLoopingSound, "loop stopped");
  name(gc::kQ3EvTaunt, "taunt");
  name(gc::kQ3EvTauntYes, "taunt: yes");
  name(gc::kQ3EvTauntNo, "taunt: no");
  name(gc::kQ3EvTauntFollowMe, "taunt: follow me");
  name(gc::kQ3EvTauntGetFlag, "taunt: get the flag");
  name(gc::kQ3EvTauntGuardBase, "taunt: guard the base");
  name(gc::kQ3EvTauntPatrol, "taunt: patrol");
  return w;
}();

// cg_debugevents: the event's line, `entity <n> event <n> <name>`.
std::string event_line(int32_t entity, int32_t event) {
  const std::string_view word = event >= 0 && event < gc::kQ3EventCount
                                    ? kEventWords[size_t(event)]
                                    : std::string_view("unknown");
  return "entity " + std::to_string(entity) + " event " + std::to_string(event) + " " +
         std::string(word) + "\n";
}

// An event new this frame: its sounds are started. The map's own by the sound list, the
// game's by the event (q3_event_sounds.hpp), a player's voice by the figure.
void take_event(DemoState& s, Play& p, const Happened& h, int32_t time) {
  if (h.event == int32_t(gc::kQ3EvUseItem0) + int32_t(gc::kQ3HoldMedkit) && h.entity >= 0 &&
      h.entity < gc::kQ3MaxEntities)
    p.healed[size_t(h.entity)] = time;
  if (h.event == gc::kQ3EvFireWeapon && h.entity >= 0 && h.entity < gc::kQ3MaxEntities) {
    p.fired[size_t(h.entity)] = time;  // the flash at its muzzle
    if (size_t(h.entity) < kSlots) s.fired[size_t(h.entity)] = s.time;
  }
  if (const float dip = gc::q3_fall_dip(h.event); h.own && dip != 0)
    p.landed = time, p.land_dip = dip;  // the watched player's view dips
  if (p.hosted) return;                 // the mod's client game starts its own
  if (q3_play_switches().debug_events) s.prints.push_back({2, event_line(h.entity, h.event)});
  if (!q3_play_switches().footsteps &&
      (h.event == gc::kQ3EvFootstep || h.event == gc::kQ3EvFootstepMetal ||
       h.event == gc::kQ3EvFootSplash || h.event == gc::kQ3EvFootWade || h.event == gc::kQ3EvSwim))
    return;  // steps and strokes not heard
  DemoSound sound;
  sound.entity = h.entity;
  sound.origin = h.at;
  if (h.event ==
      gc::kQ3EvGlobalTeamSound) {  // said on the announcer's line, by the listener's side
    const net::Q3PlayerState& me = p.reader.stream.newest.player;
    const std::string& info = p.reader.stream.game.strings[size_t(net::kQ3CsServerInfo)];
    Q3TeamCallAsk ask;
    ask.call = h.parm;
    ask.team = me.persistant[gc::kQ3PersTeam];
    ask.red_flag = me.powerups[gc::kQ3PowerRedFlag] != 0;
    ask.blue_flag = me.powerups[gc::kQ3PowerBlueFlag] != 0;
    ask.neutral_flag = me.powerups[gc::kQ3PowerNeutralFlag] != 0;
    ask.flags = net::q3_number(info_get(info, "g_gametype")) == gc::kQ3GameCaptureTheFlag;
    std::vector<Q3SoundCue> said, now;
    q3_team_call(ask, said);
    q3_speak(p.line, std::move(said), time, now);
    sound.entity = me.client;
    sound.origin = s.eye;
    sound.attenuation = 0.0f;
    for (const Q3SoundCue& cue : now) {
      sound.name = kept_name(cue.name);
      sound.channel = cue.channel;
      s.started.push_back(sound);
    }
    return;
  }
  if (h.event == gc::kQ3EvGeneralSound || h.event == gc::kQ3EvGlobalSound) {
    if (h.parm <= 0 || h.parm >= kQ3NamedSounds) return;
    sound.sound = h.parm;
    // A `*` name is said in a figure's own voice: the entity's when it is a player, else the
    // first player's.
    if (const std::string& named = s.sounds[size_t(h.parm)]; named.starts_with('*')) {
      const size_t speaker = h.entity >= 0 && h.entity < gc::kQ3MaxClients ? size_t(h.entity) : 0;
      sound.sound = 0;
      sound.name = kept_name(q3_voice_file(s.figures[speaker % kSlots], named));
    }
    sound.channel = h.event == gc::kQ3EvGlobalSound ? kQ3ChanAny : kQ3ChanVoice;
    sound.attenuation = h.event == gc::kQ3EvGlobalSound ? 0.0f : 1.0f;
    s.started.push_back(sound);
    return;
  }
  const bool voiced = h.voice >= 0 && h.voice < gc::kQ3MaxClients;
  // A far fall's cry is the last for a while: no cry of pain right after it.
  if (h.event == gc::kQ3EvFallFar && voiced) p.pained[size_t(h.voice)] = time;
  if (h.event == gc::kQ3EvPain && voiced) {  // at most two cries a second
    int32_t& last = p.pained[size_t(h.voice)];
    if (last != 0 && time >= last && time - last < kPainGapMs) return;
    last = time;
  }
  Q3SoundAsk ask;
  ask.event = h.event, ask.parm = h.parm, ask.weapon = h.weapon, ask.quad = h.quad;
  ask.held_beam = h.entity >= 0 && h.entity < gc::kQ3MaxClients && p.firing[size_t(h.entity)];
  // The chance: folded from the moment and the entity, the same on every playing.
  ask.roll = (uint32_t(time) * 2654435761u ^ uint32_t(h.entity) * 40503u ^ uint32_t(h.event)) >> 7;
  std::vector<Q3SoundCue> cues;
  q3_event_cues(ask, cues);
  for (const Q3SoundCue& cue : cues) {
    const bool voice = cue.name.starts_with('*');
    if (voice && !voiced) continue;
    sound.name =
        kept_name(voice ? q3_voice_file(s.figures[size_t(h.voice) % kSlots], cue.name) : cue.name);
    sound.channel = cue.channel;
    sound.entity = cue.from == Q3CueFrom::place ? 0 : h.entity;
    sound.attenuation = cue.from == Q3CueFrom::listener ? 0.0f : 1.0f;
    s.started.push_back(sound);
  }
}

// A level's speaker that sounds by itself (its `client` the spread, its `frame` the wait, both
// in tenths of a second; `event_parm` the sound): its sound again once the wait is up, the next
// wait spread either way by a chance folded from the moment and the speaker.
void speak(DemoState& s, Play& p, const net::Q3EntityState& e, const ge::shooter::Vec3f& at,
           int32_t time) {
  if (e.client == 0 || e.number < 0 || e.number >= gc::kQ3MaxEntities) return;
  constexpr int32_t kTenthMs = 100;
  int32_t& next = p.speaker_next[size_t(e.number)];
  const int32_t longest = (e.frame + std::abs(e.client)) * kTenthMs;
  if (next > time + longest) next = 0;  // the clock ran back: heard at once
  if (time < next) return;
  if (e.event_parm > 0 && e.event_parm < kQ3NamedSounds) {
    DemoSound sound;
    sound.entity = e.number;
    sound.origin = at;
    sound.sound = e.event_parm;
    sound.channel = kQ3ChanItem;
    s.started.push_back(sound);
  }
  const uint32_t roll = (uint32_t(time) * 2654435761u ^ uint32_t(e.number) * 40503u) >> 8;
  const double spread = double(roll % 2001u) / 1000.0 - 1.0;  // -1..1
  next = time + e.frame * kTenthMs + int32_t(double(e.client * kTenthMs) * spread);
}

// The watched player's own warnings: a click when the ammunition runs low or out (not when it
// comes back), and a beep at each of the last five whole seconds of every power held.
void warn(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  constexpr int32_t kBeepsMs = 5000;
  const int32_t before = std::exchange(p.warned_at, time);
  const int32_t was = p.ammo_warning;
  p.ammo_warning = q3_ammo_warning(me);
  if (p.hosted || before < 0) return;  // the mod's client game warns for itself
  DemoSound sound;
  sound.entity = me.client;
  sound.origin = {me.origin[0], me.origin[1], me.origin[2]};
  sound.attenuation = 0.0f;
  if (p.ammo_warning != 0 && p.ammo_warning != was) {
    sound.name = kept_name("weapons/noammo.wav");
    sound.channel = kQ3ChanLocal;
    s.started.push_back(sound);
  }
  for (const int32_t ends : me.powerups) {
    if (ends <= time || ends - time >= kBeepsMs || (ends - time) / 1000 == (ends - before) / 1000)
      continue;
    sound.name = kept_name("items/wearoff.wav");
    sound.channel = kQ3ChanItem;
    s.started.push_back(sound);
  }
}

// What the announcer says of the watched player this frame (q3_announcer.hpp), heard at their
// own head. A frame that watches someone new only notes how they stand.
void announce(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  Q3AnnounceAsk ask;
  for (size_t i = 0; i < ask.now.counts.size() && i < std::size(me.persistant); i++)
    ask.now.counts[i] = me.persistant[i];
  ask.now.flag = me.powerups[gc::kQ3PowerRedFlag] != 0 || me.powerups[gc::kQ3PowerBlueFlag] != 0 ||
                 me.powerups[gc::kQ3PowerNeutralFlag] != 0;
  ask.before = p.stood;
  const bool known = p.stood_for == me.client;
  p.stood = ask.now;
  p.stood_for = me.client;
  const std::vector<std::string>& words = p.reader.stream.game.strings;
  std::vector<Q3SoundCue> cues;
  q3_count_down(net::q3_number(words[size_t(kQ3CsWarmUp)]), time, p.count_down, cues);
  const std::string& info = words[size_t(net::kQ3CsServerInfo)];
  const int32_t game_type = net::q3_number(info_get(info, "g_gametype"));
  ask.teams = game_type >= gc::kQ3GameTeam;
  ask.flags = game_type >= gc::kQ3GameCaptureTheFlag;
  ask.warm_up = net::q3_number(words[size_t(kQ3CsWarmUp)]) != 0;
  ask.ending = s.intermission;
  ask.played_ms = time - net::q3_number(words[size_t(kQ3CsLevelStart)]);
  ask.time_limit = net::q3_number(info_get(info, "timelimit"));
  ask.frag_limit = net::q3_number(info_get(info, "fraglimit"));
  ask.top_score = net::q3_number(words[size_t(kQ3CsScores1)]);
  if (known) q3_announce(ask, p.announced, cues);
  std::vector<Q3SoundCue> fresh = std::move(cues);
  cues.clear();
  q3_speak(p.line, std::move(fresh), time, cues);
  if (p.hosted) return;  // the mod's client game speaks for itself
  DemoSound sound;
  sound.entity = me.client;
  sound.origin = {me.origin[0], me.origin[1], me.origin[2]};
  sound.attenuation = 0.0f;
  for (const Q3SoundCue& cue : cues) {
    sound.name = kept_name(cue.name);
    sound.channel = cue.channel;
    s.started.push_back(sound);
  }
}

// The watched player's own events: the state keeps the last two the move made, counted, and
// one put on it from outside; each is heard once.
void take_own_events(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  Happened h;
  h.entity = me.client;
  h.voice = me.client;
  h.own = true;
  h.weapon = me.weapon;
  h.quad = me.powerups[gc::kQ3PowerQuad] != 0;
  h.at = {me.origin[0], me.origin[1], me.origin[2]};
  if (me.external_event != 0 && me.external_event != p.own_outside) {
    h.event = me.external_event & ~gc::kQ3EventBits;
    h.parm = me.external_event_parm;
    take_event(s, p, h, time);
  }
  p.own_outside = me.external_event;
  // A count that fell is another life's or another player's: nothing of it is old news.
  if (me.event_sequence < p.own_events) {
    p.own_events = me.event_sequence;
    p.ahead_to = std::min(p.ahead_to, me.event_sequence);
  }
  const int32_t first = std::max(p.own_events, me.event_sequence - gc::kQ3MaxPlayerEvents);
  for (int32_t n = first; n < me.event_sequence; n++) {
    const auto slot = size_t(n & (gc::kQ3MaxPlayerEvents - 1));
    h.event = me.events[slot] & ~gc::kQ3EventBits;
    h.parm = me.event_parms[slot];
    const bool heard = n < p.ahead_to && p.ahead[size_t(n) % kAheadKept] == h.event;
    if (h.event != 0 && !heard) take_event(s, p, h, time);
  }
  p.own_events = me.event_sequence;
}

// The frame for the game's own HUD: the player's state and the match's words as they stand.
std::shared_ptr<Q3DemoView> own_view(const Play& p) {
  const net::Q3ServerStream& stream = p.reader.stream;
  auto view = std::make_shared<Q3DemoView>();
  view->scores = p.scores;
  view->red_score = p.team_scores[0];
  view->blue_score = p.team_scores[1];
  view->killer = p.killer;
  view->team_said = p.team_said;
  view->team_lines = p.team_lines;
  view->mates = p.mates;
  view->killed_at = p.killed_at;
  const std::vector<std::string>& words = stream.game.strings;
  const auto number = [&](int index) { return net::q3_number(words[size_t(index)]); };
  const std::string& info = words[size_t(net::kQ3CsServerInfo)];
  view->stream = &stream;
  view->player = stream.newest.player;
  view->server_time = stream.newest.server_time;
  view->snapshot_message = stream.newest.message;
  view->server_commands = stream.command_sequence;
  view->held_back = (stream.newest.flags & net::kQ3SnapRateDelayed) != 0;
  view->game_type = net::q3_number(info_get(info, "g_gametype"));
  view->frag_limit = net::q3_number(info_get(info, "fraglimit"));
  view->capture_limit = net::q3_number(info_get(info, "capturelimit"));
  if (!words[size_t(kQ3CsScores1)].empty()) view->leader = number(kQ3CsScores1);
  if (!words[size_t(kQ3CsScores2)].empty()) view->runner_up = number(kQ3CsScores2);
  view->level_start = number(kQ3CsLevelStart);
  view->warm_up = number(kQ3CsWarmUp);
  view->vote_since = number(kQ3CsVoteTime);
  view->vote_yes = number(kQ3CsVoteYes);
  view->vote_no = number(kQ3CsVoteNo);
  view->vote_text = words[size_t(kQ3CsVoteText)];
  view->motd = words[size_t(kQ3CsMotd)];
  view->places.assign(size_t(kQ3LocationsMost), std::string());
  for (size_t i = 1; i < size_t(kQ3LocationsMost); ++i)
    view->places[i] = words[size_t(kQ3CsLocations) + i];
  view->fights = p.fights;
  view->level_shot = p.level_shot;
  if (const int side = own_vote_side(stream.game); side >= 0) {
    view->team_vote_since = number(kQ3CsTeamVoteTime + side);
    view->team_vote_yes = number(kQ3CsTeamVoteYes + side);
    view->team_vote_no = number(kQ3CsTeamVoteNo + side);
    view->team_vote_text = words[size_t(kQ3CsTeamVoteText) + size_t(side)];
  }
  view->material_swaps = words[size_t(kQ3CsShaderState)] + p.said_swaps;
  // The flags' states are two digits, red's then blue's.
  const std::string& flags = words[size_t(kQ3CsFlagStatus)];
  if (flags.size() >= 2) {
    view->red_flag = flags[0] - '0';
    view->blue_flag = flags[1] - '0';
  }
  for (size_t c = 0; c < view->cards.size(); c++) {
    const std::string& who = words[size_t(kQ3CsPlayers) + c];
    if (who.empty()) continue;
    Q3PlayerCard& card = view->cards[c];
    card.team = net::q3_number(info_get(who, "t"));
    card.bot_skill = net::q3_number(info_get(who, "skill"));
    card.handicap = net::q3_number(info_get(who, "hc"));
    card.wins = net::q3_number(info_get(who, "w"));
    card.losses = net::q3_number(info_get(who, "l"));
  }
  return view;
}

// The view's motion on the watched player at `time` (q3/defs/q3_view.hpp), its view at `angles`.
gc::Q3ViewMotion motion_of(const Play& p, const gc::Q3PlayerState& me, ge::shooter::Vec3f angles,
                           int32_t time) {
  gc::Q3ViewIn in;
  in.velocity = {me.velocity[0], me.velocity[1], me.velocity[2]};
  in.view_angles = angles;
  in.bob_cycle = me.bob_cycle;
  in.crouched = (me.move_flags & gc::kQ3MfDucked) != 0;
  in.dead = me.stats[gc::kQ3StatHealth] <= 0;
  in.dead_yaw = float(me.stats[gc::kQ3StatDeadYaw]);
  in.blow = p.blow;
  in.now_ms = time;
  return gc::q3_view_motion(in, q3_view_feel());
}

// Where a bullet left `shooter`'s weapon, as its tracer is drawn from: 14 units ahead of the
// eye (the watched player's own state, another's entity crouched or standing). False when the
// shooter is not in the snapshot.
bool muzzle_of(const net::Q3ServerStream& stream, const net::Q3Snapshot& snap, int32_t shooter,
               ge::shooter::Vec3f& out) {
  const net::Q3PlayerState& me = snap.player;
  if (shooter == me.client) {
    const ge::shooter::Vec3f eye = {me.origin[0], me.origin[1],
                                    me.origin[2] + float(me.view_height)};
    const ge::shooter::Vec3f view = {me.view_angles[0], me.view_angles[1], me.view_angles[2]};
    out = ge::shooter::mad(eye, kMuzzleAhead, ge::shooter::angle_vectors(view).forward);
    return true;
  }
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.number != shooter) continue;
    const int32_t legs = e.legs_anim & ~gc::kQ3AnimToggle;
    const bool low = legs == gc::kQ3LegsWalkCrouched || legs == gc::kQ3LegsIdleCrouched;
    ge::shooter::Vec3f eye = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
    eye.z += low ? kCrouchedEye : kStandingEye;
    const ge::shooter::Vec3f view = {e.apos.base[0], e.apos.base[1], e.apos.base[2]};
    out = ge::shooter::mad(eye, kMuzzleAhead, ge::shooter::angle_vectors(view).forward);
    return true;
  }
  return false;
}

void read_snapshot(Demo& d, Play& p) {
  DemoState& s = d.state;
  const net::Q3ServerStream& stream = p.reader.stream;
  const net::Q3Snapshot& snap = stream.newest;
  const net::Q3PlayerState& me = snap.player;
  p.hosted = q3_hosted_sounds_on(&stream);
  for (const Q3EffectSound& heard : q3_take_effect_sounds()) {
    if (p.hosted) continue;  // the mod's client game sounds its own pieces
    DemoSound sound;
    sound.name = heard.name;
    sound.origin = heard.at;
    s.started.push_back(sound);
  }
  s.time = double(snap.server_time) / 1000.0;
  // The snapshot's bits mark the areas hidden; the state keeps the areas shown.
  s.areas.resize(size_t(snap.area_bytes));
  for (size_t i = 0; i < s.areas.size(); ++i) s.areas[i] = uint8_t(~snap.areas[i]);
  s.view_height = float(me.view_height);
  s.eye = {me.origin[0], me.origin[1], me.origin[2] + float(me.view_height)};
  s.angles = {me.view_angles[0], me.view_angles[1], me.view_angles[2]};
  s.velocity = {me.velocity[0], me.velocity[1], me.velocity[2]};
  s.velocity_read = true;
  s.player = me.client;
  s.intermission =
      me.move_type == gc::kQ3MoveIntermission || me.move_type == gc::kQ3MoveSoloIntermission;
  s.following = (me.move_flags & gc::kQ3MfFollow) != 0;
  s.teleport_bit = (me.entity_flags & gc::kQ3EfTeleportBit) != 0;
  s.stats[kStatHealth] = me.stats[gc::kQ3StatHealth];
  s.stats[kStatArmour] = me.stats[gc::kQ3StatArmor];
  s.stats[kStatActiveWeapon] = me.weapon;
  s.stats[kStatAmmo] =
      me.weapon >= 0 && me.weapon < gc::kQ3MaxWeapons ? me.ammo[size_t(me.weapon)] : 0;
  if (me.client >= 0 && size_t(me.client) < kSlots)
    s.frags[size_t(me.client)] = me.persistant[gc::kQ3PersScore];

  take_own_events(s, p, me, snap.server_time);
  // A hard landing dips the eye; a picture between snapshots glides it on from there.
  if (p.landed != 0) s.eye.z += gc::q3_land_dip(p.land_dip, snap.server_time - p.landed);
  // A crouch or standing up glides the eye to its new height.
  if (p.height_read && me.view_height != p.height)
    p.ducked = snap.server_time, p.duck_change = float(me.view_height - p.height);
  p.height = me.view_height, p.height_read = true;
  s.eye.z -= gc::q3_glide_left(p.duck_change, snap.server_time - p.ducked, gc::kQ3DuckGlideMs);
  announce(s, p, me, snap.server_time);
  warn(s, p, me, snap.server_time);
  // What the mod's own client game started since the last snapshot, as it named them.
  for (Q3HostedSound& h : q3_hosted_sounds_take(&stream)) {
    DemoSound sound;
    std::string_view name = h.name;
    if (name.starts_with("sound/")) name.remove_prefix(6);
    sound.name = kept_name(std::string(name));
    sound.channel = h.channel;
    sound.entity = h.local ? me.client : h.entity;
    sound.origin = h.placed ? h.origin : s.eye;
    sound.attenuation = h.local ? 0.0f : 1.0f;
    s.started.push_back(sound);
  }
  // A new blow kicks the view; the stride, the run and the blow move it, the dead view lies.
  if (me.damage_event != p.damage_seen && me.damage_count > 0)
    p.blow = gc::q3_blow(me.damage_yaw, me.damage_pitch, me.damage_count,
                         me.stats[gc::kQ3StatHealth], s.angles, snap.server_time);
  p.damage_seen = me.damage_event;
  s.kick = {};
  if (!s.intermission) {
    const gc::Q3ViewMotion m = motion_of(p, me, s.angles, snap.server_time);
    s.kick = m.angles;
    s.eye.z += m.lift;
  }

  for (DemoEntity& e : s.entities) e.present = false;
  for (DemoEntity& e : s.players) e.present = false;
  std::array<bool, gc::kQ3MaxEntities> seen = {};
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  Q3Scene scene;
  scene.time_ms = snap.server_time;
  // Players the server sends moving on (cg_smoothClients) are drawn where their line has them.
  scene.runs_on = q3_play_switches().smooth_clients;
  {
    const std::string& info = p.reader.stream.game.strings[size_t(net::kQ3CsServerInfo)];
    scene.game_type = net::q3_number(info_get(info, "g_gametype"));
    // Our rules' spelling, or the one a hosted module of the pack's sends.
    for (const char* key : {"g_obeliskrespawndelay", "g_obeliskRespawnDelay"})
      if (const std::string down = info_get(info, key); !down.empty())
        scene.obelisk_down_s = net::q3_number(down);
  }
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.number < 0 || e.number >= gc::kQ3MaxEntities) continue;
    q3_scene_add(scene, e);
    const size_t n = size_t(e.number);
    seen[n] = true;
    const ge::shooter::Vec3f at = gc::q3_at(e.pos, snap.server_time);
    // An entity that is only an event carries it in its kind; any other in its event field,
    // whose high bits change when the same event comes again.
    const bool only_event = e.type >= gc::kQ3KindEvents;
    const int32_t mark = only_event ? e.type : e.event;
    if (mark != 0 && mark != p.event[n]) {
      const int32_t event = only_event ? e.type - gc::kQ3KindEvents : e.event & ~gc::kQ3EventBits;
      Happened h;
      h.entity = e.number, h.event = event, h.parm = e.event_parm, h.weapon = e.weapon;
      h.quad = (e.powerups & (1 << gc::kQ3PowerQuad)) != 0;
      // A player's own entity speaks with its voice; an event apart names whose it was.
      h.voice = e.number < gc::kQ3MaxClients ? e.number : only_event ? e.client : -1;
      h.at = at;
      take_event(s, p, h, snap.server_time);
      Q3EffectAsk left;
      left.event = event, left.parm = e.event_parm, left.weapon = e.weapon;
      left.client = e.client, left.other = e.other_entity, left.count = e.time;
      left.at = at, left.far = {e.origin2[0], e.origin2[1], e.origin2[2]};
      left.angles = {e.angles[0], e.angles[1], e.angles[2]};
      left.viewer = me.client;
      left.rail_ms = q3_play_switches().rail_ms;
      const bool bullet = event == gc::kQ3EvBulletHitWall || event == gc::kQ3EvBulletHitFlesh;
      if (bullet) {
        left.has_muzzle = muzzle_of(stream, snap, e.other_entity, left.muzzle);
        left.tracer_chance = q3_play_switches().tracer_chance;
        left.tracer_length = q3_play_switches().tracer_length;
        left.tracer_width = q3_play_switches().tracer_width;
      }
      const size_t before = p.effects.size();
      if (e.client >= 0 && e.client < int32_t(kSlots))
        left.colour = s.top[size_t(e.client)], left.colour2 = s.bottom[size_t(e.client)];
      q3_effects_start(left, snap.server_time, p.effects);
      // A tracer whizzes by halfway along its streak.
      for (size_t k = before; k < p.effects.size() && !p.hosted; ++k) {
        const Q3SceneEffect& streak = p.effects[k].shown;
        if (streak.kind != Q3EffectKind::tracer) continue;
        DemoSound whizz;
        whizz.entity = kWorldEntity;
        whizz.origin = (streak.at + streak.to) * 0.5f;
        whizz.channel = kQ3ChanAny;
        whizz.name = "weapons/machinegun/buletby1.wav";
        s.started.push_back(whizz);
      }
      if (event == gc::kQ3EvItemRespawn) p.returned[n] = snap.server_time;
      // A death's notice: every one is kept for whoever reads the match (the hot spots).
      if (event == gc::kQ3EvObituary && e.other_entity >= 0 && e.other_entity < int32_t(kSlots)) {
        DemoNotice told;
        told.victim = e.other_entity;
        told.killer =
            e.other_entity2 >= 0 && e.other_entity2 < int32_t(kSlots) ? e.other_entity2 : -1;
        told.what = means_word(e.event_parm);
        told.at = at;
        take_notice(s, told);
      }
      if (event == gc::kQ3EvObituary) tell_death(s, p, me, e);
      // The player's own, at another player's hands, is kept for the board.
      if (event == gc::kQ3EvObituary && e.other_entity == me.client) {
        const bool by_player = e.other_entity2 >= 0 && e.other_entity2 < 64;
        p.killer = by_player && e.other_entity2 != me.client ? e.other_entity2 : -1;
        p.killed_at = snap.server_time;
      }
    }
    p.event[n] = mark;
    if (only_event) continue;

    DemoEntity& x = s.entities[n];
    x = DemoEntity{};
    x.origin = at;
    x.angles = gc::q3_at(e.apos, snap.server_time);
    x.frame = e.frame;
    x.effects = e.flags;
    x.solid = e.solid;
    x.loop = e.loop_sound;
    switch (e.type) {
      case gc::kQ3KindGeneral:
      case gc::kQ3KindMover:
        x.model = e.solid == kQ3SolidBrush   ? model_index(s, "*" + std::to_string(e.model))
                  : e.model < kQ3NamedModels ? e.model
                                             : 0;
        x.more[0] = e.model2 > 0 && e.model2 < kQ3NamedModels ? e.model2 : 0;
        x.present = true;
        break;
      case gc::kQ3KindItem:
        if (e.model > 0 && size_t(e.model) < items.size()) {
          x.model = model_index(s, items[size_t(e.model)].models[0]);
          x.more[0] = model_index(s, items[size_t(e.model)].models[1]);
        }
        x.own_drawn = true;  // the scene's item bobs and turns (q3_things.cpp); one copy only
        x.present = true;
        break;
      case gc::kQ3KindPlayer:
        x.present = true;
        x.dead = (e.flags & gc::kQ3EfDead) != 0;
        // The weapon in their hands hums, unless the server gave them a loop of its own.
        if (x.loop == 0 && !x.dead)
          x.loop = hum_index(q3_weapon_hum(e.weapon, (e.flags & gc::kQ3EfFiring) != 0));
        // Whoever flies hums with it, over every other loop of theirs.
        if ((e.powerups & (1 << gc::kQ3PowerFlight)) != 0) x.loop = hum_index(q3_flight_hum());
        // A player's entity has his own number; a body left lying only names whose it was.
        if (e.client >= 0 && size_t(e.client) < kSlots && e.number == e.client) {
          DemoEntity& body = s.players[size_t(e.client)];
          body = x;
          body.frame = e.legs_anim & ~gc::kQ3AnimToggle;
          body.vwep = e.weapon;
        }
        break;
      case gc::kQ3KindMissile:
        if (x.loop == 0) x.loop = hum_index(q3_missile_hum(e.weapon));
        [[fallthrough]];
      case gc::kQ3KindGrapple:
        x.present = true;
        break;
      case gc::kQ3KindSpeaker:  // nothing drawn; one that sounds by itself is heard
        if (!p.hosted) speak(s, p, e, at, snap.server_time);
        break;
      default:  // a beam, a portal, a trigger: nothing the shared state draws
        break;
    }
  }
  for (size_t n = 0; n < seen.size(); n++)
    if (!seen[n]) p.event[n] = 0;
  // Who is firing now, for the next frame's shots (this frame's were heard against the last).
  // A chaingun whose holder lets go winds down, heard once as its barrel slows.
  const std::array<bool, gc::kQ3MaxClients> was_firing = p.firing;
  std::array<int32_t, gc::kQ3MaxClients> held{};
  p.firing = {};
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.type == gc::kQ3KindPlayer && e.number >= 0 && e.number < gc::kQ3MaxClients) {
      p.firing[size_t(e.number)] = (e.flags & gc::kQ3EfFiring) != 0;
      held[size_t(e.number)] = e.weapon;
    }
  }
  if (me.client >= 0 && me.client < gc::kQ3MaxClients && !seen[size_t(me.client)]) {
    p.firing[size_t(me.client)] = (me.entity_flags & gc::kQ3EfFiring) != 0;
    held[size_t(me.client)] = me.weapon;
  }
  for (size_t n = 0; n < held.size() && !p.hosted; n++) {
    if (held[n] != gc::kQ3Chaingun || !was_firing[n] || p.firing[n]) continue;
    DemoSound wind;
    wind.entity = int32_t(n);
    wind.origin = n < s.entities.size() && s.entities[n].present ? s.entities[n].origin : s.eye;
    wind.channel = kQ3ChanWeapon;
    wind.name = kept_name(std::string(q3_wind_down()));
    s.started.push_back(wind);
  }
  // The watched player is in no entity of the frame: their own weapon hums where they stand.
  if (me.client >= 0 && me.client < gc::kQ3MaxClients && !seen[size_t(me.client)] &&
      !s.intermission && me.stats[gc::kQ3StatHealth] > 0) {
    const bool firing = (me.entity_flags & gc::kQ3EfFiring) != 0;
    const bool flying = me.powerups[gc::kQ3PowerFlight] != 0;
    if (const int hum = hum_index(flying ? q3_flight_hum() : q3_weapon_hum(me.weapon, firing));
        hum != 0) {
      DemoEntity& own = s.entities[size_t(me.client)];
      own = DemoEntity{};
      own.origin = {me.origin[0], me.origin[1], me.origin[2]};
      own.loop = hum;
      own.present = true;
    }
  }
  q3_scene_own(scene, me);
  for (Q3SceneFigure& fig : scene.figures) {
    if (fig.own && p.landed != 0) fig.landed_ms = p.landed, fig.land_dip = p.land_dip;
    // The first colour, one bit a channel; white outside 1 to 7.
    const int32_t c1 =
        fig.client >= 0 && size_t(fig.client) < kSlots ? s.top[size_t(fig.client)] : 0;
    if (c1 >= 1 && c1 <= 7)
      for (size_t k = 0; k < 3; ++k) fig.glow[k] = uint8_t((c1 >> k & 1) * 255);
  }
  {
    // Who is on the viewer's team, where the game has teams.
    const std::vector<std::string>& told = p.reader.stream.game.strings;
    const bool teams = net::q3_number(info_get(told[size_t(net::kQ3CsServerInfo)], "g_gametype")) >=
                       gc::kQ3GameTeam;
    const int32_t mine = me.persistant[gc::kQ3PersTeam];
    for (Q3SceneFigure& fig : scene.figures) {
      if (!teams || fig.client < 0 || size_t(fig.client) >= kSlots) continue;
      const std::string& who = told[size_t(kQ3CsPlayers) + size_t(fig.client)];
      const int32_t team = who.empty() ? -1 : net::q3_number(info_get(who, "t"));
      fig.friend_of_viewer = team >= 0 && team == mine;
      fig.red_team = team == gc::kQ3TeamRed;
    }
  }
  for (Q3SceneFigure& fig : scene.figures) {
    if (fig.entity < 0 || fig.entity >= gc::kQ3MaxEntities) continue;
    if (const int32_t healed = p.healed[size_t(fig.entity)];
        healed != 0 && healed <= snap.server_time)
      fig.medkit_ms = snap.server_time - healed;
    // A shot is new to one scene, the first made after it, however the clocks stand (the
    // player's own is fired ahead of the server's frames): there it has just left the weapon.
    const size_t n = size_t(fig.entity);
    if (p.fired[n] == 0) continue;
    // The scene it is new to is remembered by its clock, so the same frame read twice says
    // the same.
    if (p.flashed[n] != p.fired[n]) p.flashed[n] = p.fired[n], p.flashed_at[n] = snap.server_time;
    const bool fresh = p.flashed_at[n] == snap.server_time;
    fig.fired_ms = fresh ? 0 : std::max(snap.server_time - p.fired[n], gc::kQ3FlashMs + 1);
    fig.shot_stamp = p.fired[n];
  }
  for (Q3SceneItem& item : scene.items)
    if (const int32_t since = p.returned[size_t(item.entity)]; since != 0)
      item.back_ms = snap.server_time - since;
  // A destroyed obelisk sounds as it starts coming back, five seconds before it stands.
  for (const Q3SceneBase& base : scene.bases) {
    const auto n = size_t(base.entity);
    if (scene.game_type != gc::kQ3GameObelisk || base.state != 2) {
      p.base_down[n] = 0, p.base_rung[n] = false;
      continue;
    }
    if (p.base_down[n] == 0) p.base_down[n] = snap.server_time;
    const int32_t dark_ms = (scene.obelisk_down_s - 5) * 1000;
    if (p.base_rung[n] || p.hosted || snap.server_time - p.base_down[n] <= dark_ms) continue;
    p.base_rung[n] = true;
    DemoSound back;
    back.entity = kWorldEntity;
    back.origin = base.origin;
    back.channel = kQ3ChanBody;
    back.name = "items/obelisk_respawn.wav";
    s.started.push_back(back);
  }
  // A kamikaze's fire falls back in two seconds after it went off: heard everywhere.
  for (Q3LiveEffect& blast : p.effects) {
    if (blast.shown.kind != Q3EffectKind::kamikaze || blast.rung ||
        snap.server_time < blast.born_ms + kQ3KamikazeFallsBackMs)
      continue;
    blast.rung = true;
    if (p.hosted) continue;
    DemoSound back;
    back.entity = me.client;
    back.origin = s.eye;
    back.attenuation = 0.0f;
    back.name = "items/kam_implode.wav";
    s.started.push_back(back);
  }
  q3_effects_show(p.effects, snap.server_time, scene);
  q3_scene_lines(scene);
  const std::shared_ptr<Q3DemoView> view = own_view(p);
  view->scene = std::move(scene);
  s.module_view = view;
  s.frames++;
}

}  // namespace

void q3_play_begin(Demo& d) {
  d.state.format = DemoFormat::q3;
  d.state.module = &q3_client_module;
  d.state.protocol = net::kQ3Protocol;
  d.state.view_height = 26;
  d.pos = 0;
  d.module_state.state = std::make_unique<Play>();
}

int q3_hear_ahead(Demo& d, const gc::Q3PlayerState& ahead) {
  Play* p = play_of(d);
  if (d.state.format != DemoFormat::q3 || p == nullptr) return 0;
  Happened h;
  h.entity = ahead.client;
  h.voice = ahead.client;
  h.own = true;
  h.weapon = ahead.weapon;
  h.quad = ahead.powerups[gc::kQ3PowerQuad] != 0;
  h.at = {ahead.origin[0], ahead.origin[1], ahead.origin[2]};
  int started = 0;
  const int32_t first = std::max(p->own_events, ahead.event_sequence - gc::kQ3MaxPlayerEvents);
  for (int32_t n = first; n < ahead.event_sequence; n++) {
    const auto slot = size_t(n & (gc::kQ3MaxPlayerEvents - 1));
    h.event = ahead.events[slot] & ~gc::kQ3EventBits;
    h.parm = ahead.event_parms[slot];
    int32_t& kept = p->ahead[size_t(n) % kAheadKept];
    if (h.event == 0 || (n < p->ahead_to && kept == h.event)) continue;
    kept = h.event;
    take_event(d.state, *p, h, ahead.command_time);
    if (const float rise = gc::q3_step_rise(h.event); rise != 0) {
      // A step up before the last one's glide is done rises from what is left of it.
      const float left =
          gc::q3_glide_left(p->step_change, ahead.command_time - p->stepped, gc::kQ3StepGlideMs);
      p->step_change = std::min(gc::kQ3StepMost, left + rise);
      p->stepped = ahead.command_time;
    }
    started++;
  }
  p->ahead_to = std::max(p->ahead_to, ahead.event_sequence);
  if (p->height_ahead_read && ahead.view_height != p->height_ahead) {
    p->ducked_ahead = ahead.command_time;
    p->duck_change_ahead = float(ahead.view_height - p->height_ahead);
  }
  p->height_ahead = ahead.view_height, p->height_ahead_read = true;
  return started;
}

float q3_eye_glide(const Demo& d, int32_t time_ms) {
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return 0;
  const auto& p = *static_cast<const Play*>(d.module_state.state.get());
  float at = p.landed != 0 ? gc::q3_land_dip(p.land_dip, time_ms - p.landed) : 0;
  at -= gc::q3_glide_left(p.step_change, time_ms - p.stepped, gc::kQ3StepGlideMs);
  at -= gc::q3_glide_left(p.duck_change_ahead, time_ms - p.ducked_ahead, gc::kQ3DuckGlideMs);
  return at;
}

ge::shooter::Vec3f q3_view_kick(const Demo& d, const gc::Q3PlayerState& me,
                                ge::shooter::Vec3f angles, int32_t time_ms, float& lift) {
  lift = 0;
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return {};
  const auto& p = *static_cast<const Play*>(d.module_state.state.get());
  const gc::Q3ViewMotion m = motion_of(p, me, angles, time_ms);
  lift = m.lift;
  return m.angles;
}

const net::Q3ServerStream* q3_demo_stream(const Demo& d) {
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return nullptr;
  return &static_cast<const Play*>(d.module_state.state.get())->reader.stream;
}

DemoRead next_q3(Demo& d, std::string& error) {
  Play* p = play_of(d);
  if (p == nullptr) {
    error = "the recording was not begun as Quake III Arena's";
    return DemoRead::error;
  }
  p->reader.file = d.bytes;
  p->reader.at = d.pos;
  for (;;) {
    const Q3DemoRead read = q3_demo_next(p->reader, error);
    d.pos = p->reader.at;
    if (read == Q3DemoRead::error) return DemoRead::error;
    if (read == Q3DemoRead::end) {
      d.truncated = d.truncated || p->reader.cut;
      d.ended = true;
      return DemoRead::end;
    }
    const net::Q3MessageNews& news = p->reader.news;
    if (news.game_state) new_level(d, *p);
    for (int32_t c = news.first_command; c <= news.last_command; c++)
      take_command(d, *p, p->reader.stream.command(c));
    if (!news.snapshot_valid || d.state.levels == 0) continue;
    if (p->reader.stream.newest.flags & net::kQ3SnapNotActive) continue;
    read_snapshot(d, *p);
    wear_figures(d.state, *p);
    return DemoRead::frame;
  }
}

void q3_view_between(const DemoModuleView& from, const DemoModuleView& to, float f,
                     std::shared_ptr<DemoModuleView>& drawn, const DemoViewAround& around) {
  if (!drawn || drawn.use_count() != 1) drawn = std::make_shared<Q3DemoView>();
  Q3DemoView& out = static_cast<Q3DemoView&>(*drawn);
  out = static_cast<const Q3DemoView&>(to);
  const auto scene_of = [](const DemoModuleView* v) {
    return v != nullptr ? &static_cast<const Q3DemoView*>(v)->scene : nullptr;
  };
  q3_scene_glide(static_cast<const Q3DemoView&>(from).scene, f, out.scene, scene_of(around.before),
                 scene_of(around.next), around.spans);
}

void q3_view_late(const DemoModuleView& to, float late_s, std::shared_ptr<DemoModuleView>& drawn) {
  if (!drawn || drawn.use_count() != 1) drawn = std::make_shared<Q3DemoView>();
  Q3DemoView& out = static_cast<Q3DemoView&>(*drawn);
  out = static_cast<const Q3DemoView&>(to);
  q3_scene_run_on(out.scene, int32_t(late_s * 1000));
}

const Q3DemoView* q3_demo_view(const DemoState& ds) {
  if (ds.format != DemoFormat::q3 || ds.module != &q3_client_module) return nullptr;
  return static_cast<const Q3DemoView*>(ds.module_view.get());
}

}  // namespace shooters_edge::client
