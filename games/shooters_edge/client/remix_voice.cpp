// Classic remix's voice (remix_voice.hpp): the frame's standing held against the last, the hosted
// match's standing, and Quake III Arena's install opened for its recordings.
//
// ge:summary Classic remix's voice: the words a frame says, the hosted match's standing
// ge:summary and the install its words are read from
// ge:keywords cr_announcer remix-voice listen_voice_standing open_voice_files lobby count-down
// ge:skill shooter audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#include "shooters_edge/client/remix_voice.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/lobby_room.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;

constexpr std::string_view kVoiceGame = "q3";

int32_t place_of(const VoiceStanding& s) { return gc::q3_place(s.score, s.best_other, s.others); }

// A time in seconds on the server's clock, in whole milliseconds.
int32_t ms_of(double s) { return static_cast<int32_t>(std::lround(s * 1000)); }

}  // namespace

void remix_voice_frame(RemixVoice& v, const VoiceStanding& now, bool awards,
                       std::vector<gc::Q3Word>& out) {
  if (!now.in_game) {
    v = {};
    return;
  }
  std::vector<gc::Q3Word> fresh;
  // The count down runs over the lobby's restart of the map for the match: "fight" is said on
  // the new level's first frame.
  gc::q3_count_down_words(now.starts_ms, now.time_ms, v.count_down, fresh);
  if (!v.heard || now.level != v.before.level || now.time_ms < v.before.time_ms) {
    v.said = {};
    v.line = {};
  } else {
    gc::Q3VoiceAsk ask;
    ask.awards_before = v.before.awards;
    ask.awards_now = now.awards;
    ask.place_before = place_of(v.before);
    ask.place_now = place_of(now);
    ask.teams = now.teams;
    ask.warm_up = now.warm_up;
    ask.ending = now.ending;
    ask.flags = now.flags;
    ask.played_ms = now.played_ms;
    ask.time_limit = now.time_limit;
    ask.frag_limit = now.frag_limit;
    ask.top_score = now.others ? std::max(now.score, now.best_other) : now.score;
    ask.awards_said = awards;
    // No limit speaks during the warm-up: its frags and time are not the match's.
    if (now.warm_up) ask.time_limit = 0, ask.frag_limit = 0;
    gc::q3_voice(ask, v.said, fresh);
  }
  v.before = now;
  v.heard = true;
  gc::q3_line_speak(v.line, std::move(fresh), now.time_ms, out);
}

VoiceStanding listen_voice_standing(const Listen& l) {
  VoiceStanding s;
  if (l.server == nullptr || l.rules == nullptr || !l.match) return s;
  const sv::RulesCommon& c = *l.server;
  ge::server::LobbyPhase phase = ge::server::LobbyPhase::match;
  if (l.room != nullptr) {
    phase = l.room->lobby.phase;
    if (phase == ge::server::LobbyPhase::countdown)
      s.starts_ms = std::max(1, ms_of(l.room->lobby.countdown_ends));
  } else if (const shooters_edge::server::GameModule* m =
                 shooters_edge::server::rules_module(*l.rules);
             m != nullptr && m->match_phase != nullptr) {
    m->match_phase(*l.rules, phase);
  }
  s.in_game = true;
  s.level = l.entries;
  s.time_ms = ms_of(c.sv.time);
  s.played_ms = s.time_ms;
  s.warm_up = phase == ge::server::LobbyPhase::warmup || phase == ge::server::LobbyPhase::countdown;
  s.ending = phase == ge::server::LobbyPhase::intermission;
  const auto setting = [&](std::string_view name) {
    const ge::console::Cvar* v = c.cvars.find(name);
    return v != nullptr ? static_cast<int32_t>(v->number) : 0;
  };
  s.teams = setting("teamplay") != 0;
  s.time_limit = setting("timelimit");
  s.frag_limit = setting("fraglimit");
  for (int i = 0; i < sh::kMaxClients; i++) {
    const sh::WorldClient& w = c.world.clients[size_t(i)];
    if (!w.active || w.spectator) continue;
    const int32_t frags = static_cast<int32_t>(w.numbers.frags);
    if (i == 0) {
      s.score = frags;
    } else if (!s.others || frags > s.best_other) {
      s.best_other = frags;
      s.others = true;
    }
  }
  return s;
}

bool open_voice_files(SearchPath& out, const BaseGame& base, std::string_view played,
                      const std::string& basedir, std::string& why) {
  out = {};
  for (const KnownGame& g : known_games(base, played, basedir)) {
    if (g.id != kVoiceGame) continue;
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(g.id);
    if (p == nullptr || g.edition != Edition::full) break;
    return open_game_dir(g.basedir, "", out, why, *p);
  }
  why =
      "Quake III Arena's announcer needs Quake III Arena loaded as a full game. Load it in "
      "SELECT GAME.";
  return false;
}

void VoiceSpeaker::frame(const RemixFiles& r, const VoiceStanding& now) {
  if (r.voice.empty()) {
    voice_ = {};
    return;
  }
  if (opened_for_ != basedir_) {
    opened_for_ = basedir_;
    if (std::string why; !open_voice_files(files_, base_, played_, basedir_, why))
      console_.print(why);
  }
  std::vector<gc::Q3Word> words;
  remix_voice_frame(voice_, now, !r.awards.empty(), words);
  for (const gc::Q3Word& word : words) out_.play_named(word.file, adapter_of(r.voice), files_);
}

}  // namespace shooters_edge::client
