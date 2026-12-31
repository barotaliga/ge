// Return to Castle Wolfenstein's recordings read into metadata (rtcw_metadata.hpp).
//
// ge:summary Return to Castle Wolfenstein's recordings read into metadata: rounds, sides, levels
// ge:keywords rtcw demo-metadata dm_60 dm_49 stage begun winner class objectives campaign secrets
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_metadata.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_exit.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using Stage = hud::RtcwMatchStage;

constexpr int32_t kFreshMs = 5000;   // a round's clock past this at the first look: it was going
constexpr int32_t kSettlesMs = 200;  // how late a round's last points are told
constexpr std::array<size_t, 2> kSideScores = {6, 7};  // the server's texts, the Axis' first
constexpr const auto& kSides = net::kRtcwSideWords;
constexpr const auto& kClasses = net::kRtcwClassWords;
constexpr size_t kSlots = 32;

std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}

class RtcwWords final : public DemoWords {
 public:
  explicit RtcwWords(std::string_view file_name) : file_name_(file_name) {}

  // A colour is `^` and the letter after it.
  std::string plain(std::string_view raw) override {
    std::string out;
    for (size_t i = 0; i < raw.size(); i++) {
      const bool colour = raw[i] == '^' && i + 1 < raw.size() && raw[i + 1] != '^';
      if (colour) {
        i++;
      } else if (raw[i] >= ' ' && raw[i] < 127) {
        out += raw[i];
      }
    }
    return out;
  }

  void roster(const DemoState& s, DemoRoster& r) override {
    r.teams = &teams_;
    r.scores = &scores_;
    r.pings = &pings_;
    const RtcwDemoView* v = rtcw_demo_view(s);
    if (v == nullptr) return;
    if (s.levels != level_) {
      level_ = s.levels;
      new_level_ = true;
      forget_scores({});
    }
    if (v->release == gc::RtcwRelease::kSingle) {
      names_ = {};
      const std::string name = own_name(*v);
      if (s.player >= 0 && size_t(s.player) < kSlots)
        names_[size_t(s.player)] = name.empty() ? "?" : name;
      r.names = &names_;
      r.scores_told = 0;
      return;
    }
    for (size_t k = 0; k < kSlots; k++)
      teams_[k] = s.teams[k] == "red"    ? kSides[0]
                  : s.teams[k] == "blue" ? kSides[1]
                                         : std::string_view();
    if (round_begins(*v)) forget_scores(v->match.rows);
    if (v->match.rows != stale_) {
      stale_.clear();
      for (const hud::RtcwScoreRow& row : v->match.rows)
        if (row.client >= 0 && size_t(row.client) < kSlots) {
          tell_score(size_t(row.client), row.score);
          pings_[size_t(row.client)] = row.ping;
        }
    }
    if (!s.following && s.player >= 0 && size_t(s.player) < kSlots &&
        !s.spectator[size_t(s.player)])
      tell_score(size_t(s.player), v->player.persistant[0]);
    r.scores_told = told_;
  }

  void frame(DemoGather& g, const Demo& d) override {
    const DemoState& s = d.state;
    const RtcwDemoView* v = rtcw_demo_view(s);
    if (v == nullptr) return;
    release_ = v->release;
    if (!s.following && s.player >= 0 && size_t(s.player) < kSlots)
      if (const int p = g.seated(size_t(s.player)); p >= 0) recorder_ = p;
    watches_ = watches_ && (s.following || seen_watching(s));
    if (v->release == gc::RtcwRelease::kSingle)
      campaign(g, s, *v);
    else if (v->match.texts)
      match(g, s, *v);
    new_level_ = false;
  }

  void level_over(DemoGather&, GatherMatch& m, const DemoState& next) override {
    if (!m.level) return;
    m.end = campaign_end(m, next);
    m.scored = m.scored || m.end == "completed";
  }

