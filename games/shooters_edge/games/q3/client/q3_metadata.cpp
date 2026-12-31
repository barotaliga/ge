// Quake III Arena's recordings read into metadata (q3_metadata.hpp).
//
// ge:summary Quake III Arena's recordings read into demo metadata: deaths told, scores, warmup
// ge:keywords quake3 demo-metadata dm_68 notices scores warmup game-type bots handicap
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_games_test.cpp
#include "shooters_edge/games/q3/client/q3_metadata.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

#include "shooters_edge/client/demos/demo_embed.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr int32_t kUnsent = -9999;  // a side's score nobody sent yet
constexpr int32_t kGoingMs = 5000;  // a match's clock past this at the first frame: it was going

std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}

std::string_view mode_of(int32_t type) {
  switch (type) {
    case gc::kQ3GameTournament:
      return "duel";
    case gc::kQ3GameFreeForAll:
      return "ffa";
    case gc::kQ3GameTeam:
      return "team";
    case gc::kQ3GameCaptureTheFlag:
      return "ctf";
    case gc::kQ3GameOneFlag:
      return "one_flag_ctf";
    case gc::kQ3GameObelisk:
      return "overload";
    case gc::kQ3GameHarvester:
      return "harvester";
    default:
      return "";  // the single player's matches against bots: told by who is there
  }
}

class Q3Words final : public DemoWords {
 public:
  explicit Q3Words(std::string_view file_name) : file_name_(file_name) {}

  // A colour is `^` and the letter after it.
  std::string plain(std::string_view raw) override { return q3_plain_name(raw); }

  void roster(const DemoState& s, DemoRoster& r) override {
    if (s.levels != level_) {
      level_ = s.levels;
      told_ = 0;
    }
    for (size_t k = 0; k < teams_.size(); k++)
      teams_[k] = s.teams[k] == "red" || s.teams[k] == "blue" ? s.teams[k] : std::string();
    r.teams = &teams_;
    r.pings = &pings_;
    const Q3DemoView* v = q3_demo_view(s);
    if (v == nullptr) return;
    for (const Q3ScoreLine& line : v->scores)
      if (line.client >= 0 && line.client < 32) {
        told_ |= 1U << line.client;
        pings_[static_cast<size_t>(line.client)] = line.ping;
      }
    if (v->player.client >= 0 && v->player.client < 32) told_ |= 1U << v->player.client;
    r.scores_told = told_;
  }

  void frame(DemoGather& g, const Demo& d) override {
    const DemoState& s = d.state;
    const Q3DemoView* v = q3_demo_view(s);
    if (v == nullptr) return;
    begins(g, *v);
    deaths(g, s);
    const bool teams = v->game_type >= gc::kQ3GameTeam;
    if (teams)  // the last capture's points come with the closing screen
      if (GatherMatch* m = g.running() != nullptr ? g.running() : g.ended()) {
        if (v->leader != kUnsent) g.team_score(*m, "red", v->leader);
        if (v->runner_up != kUnsent) g.team_score(*m, "blue", v->runner_up);
      }
    if (!s.following && s.player >= 0 && s.player < 32)
      if (const int p = g.seated(static_cast<size_t>(s.player)); p >= 0) recorder_ = p;
    watches_ = watches_ && s.following;
    GatherMatch* m = g.running();
    if (m == nullptr) return;
    m->mode = mode_of(v->game_type);
    if (v->game_type == gc::kQ3GameSinglePlayer) m->mode_name = "Single Player";
    m->teamplay = teams;
    const int64_t score =
        v->game_type >= gc::kQ3GameCaptureTheFlag ? v->capture_limit : v->frag_limit;
    if (score > 0) m->limit_score = score;
    if (const int64_t n = std::atoll(stated(s, "timelimit").c_str()); n > 0) m->limit_s = n * 60;
    for (GatherRow& r : m->rows)
      for (size_t k = 0; k < 32; k++) {
        if (g.seated(k) != static_cast<int>(r.person)) continue;
        const Q3PlayerCard& card = v->cards[k];
        g.people[r.person].bot = card.bot_skill > 0;
        if (card.handicap > 0 && card.handicap != 100) r.told.handicap_pct = card.handicap;
      }
  }

  void close(DemoGather& g, const Demo&) override {
    g.dated(demo_named_date(file_name_), 0, md::kInferred);
  }

