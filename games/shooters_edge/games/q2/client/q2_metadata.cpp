// Quake II's recordings read into metadata (q2_metadata.hpp).
//
// ge:summary Quake II's recordings read into demo metadata: boards, sides, campaign, phases
// ge:keywords quake2 demo-metadata dm2 mvd2 scoreboard layout campaign ctf captures match-status
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_games_test.cpp
#include "shooters_edge/games/q2/client/q2_metadata.hpp"

#include <array>
#include <cstdlib>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo_embed.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/client/q2_demo_board.hpp"

namespace shooters_edge::client {

namespace {

// The status bar's figures (the player's 32 stats).
constexpr size_t kFrags = 14, kRedCaptures = 18, kBlueCaptures = 20;

std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}
int64_t stated_number(const DemoState& s, std::string_view key) {
  return std::atoll(stated(s, key).c_str());
}

// The side a skin wears; "" none.
std::string side_of(std::string_view look) {
  if (look.ends_with("/ctf_r")) return "red";
  return look.ends_with("/ctf_b") ? "blue" : "";
}

class Q2Words final : public DemoWords {
 public:
  Q2Words(const Demo& d, std::string_view file_name) : file_name_(file_name) {
    if (d.state.module != nullptr && d.state.module->obituaries != nullptr)
      d.state.module->obituaries(book);
  }

  std::string_view weapon(std::string_view key) override {
    if (key == "bl") return "blaster";
    if (key == "grenade") return "grenades";
    return key;
  }

  void roster(const DemoState& s, DemoRoster& r) override {
    if (s.levels != level_) {
      level_ = s.levels;
      scores_ = {};
      told_ = 0;
      layout_.clear();
    }
    ctf_ = false;
    for (size_t k = 0; k < sides_.size(); k++) {
      sides_[k] = s.names[k].empty() ? std::string() : side_of(s.looks[k]);
      ctf_ = ctf_ || !sides_[k].empty();
    }
    r.teams = &sides_;
    if (campaign(s)) {
      r.scores_told = 0;
      return;
    }
    if (s.scores_told) return;  // the shared state has them all
    if (s.layout != layout_) {
      layout_ = s.layout;
      std::vector<Q2BoardRow> rows;
      q2_board_rows(layout_, rows);
      for (const Q2BoardRow& row : rows)
        if (row.slot >= 0 && row.slot < 32) {
          put(static_cast<size_t>(row.slot), row.score);
          pings_[static_cast<size_t>(row.slot)] = row.ping;
        }
    }
    if (s.player >= 0 && s.player < 32) put(static_cast<size_t>(s.player), s.q2_stats[kFrags]);
    r.scores = &scores_;
    r.pings = &pings_;
    r.scores_told = told_;
  }

  void frame(DemoGather& g, const Demo& d) override {
    const DemoState& s = d.state;
    if (s.player >= 0 && s.player < 32) {
      const auto own = static_cast<size_t>(s.player);
      if (const int p = g.seated(own); p >= 0) recorder_ = p;
      if (!s.following) {
        const int32_t health = s.stats[kStatHealth];
        if (health_ > 0 && health <= 0) g.death_seen(own);
        health_ = health;
      }
    }
    phases(g, d);
    GatherMatch* m = g.running();
    if (m == nullptr) return;
    if (campaign(s)) {
      m->mode = s.max_clients > 1 || d.max_clients > 1 ? "coop" : "single";
      m->scored = true;
      if (const std::string skill = stated(s, "skill"); !skill.empty())
        m->level.emplace().skill = std::atoll(skill.c_str());
      return;
    }
    if (const int64_t n = stated_number(s, "timelimit"); n > 0) m->limit_s = n * 60;
    if (const int64_t n = stated_number(s, ctf_ ? "capturelimit" : "fraglimit"); n > 0)
      m->limit_score = n;
    if (!ctf_) return;
    m->mode = "ctf";
    m->teamplay = true;
    m->teams_sum = false;
    g.team_score(*m, "red", s.q2_stats[kRedCaptures]);
    g.team_score(*m, "blue", s.q2_stats[kBlueCaptures]);
  }

  void level_over(DemoGather&, GatherMatch& m, const DemoState& next) override {
    if (m.mode == "single" || m.mode == "coop") m.end = campaign_end(m, next);
  }

  void close(DemoGather& g, const Demo&) override {
    g.dated(demo_named_date(file_name_), 0, md::kInferred);
  }