  void close(DemoGather& g, const Demo&) override {
    g.dated(demo_named_date(file_name_), 0, md::kInferred);
  }

  void finish(DemoGather&, const Demo& d, md::Demo& out) override {
    const DemoState& s = d.state;
    out.game = "rtcw";
    if (out.matches)
      for (md::Match& m : *out.matches) finish_match(m);
    if (out.players)
      for (md::Player& p : *out.players) p.colors.reset();  // the game has none
    md::HowRecorded& how = out.recording ? *out.recording : out.recording.emplace();
    if (!how.type) {
      const size_t dot = file_name_.rfind(".dm_");
      how.type = dot == std::string::npos ? std::string(gc::rtcw_demo_extension(release_))
                                          : file_name_.substr(dot + 1);
    }
    const int64_t named = std::atoll(stated(s, "protocol").c_str());
    if (named > 0 || s.protocol > 0) how.protocol = named > 0 ? named : int64_t{s.protocol};
    how.view = watches_ ? "spectator" : "player";
    if (recorder_ >= 0) how.seen_by = {{int64_t{recorder_} + 1}};
    static constexpr std::string_view kOwn[] = {"", "main", "wolf", "wolfsp", "wolfmp"};
    const std::string mod = stated(s, "gamename");
    if (std::ranges::find(kOwn, mod) == std::end(kOwn)) out.mod.emplace().id = mod;
    if (release_ == gc::RtcwRelease::kSingle) return;
    static constexpr std::string_view kElsewhere[] = {"sv_hostname", "version",  "mapname",
                                                      "gamename",    "protocol", "g_gametype"};
    add_demo_server(*this, stated(s, "sv_hostname"), stated(s, "version"), s.serverinfo, kElsewhere,
                    out);
  }

 private:
  // What a match has beside the shared members, by when it began.
  struct Extra {
    int32_t round = 0, winner = -1, defender = -1;
    double limit_minutes = 0;
    bool ended = false;
    std::vector<net::RtcwTask> tasks;
  };

  static int64_t key_of(double begin_s) {
    return std::max<int64_t>(0, std::llround(begin_s * 1000));
  }

  static bool seen_watching(const DemoState& s) {
    return s.player >= 0 && size_t(s.player) < kSlots && s.spectator[size_t(s.player)];
  }

  static std::string own_name(const RtcwDemoView& v) {
    constexpr size_t kPlayers = 544;  // the campaign's texts of its players
    const size_t at = kPlayers + size_t(std::max(v.player.client, 0));
    if (!v.texts || at >= v.texts->size()) return {};
    return ge::gen3::packet_info_value((*v.texts)[at], "n");
  }

  void forget_scores(std::vector<hud::RtcwScoreRow> stale) {
    stale_ = std::move(stale);
    told_ = 0;
    scores_ = {};
    pings_ = {};
  }
  void tell_score(size_t slot, int32_t score) {
    told_ |= 1U << slot;
    scores_[slot] = score;
  }

  // The round is fought from this frame on.
  bool round_begins(const RtcwDemoView& v) const {
    if (!v.match.texts || v.match.texts->stage != Stage::fought) return false;
    if (new_level_) return v.time_ms - v.match.texts->begun <= kFreshMs;
    return stage_ != Stage::fought || begun_ != v.match.texts->begun;
  }

  void stages(DemoGather& g, const RtcwDemoView& v) {
    const hud::RtcwMatchTexts& t = *v.match.texts;
    if (round_begins(v)) {
      g.begin_match();
    } else if (t.stage == Stage::fought) {
      if (new_level_) g.going_already();
    } else if (t.stage != Stage::shown) {
      g.waiting();
      if (const GatherMatch* m = g.running(); m != nullptr && m->told_begin) g.end_match("aborted");
    }
    stage_ = t.stage;
    begun_ = t.begun;
  }