  void finish(DemoGather&, const Demo& d, md::Demo& out) override {
    const DemoState& s = d.state;
    out.game = "quake3";
    md::HowRecorded& how = out.recording ? *out.recording : out.recording.emplace();
    if (!how.type) {
      const size_t dot = file_name_.rfind(".dm");
      how.type = dot == std::string::npos ? "dm_68" : file_name_.substr(dot + 1);
    }
    if (s.protocol > 0) how.protocol = int64_t{s.protocol};
    how.view = watches_ ? "spectator" : "player";
    if (recorder_ >= 0) how.seen_by = {{int64_t{recorder_} + 1}};
    const std::string mod = stated(s, "gamename");
    if (!mod.empty() && mod != "baseq3") out.mod.emplace().id = mod;
    static constexpr std::string_view kElsewhere[] = {"sv_hostname", "version",  "mapname",
                                                      "gamename",    "protocol", "g_gametype"};
    add_demo_server(*this, stated(s, "sv_hostname"), stated(s, "version"), s.serverinfo, kElsewhere,
                    out);
  }

 private:
  void begins(DemoGather& g, const Q3DemoView& v) {
    if (v.warm_up != 0) g.waiting();
    if (v.fights != fights_ || (warm_ && v.warm_up == 0)) {
      if (warm_ || v.fights > fights_) g.begin_match();
    } else if (!seen_ && v.warm_up == 0 && v.server_time - v.level_start > kGoingMs) {
      g.going_already();
    }
    seen_ = true;
    fights_ = v.fights;
    warm_ = v.warm_up != 0;
  }

  void deaths(DemoGather& g, const DemoState& s) {
    const auto fresh = static_cast<size_t>(
        std::min<int64_t>(s.notices_taken - notices_, static_cast<int64_t>(s.notices.size())));
    notices_ = s.notices_taken;
    for (size_t i = s.notices.size() - fresh; i < s.notices.size(); i++) {
      const DemoNotice& n = s.notices[i];
      if (n.victim < 0) continue;
      const std::string_view what = n.what;
      const bool weapon = what != "telefrag" && what != "world" && what != "self";
      g.death_told(static_cast<size_t>(n.victim), n.killer, weapon ? what : std::string_view());
    }
  }

  std::string file_name_;
  std::array<std::string, 32> teams_;
  std::array<int, 32> pings_{};
  uint32_t told_ = 0;
  int level_ = -1, recorder_ = -1;
  int64_t notices_ = 0;
  int32_t fights_ = 0;
  bool warm_ = false, seen_ = false, watches_ = true;
};

constexpr std::string_view kEndings[] = {".dm_66", ".dm_67", ".dm_68", ".dm_48", ".dm3"};

bool mine(std::span<const uint8_t>, std::string_view name) { return demo_ending(name, kEndings); }

// `.dm_66` to `.dm_68`: messages, each its number, its size and its bytes, then both -1.
bool close_dm68(std::vector<uint8_t>& demo, std::string& error) {
  constexpr uint32_t kEnd = 0xFFFFFFFFu;
  size_t at = 0;
  while (at + 8 <= demo.size()) {
    const uint32_t n = demo_u32(demo, at + 4);
    const bool mark = n == kEnd && demo_u32(demo, at) == kEnd;
    at += 8;
    if (mark && at == demo.size()) return true;
    if (n > demo.size() - at) {
      error = mark ? "something follows its end mark"
                   : "it breaks off inside a message, so nothing can be put after it";
      return false;
    }
    at += n;
  }
  if (at != demo.size() || at == 0) {
    error = "it breaks off inside a message, so nothing can be put after it";
    return false;
  }
  put_demo_u32(demo, kEnd);
  put_demo_u32(demo, kEnd);
  return true;
}

}  // namespace

bool q3_metadata_embed(std::vector<uint8_t>& file, std::string_view name, const md::Demo& demo,
                       std::string& error) {
  static constexpr std::string_view kTakes[] = {".dm_66", ".dm_67", ".dm_68"};
  if (demo_ending(name, kTakes)) return embed_bare(file, demo, &close_dm68, error);
  error = "only a .dm_66, .dm_67 or .dm_68 has a place for it among Quake III Arena's demos";
  return false;
}

std::string q3_plain_name(std::string_view raw) {
  std::string out;
  for (size_t i = 0; i < raw.size(); i++) {
    if (raw[i] == '^' && i + 1 < raw.size() && raw[i + 1] != '^') {
      i++;
      continue;
    }
    const auto c = static_cast<unsigned char>(raw[i]);
    if (c >= ' ' && c < 127) out += raw[i];
  }
  return out;
}

std::unique_ptr<DemoWords> q3_metadata_words(const Demo&, std::string_view name) {
  return std::make_unique<Q3Words>(name);
}

const md::DemoReader kQ3MetadataReader{
    .endings = kEndings, .mine = &mine, .read = &read_demo_metadata, .embed = &q3_metadata_embed};

}  // namespace shooters_edge::client
