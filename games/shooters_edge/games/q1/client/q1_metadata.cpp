// Quake's recordings read into metadata (q1_metadata.hpp).
//
// ge:summary Quake's .dem recordings read into demo metadata: names, frags, colours, levels
// ge:keywords quake demo-metadata dem campaign deathmatch frags_set names_set level-end
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_games_test.cpp
#include "shooters_edge/games/q1/client/q1_metadata.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>

#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/profiles/words.hpp"

namespace shooters_edge::client {

namespace {

constexpr int kLeastTeams = 4;  // who scored, before two colours are taken for teams

// The trousers' colours as players call them.
std::string colour_name(int c) {
  static constexpr const char* kNames[] = {"white",   "brown", "lavender", "green",  "red",
                                           "mustard", "pink",  "tan",      "purple", "magenta",
                                           "grey",    "teal",  "yellow",   "blue"};
  return c >= 0 && c < static_cast<int>(std::size(kNames)) ? kNames[c] : "other";
}

class Q1Words final : public DemoWords {
 public:
  explicit Q1Words(std::string_view file_name) : file_name_(file_name) {
    for (const profiles::WordRow& w : profiles::kQ1ServerWords) book.add(w.key, w.text);
  }

  std::string_view weapon(std::string_view key) override {
    if (key == "discharge") return "lg";
    return key == "tele" || key == "squish" || key == "other" ? std::string_view() : key;
  }

  void roster(const DemoState& s, DemoRoster& r) override {
    if (s.levels != level_) {
      level_ = s.levels;
      names_ = {};
      frags_ = {};
      health_ = 0;
    }
    for (const auto& [slot, name] : s.names_set)
      if (slot >= 0 && slot < 32) names_[static_cast<size_t>(slot)] = name;
    for (const auto& [slot, frags] : s.frags_set)
      if (slot >= 0 && slot < 32) frags_[static_cast<size_t>(slot)] = frags;
    r.names = &names_;
    r.scores = &frags_;
    if (campaign(s)) r.scores_told = 0;
  }

  void frame(DemoGather& g, const Demo& d) override {
    const DemoState& s = d.state;
    const int own = s.view_entity - 1;
    if (own >= 0 && own < s.max_clients) {
      if (const int p = g.seated(static_cast<size_t>(own)); p >= 0) recorder_ = p;
      const int32_t health = s.stats[kStatHealth];
      if (health_ > 0 && health <= 0) g.death_seen(static_cast<size_t>(own));
      health_ = health;
    }
    GatherMatch* m = g.running();
    if (m == nullptr) return;
    for (const GatherRow& r : m->rows)
      if (const int slot = slot_of(g, r.person); slot >= 0)
        trousers_[r.person] = s.bottom[static_cast<size_t>(slot)];
    if (!campaign(s)) return;
    m->mode = s.max_clients > 1 ? "coop" : "single";
    md::Level& l = m->level ? *m->level : m->level.emplace();
    l.monsters = s.stats[kStatMonsters];
    l.monsters_total = s.stats[kStatTotalMonsters];
    l.secrets = s.stats[kStatSecrets];
    l.secrets_total = s.stats[kStatTotalSecrets];
    if (*l.monsters > 0) m->scored = true;
    if (s.intermission) {
      m->intermission_s = g.now_s();
      m->scored = true;  // finished, however short
      g.end_match("completed");
    }
  }

  void level_over(DemoGather&, GatherMatch& m, const DemoState& next) override {
    if (m.level) {
      m.end = campaign_end(m, next);
    } else {
      sides(m);
    }
  }

  void close(DemoGather& g, const Demo&) override {
    for (GatherMatch* m : {g.running(), g.ended()})
      if (m != nullptr && !m->level) sides(*m);
    g.dated(demo_named_date(file_name_), 0, md::kInferred);
  }

  void finish(DemoGather&, const Demo& d, md::Demo& out) override {
    out.game = "quake";
    md::HowRecorded& how = out.recording ? *out.recording : out.recording.emplace();
    if (!how.type) how.type = "dem";
    if (d.state.protocol > 0) how.protocol = int64_t{d.state.protocol};
    how.view = "player";
    if (recorder_ >= 0) how.seen_by = {{int64_t{recorder_} + 1}};
  }

 private:
  static bool campaign(const DemoState& s) { return s.max_clients <= 1 || s.game_type == 0; }

  static int slot_of(const DemoGather& g, size_t person) {
    for (size_t k = 0; k < 32; k++)
      if (g.seated(k) == static_cast<int>(person)) return static_cast<int>(k);
    return -1;
  }

  // Two teams, when the trousers of those who scored say so. (Who only watches stands on the
  // server like a player, in colours of his own and with no frags.)
  void sides(GatherMatch& m) const {
    std::map<int, int> count;
    int scorers = 0;
    for (const GatherRow& r : m.rows) {
      const auto c = trousers_.find(r.person);
      if (c == trousers_.end() || r.score.value_or(0) == 0) continue;
      count[c->second]++;
      scorers++;
    }
    if (scorers < kLeastTeams || count.size() != 2 ||
        std::ranges::any_of(count, [](const auto& c) { return c.second < 2; }))
      return;
    m.teamplay = true;
    for (GatherRow& r : m.rows)
      if (const auto c = trousers_.find(r.person);
          c != trousers_.end() && count.contains(c->second))
        r.raw_team = colour_name(c->second);
  }

  std::string file_name_;
  std::array<std::string, 32> names_;
  std::array<int32_t, 32> frags_{};
  std::map<size_t, int> trousers_;  // by person
  int level_ = -1, recorder_ = -1;
  int32_t health_ = 0;
};

constexpr std::string_view kEndings[] = {".dem", ".dz"};

bool mine(std::span<const uint8_t>, std::string_view name) { return demo_ending(name, kEndings); }

}  // namespace

std::unique_ptr<DemoWords> q1_metadata_words(std::string_view name) {
  return std::make_unique<Q1Words>(name);
}

const md::DemoReader kQ1MetadataReader{
    .endings = kEndings, .mine = &mine, .read = &read_demo_metadata, .embed = &q1_metadata_embed};

}  // namespace shooters_edge::client