  void match(DemoGather& g, const DemoState& s, const RtcwDemoView& v) {
    stages(g, v);
    for (const RtcwDeath& death : v.deaths) {
      const int by = death.by == death.dead && gc::rtcw_mp_mishap(death.cause) ? -1 : death.by;
      g.death_told(size_t(death.dead), by,
                   v.worn != nullptr ? std::string_view() : net::rtcw_metadata_weapon(death.cause));
      g.death_seen(size_t(death.dead));
    }
    GatherMatch* m = g.running() != nullptr ? g.running() : g.ended();
    if (m == nullptr) return;
    const hud::RtcwMatchTexts& t = *v.match.texts;
    m->teams_sum = false;
    m->teamplay = true;
    // A bomb that goes off while the end is shown still pays its side: not part of the result.
    if (g.running() != nullptr) fought_ms_ = v.time_ms;
    const bool settled = v.time_ms - fought_ms_ > kSettlesMs;
    for (size_t side = 0; side < kSides.size() && !settled; side++)
      if (v.texts && kSideScores[side] < v.texts->size())
        if (const std::string& text = (*v.texts)[kSideScores[side]]; !text.empty())
          g.team_score(*m, kSides[side], ge::gen3::packet_number(text));
    Extra& extra = extras_[key_of(m->begin_s)];
    extra.ended = extra.ended || g.running() == nullptr || s.intermission;
    if (extra.ended && t.winner >= 0 && t.winner < 2) extra.winner = t.winner;
    // One done in the round's last moment is told with its end.
    if (g.running() == nullptr) {
      if (!settled && !extra.tasks.empty()) tasks(g, *m, t, extra);
      return;
    }
    kind_of(*m, t);
    if (t.game == gc::kRtcwGameStopwatch) extra.round = t.round + 1;
    extra.limit_minutes = double(t.limit_minutes);
    extra.defender = net::rtcw_task_defender(t.game, t.defender);
    tasks(g, *m, t, extra);
    classes(g, *m, s, v);
  }

  void tasks(const DemoGather& g, const GatherMatch& m, const hud::RtcwMatchTexts& t,
             Extra& extra) {
    extra.tasks.resize(t.goals.size());
    for (size_t n = 0; n < t.goals.size(); n++) {
      net::RtcwTask& task = extra.tasks[n];
      const bool first = task.brief[0].empty() && task.brief[1].empty();
      for (size_t side = 0; side < kSides.size(); side++)
        task.brief[side] = plain(t.goals[n].brief[side]);
      if (first) {
        if (m.told_begin) task.began = t.goals[n].holder;
      } else if (task.holder != t.goals[n].holder) {
        task.changed_ms = std::llround(g.now_s() * 1000);
      }
      task.holder = t.goals[n].holder;
    }
  }

  static void kind_of(GatherMatch& m, const hud::RtcwMatchTexts& t) {
    const net::RtcwModeWords words = net::rtcw_mode_words(t.game);
    m.mode = words.mode;
    m.mode_name = words.name;
    if (t.limit_minutes > 0) m.limit_s = std::llround(double(t.limit_minutes) * 60);
  }

  // What each plays as, where it is told: the board gives the other side's as a soldier's.
  static void classes(const DemoGather& g, GatherMatch& m, const DemoState& s,
                      const RtcwDemoView& v) {
    const auto side_of = [&s](int32_t slot) -> std::string_view {
      return slot >= 0 && size_t(slot) < kSlots ? std::string_view(s.teams[size_t(slot)])
                                                : std::string_view();
    };
    const auto plays = [&](int32_t slot, int32_t play_as) {
      if (side_of(slot).empty() || play_as < 0 || size_t(play_as) >= kClasses.size()) return;
      const int person = g.seated(size_t(slot));
      for (GatherRow& r : m.rows)
        if (int(r.person) == person) r.told.role = std::string(kClasses[size_t(play_as)]);
    };
    const std::string_view own = side_of(v.match.own);
    if (own.empty()) return;
    for (const hud::RtcwScoreRow& row : v.match.rows)
      if (side_of(row.client) == own) plays(row.client, row.play_as);
    for (const hud::RtcwMate& mate : v.match.mates)
      if (side_of(mate.client) == own) plays(mate.client, mate.play_as);
    if (!s.following) plays(s.player, v.player.stats[gc::kRtcwStatPlayerClass]);
  }