  void finish(DemoGather&, const Demo& d, md::Demo& out) override {
    const DemoState& s = d.state;
    out.game = "quake2";
    md::HowRecorded& how = out.recording ? *out.recording : out.recording.emplace();
    const bool multi = !d.multiview_source.empty() || s.format == DemoFormat::q2_multiview;
    if (!how.type) how.type = multi ? "mvd2" : "dm2";
    if (s.protocol > 0) how.protocol = int64_t{s.protocol};
    how.view = multi ? "multiview" : "player";
    if (!multi && recorder_ >= 0) how.seen_by = {{int64_t{recorder_} + 1}};
    if (!s.game.empty() && s.game != "baseq2") out.mod.emplace().id = s.game;
    static constexpr std::string_view kElsewhere[] = {"hostname", "version", "mapname", "skill",
                                                      "gamename", "game",    "gamedate"};
    add_demo_server(*this, stated(s, "hostname"), stated(s, "version"), s.serverinfo, kElsewhere,
                    out);
  }

 private:
  void put(size_t slot, int32_t score) {
    scores_[slot] = score;
    told_ |= 1U << slot;
  }

  // What our servers say of the match in the recording itself.
  void phases(DemoGather& g, const Demo& d) {
    if (!d.match_told || d.match_status == phase_) return;
    const std::string before = std::exchange(phase_, d.match_status);
    if (phase_ == "Standby" || phase_ == "Countdown") {
      if (GatherMatch* m = g.running(); m != nullptr && (m->told_begin || m->going_already))
        g.end_match("aborted");
      g.waiting();
    } else if (phase_ == "In progress") {
      if (before.empty())
        g.going_already();
      else
        g.begin_match();
    } else if (phase_ == "End") {
      g.end_match();
    }
  }

  // The settings say, or the status bar: a deathmatch's counts frags.
  static bool campaign(const DemoState& s) {
    if (const std::string dm = stated(s, "deathmatch"); !dm.empty()) return dm == "0";
    if (s.max_clients <= 1 && s.players.size() <= 1) return true;
    return !s.status_bar.empty() && s.game != "ctf" &&
           s.status_bar.find(" 14 ") == std::string::npos;
  }

  std::string file_name_, layout_, phase_;
  std::array<std::string, 32> sides_;
  std::array<int32_t, 32> scores_{};
  std::array<int, 32> pings_{};
  uint32_t told_ = 0;
  int level_ = -1, recorder_ = -1;
  int32_t health_ = 0;
  bool ctf_ = false;
};

constexpr std::string_view kEndings[] = {".dm2", ".mvd2"};

bool mine(std::span<const uint8_t> file, std::string_view name) {
  return demo_ending(name, kEndings) ||
         (file.size() > 4 && file[0] == 'M' && file[1] == 'V' && file[2] == 'D' && file[3] == '2');
}

// `.dm2`: messages, each its size and its bytes, then a size of -1. A `.mvd2` has no place for it.
bool close_dm2(std::vector<uint8_t>& demo, std::string& error) {
  size_t at = 0;
  while (at + 4 <= demo.size()) {
    const uint32_t n = demo_u32(demo, at);
    at += 4;
    if (n == 0xFFFFFFFFu && at == demo.size()) return true;
    if (n > demo.size() - at) {
      error = n == 0xFFFFFFFFu ? "something follows its end mark"
                               : "it breaks off inside a message, so nothing can be put after it";
      return false;
    }
    at += n;
  }
  if (at != demo.size() || at == 0) {
    error = "it breaks off inside a message, so nothing can be put after it";
    return false;
  }
  put_demo_u32(demo, 0xFFFFFFFFu);
  return true;
}

}  // namespace

bool q2_metadata_embed(std::vector<uint8_t>& file, std::string_view name, const md::Demo& demo,
                       std::string& error) {
  static constexpr std::string_view kTakes[] = {".dm2"};
  if (demo_ending(name, kTakes)) return embed_bare(file, demo, &close_dm2, error);
  error = "only a .dm2 has a place for it among Quake II's demos";
  return false;
}

std::unique_ptr<DemoWords> q2_metadata_words(const Demo& d, std::string_view name) {
  return std::make_unique<Q2Words>(d, name);
}

const md::DemoReader kQ2MetadataReader{
    .endings = kEndings, .mine = &mine, .read = &read_demo_metadata, .embed = &q2_metadata_embed};

}  // namespace shooters_edge::client
