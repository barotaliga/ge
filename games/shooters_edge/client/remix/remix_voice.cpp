// Classic remix's voice (remix_voice.hpp): the frame's standing held against the last, the hosted
// match's standing, and Quake III Arena's install opened for its recordings.
//
// ge:summary Classic remix's voice: the words a frame says, the hosted match's standing
// ge:summary and the install its words are read from
// ge:keywords cr_announcer remix-voice listen_voice_standing open_voice_files lobby count-down
// ge:keywords cr_hurt cr_hitsound
// ge:skill shooter audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#include "shooters_edge/client/remix/remix_voice.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "shooters_edge/server/game_module.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/client/remix/remix_voice_q3.hpp"
#endif

namespace shooters_edge::client {

#if !SE_BUILT_Q3
struct VoiceParts {};  // a build without Quake III speaks no announcer: nothing to hold
#endif

namespace {

constexpr std::string_view kVoiceGame = "q3";

#if SE_BUILT_Q3
namespace gc = ge::classic;

constexpr std::string_view kHitSound = "feedback/hit.wav";  // cr_hitsound's beep

int32_t place_of(const VoiceStanding& s) { return gc::q3_place(s.score, s.best_other, s.others); }
#endif

// A time in seconds on the server's clock, in whole milliseconds.
int32_t ms_of(double s) { return static_cast<int32_t>(std::lround(s * 1000)); }

}  // namespace

#if SE_BUILT_Q3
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

void remix_awards_frame(RemixAwards& a, VoiceStanding& now) {
  if (!now.in_game || !a.heard || now.level != a.before.level ||
      now.played_ms < a.before.played_ms) {
    a = {};
    a.heard = now.in_game;
  } else {
    // The awards are the match's: nothing is given while the warm-up runs.
    for (int32_t k = a.before.score; !now.warm_up && k < now.score; k++)
      gc::q3_judge_kill(a.judge, now.played_ms, now.melee && a.before.melee, a.counts);
    const int32_t spent = a.before.precise_rounds - now.precise_rounds;
    if (!now.warm_up && now.precise && a.before.precise && now.precise_rounds >= 0 &&
        a.before.precise_rounds >= 0 && spent > 0)
      for (int32_t k = 0; k < spent; k++)
        gc::q3_judge_precise(a.judge, k == 0 ? static_cast<int>(now.hits - a.before.hits) : 0,
                             a.counts);
  }
  a.before = now;
  now.awards = a.counts;
}
#endif  // SE_BUILT_Q3

VoiceStanding listen_voice_standing(const Listen& l) {
  VoiceStanding s;
  if (l.server == nullptr) return s;
  const sv::RulesCommon& c = *l.server;
  // The player himself, in a match or a campaign: his blows and his hits (`cr_hurt`,
  // `cr_hitsound`).
  const PlayerState me = player_state(l);
  s.seen = true;
  s.level = l.entries;
  s.time_ms = ms_of(c.sv.time);
  s.hits = l.hits;
  s.health = static_cast<int32_t>(std::ceil(me.health));
  s.dead = me.dead;
  s.eye = me.origin + me.view_ofs;
  s.view_angles = me.v_angle;
  s.hurts = l.hurts;
  s.blows = static_cast<int64_t>(l.blows.size());
  if (!l.blows.empty()) {
    s.blow_cost = l.blows.back().armor + l.blows.back().blood;
    s.blow_from = l.blows.back().from;
  }
  if (l.rules == nullptr || !l.match) return s;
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
  const shooters_edge::server::GameModule* module = shooters_edge::server::rules_module(*l.rules);
  const bool quake2 = module != nullptr && std::string_view(module->id) == "q2";
  const sh::PlayerNumbers& mine = c.world.clients[0].numbers;
  constexpr float kQ1Axe = 4096;               // Quake's axe, as its weapon bit
  constexpr int kQ2Railgun = 8, kQ2Slugs = 5;  // Quake II's railgun, its slugs' row in the stock
  s.melee = !quake2 && mine.weapon == kQ1Axe;
  s.precise = quake2 && mine.held == int32_t(1) << kQ2Railgun;
  s.precise_rounds = quake2 ? static_cast<int32_t>(mine.stock[kQ2Slugs]) : -1;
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

namespace {

// The seconds a match server's count down says in a centre print ("Countdown: 9" and the match's
// settings under it, in any colour), or -1 when the print is not one.
int count_down_seconds(std::string_view centre) {
  std::string plain;
  for (const char ch : centre) {
    const auto c = static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);  // coloured letters
    if (c != '^' && (c >= ' ' || c == '\n')) plain.push_back(c);  // no colour marks or glyphs
  }
  constexpr std::string_view kHead = "Countdown:";
  size_t at = plain.find_first_not_of(" \n");
  if (at == std::string::npos || plain.compare(at, kHead.size(), kHead) != 0) return -1;
  at = plain.find_first_not_of(' ', at + kHead.size());
  if (at == std::string::npos || plain[at] < '0' || plain[at] > '9') return -1;
  return std::atoi(plain.c_str() + at);
}

}  // namespace

VoiceStanding demo_voice_standing(const DemoState& ds, DemoVoiceClock& clock) {
  if (ds.module != nullptr && ds.module->voice_standing != nullptr)
    if (VoiceStanding its; ds.module->voice_standing(ds, its)) return its;
  VoiceStanding s;
  if (ds.map.empty()) return s;
  if (clock.levels != ds.levels) clock = {ds.levels, ds.time};
  if (ds.time < clock.start) clock = {ds.levels, ds.time};
  // The count down: each second's centre print sets when the match starts; past it, the match is
  // on ("fight"); a print that stops coming (a break) ends it unfought.
  if (const int left = count_down_seconds(ds.centre); left >= 0) {
    clock.starts = ds.time + left;
    clock.counted = ds.time;
  } else if (clock.starts > 0 && ds.time >= clock.starts) {
    clock.starts = 0;
    clock.start = ds.time;  // the match's clock starts with it
  } else if (clock.starts > 0 && ds.time - clock.counted > kCountDownLostS) {
    clock.starts = -1;
  }
  s.in_game = s.seen = true;
  s.level = ds.levels;
  s.time_ms = ms_of(ds.time);
  // The followed player himself: his blows (Quake's damage message) and his health.
  s.health = ds.stats[kStatHealth];
  s.dead = s.health <= 0;
  s.eye = ds.eye;
  s.view_angles = ds.angles;
  s.hurts = ds.hurts;
  s.blows = ds.blows_taken;
  if (!ds.blows.empty()) {
    s.blow_cost = ds.blows.back().armor + ds.blows.back().blood;
    s.blow_from = ds.blows.back().from;
  }
  s.played_ms = ms_of(ds.time - clock.start);
  s.ending = ds.intermission;
  s.warm_up = clock.starts > 0;
  s.starts_ms = clock.starts > 0 ? std::max(1, ms_of(clock.starts)) : clock.starts < 0 ? -1 : 0;
  const auto info = [&](std::string_view key) {
    for (const auto& [k, v] : ds.serverinfo)
      if (k == key) return static_cast<int32_t>(std::atoi(v.c_str()));
    return int32_t(0);
  };
  s.teams = info("teamplay") != 0;
  s.time_limit = info("timelimit");
  s.frag_limit = info("fraglimit");
  constexpr int kQ2Protocol = 34, kQ2StatFrags = 14;
  constexpr int32_t kQ1Axe = 4096;  // Quake's axe, as its weapon bit
  const bool quake2 = ds.protocol >= kQ2Protocol;
  if (quake2) {
    // The railgun in hand by its view model; its slugs are the ammunition the bar counts.
    const int gun = ds.stats[kStatWeapon];
    s.precise = gun > 0 && size_t(gun) < ds.models.size() &&
                ds.models[size_t(gun)].find("v_rail") != std::string::npos;
    s.precise_rounds = s.precise ? ds.stats[kStatAmmo] : -1;
    s.hits = ds.hits;
  } else {
    s.melee = ds.stats[kStatActiveWeapon] == kQ1Axe;
  }
  const int me = ds.player;
  if (quake2 && !ds.scores_told) {  // a stock server: the player's own frags alone
    s.score = ds.q2_stats[kQ2StatFrags];
    return s;
  }
  for (size_t i = 0; i < ds.frags.size(); i++) {
    if (ds.names[i].empty() && int(i) != me) continue;
    const int32_t frags = ds.frags[i];
    if (int(i) == me) {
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

VoiceSpeaker::VoiceSpeaker(ge::audio::Synth& synth, const BaseGame& base, const std::string& played,
                           const std::string& basedir, ge::console::Console& console)
    : out_(synth), base_(base), played_(played), basedir_(basedir), console_(console) {
#if SE_BUILT_Q3
  parts_ = std::make_unique<VoiceParts>();
#endif
}

VoiceSpeaker::~VoiceSpeaker() = default;

#if SE_BUILT_Q3
void VoiceSpeaker::frame(const RemixFiles& r, const VoiceStanding& now) {
  VoiceParts& p = *parts_;
  if (r.voice.empty()) p.voice = {};
  if (r.awards.empty()) p.awards = {}, p.medals.show = {};
  if (r.hurt.empty()) p.hurt.since_ms = 0, p.hurt.heard = false;
  if (r.hitsound.empty()) p.hits = {};
  if (r.voice.empty() && r.awards.empty() && r.hurt.empty() && r.hitsound.empty()) return;
  if (opened_for_ != basedir_) {
    opened_for_ = basedir_;
    if (std::string why; !open_voice_files(files_, base_, played_, basedir_, why))
      console_.print(why);
    read_medal_pictures(p.medals, files_);
    read_hurt_picture(p.hurt, files_);
  }
  if (!r.hurt.empty()) remix_hurt_frame(p.hurt, now);
  if (!r.hitsound.empty() && remix_hit_frame(p.hits, now.level, now.hits, own_hits))
    out_.play_named(kHitSound, adapter_of(r.hitsound), files_);
  VoiceStanding judged = now;
  if (!r.awards.empty()) {
    const gc::Q3AwardCounts before = p.awards.counts;
    remix_awards_frame(p.awards, judged);
    remix_medals_frame(p.medals, before, judged.awards, judged.time_ms);
  }
  if (r.voice.empty()) return;
  std::vector<gc::Q3Word> words;
  remix_voice_frame(p.voice, judged, !r.awards.empty(), words);
  for (const gc::Q3Word& word : words) out_.play_named(word.file, adapter_of(r.voice), files_);
}

void VoiceSpeaker::draw(ge::ui::DrawList& dl, int w, int h) const {
  draw_remix_medal(dl, w, h, parts_->medals);
}

void VoiceSpeaker::draw_hurt(ge::ui::DrawList& dl, int w, int h) const {
  draw_remix_hurt(dl, w, h, parts_->hurt);
}
#else
// Without Quake III Arena there is no voice of its to speak, nor medals, blood or beep of its.
void VoiceSpeaker::frame(const RemixFiles&, const VoiceStanding&) {}
void VoiceSpeaker::draw(ge::ui::DrawList&, int, int) const {}
void VoiceSpeaker::draw_hurt(ge::ui::DrawList&, int, int) const {}
#endif

}  // namespace shooters_edge::client