  void campaign(DemoGather& g, const DemoState& s, const RtcwDemoView& v) {
    const int32_t health = v.player.stats[gc::kRtcwStatHealth];
    if (health_ > 0 && health <= 0 && !new_level_ && s.player >= 0) g.death_seen(size_t(s.player));
    health_ = health;
    GatherMatch* m = g.running();
    if (m == nullptr) return;
    m->mode = "single";
    md::Level& l = m->level ? *m->level : m->level.emplace();
    if (const std::string skill = stated(s, "g_gameskill"); !skill.empty())
      l.skill = ge::gen3::packet_number(skill);
    hud::RtcwExitNumbers n;
    if (!hud::rtcw_exit_numbers(v.hud.exit_numbers, n)) return;
    l.secrets = n.secrets.have;
    l.secrets_total = n.secrets.all;
    l.objectives = n.objectives.have;
    l.objectives_total = n.objectives.all;
    l.treasure = n.treasure.have;
    l.treasure_total = n.treasure.all;
    if (n.objectives.have + n.secrets.have + n.treasure.have > 0) m->scored = true;
  }

  void finish_match(md::Match& m) const {
    const auto found = extras_.find(m.start_ms.value_or(-1));
    if (found == extras_.end()) return;
    const Extra& extra = found->second;
    m.winner.reset();  // the scores do not decide it
    if (extra.ended && !m.cut_end.value_or(false) && m.end.value_or("") != "aborted") {
      if (extra.winner >= 0) m.winner.emplace().team = std::string(kSides[size_t(extra.winner)]);
      if (!m.end) {
        m.end = "limit";
        md::set_source(m.sources, "end", md::kInferred);
      }
    }
    if (extra.round > 0) m.round = net::rtcw_round_told(extra.round, extra.limit_minutes);
    std::vector<md::Objective> all;
    for (const net::RtcwTask& task : extra.tasks)
      if (md::Objective told = net::rtcw_objective_told(task, extra.defender); !told.name.empty()) {
        if (told.done_ms && m.end_ms) told.done_ms = std::min(*told.done_ms, *m.end_ms);
        all.push_back(std::move(told));
      }
    if (!all.empty()) m.objectives = std::move(all);
  }

  std::string file_name_;
  gc::RtcwRelease release_ = gc::RtcwRelease::kMulti;
  std::array<std::string, kSlots> names_, teams_;
  std::array<int32_t, kSlots> scores_{};
  std::array<int, kSlots> pings_{};
  uint32_t told_ = 0;
  std::vector<hud::RtcwScoreRow> stale_;  // the board of the round before
  int level_ = -1, recorder_ = -1;
  int32_t begun_ = 0, health_ = 0, fought_ms_ = 0;
  Stage stage_ = Stage::waiting;
  bool new_level_ = false, watches_ = true;
  std::map<int64_t, Extra> extras_;
};

constexpr std::string_view kEndings[] = {".dm_49", ".dm_57", ".dm_58", ".dm_59", ".dm_60"};

bool mine(std::span<const uint8_t>, std::string_view name) { return demo_ending(name, kEndings); }

}  // namespace

std::unique_ptr<DemoWords> rtcw_metadata_words(const Demo&, std::string_view name) {
  return std::make_unique<RtcwWords>(name);
}

const md::DemoReader kRtcwMetadataReader{
    .endings = kEndings, .mine = &mine, .read = &read_demo_metadata};

}  // namespace shooters_edge::client
