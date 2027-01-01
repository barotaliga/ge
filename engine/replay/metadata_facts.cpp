// ge:summary The demo list's facts from metadata: one match shown, unknown figures left unknown
// ge:keywords demo-metadata recording-facts library scoreboard spectators colours
// ge:skill replay
// ge:test tests/replay_metadata_facts_test.cpp
#include "replay/metadata_facts.hpp"

#include <algorithm>

namespace ge::replay::metadata {

namespace {

int32_t figure(const Whole& v) {
  if (!v) return kNoFigure;
  return static_cast<int32_t>(std::clamp<int64_t>(*v, kNoFigure + 1, INT32_MAX));
}

uint8_t colour(const std::optional<std::vector<int64_t>>& c, size_t i) {
  if (!c || i >= c->size()) return 0;
  return static_cast<uint8_t>(std::clamp<int64_t>((*c)[i], 0, 15));
}

// The ping of somebody who watched `m`: of the last stretch as a spectator that reaches into it.
int32_t watched_with(const Player& p, const Match* m) {
  const int64_t from = m ? m->start_ms.value_or(0) : 0;
  const int64_t to = m ? m->end_ms.value_or(INT64_MAX) : INT64_MAX;
  int32_t ping = kNoFigure;
  for (const Stretch& s : known(p.present))
    if (s.as == "spectator" && s.from_ms < to && s.to_ms > from) ping = figure(s.ping_ms);
  return ping;
}

}  // namespace

const Match* shown_match(const Demo& demo) {
  const std::vector<Match>& all = known(demo.matches);
  if (all.empty()) return nullptr;
  for (auto m = all.rbegin(); m != all.rend(); ++m)
    if (m->end.value_or("aborted") != "aborted" && !m->cut_end.value_or(false)) return &*m;
  return &all.back();
}

RecordingFacts facts_of(const Demo& demo) {
  RecordingFacts f;
  if (demo.recording) f.format = demo.recording->type.value_or("");
  f.game = demo.game.value_or("");
  if (demo.event) {
    f.event = demo.event->name.value_or("");
    if (demo.event->stage) f.event += (f.event.empty() ? "" : " ") + *demo.event->stage;
  }
  if (demo.server) f.server = demo.server->name.value_or("");
  if (demo.start) f.start_s = date_seconds(*demo.start).value_or(0);
  f.duration_ms = demo.duration_ms.value_or(-1);
  if (demo.recording && demo.recording->seen_by && demo.recording->seen_by->size() == 1)
    if (const Player* p = demo.player(demo.recording->seen_by->front())) f.recorder = p->name;
  if (demo.maps && !demo.maps->empty()) f.map = demo.maps->front();

  const Match* m = shown_match(demo);
  std::vector<int64_t> played;
  if (m) {
    f.map = m->map;
    f.map_title = m->map_title.value_or("");
    f.mode = m->mode_name ? *m->mode_name : m->mode.value_or("");
    f.teamplay = m->teams && !m->teams->empty();
    if (m->teams)
      for (const Team& t : *m->teams) f.teams.push_back({t.name, figure(t.score)});
    if (m->players)
      for (const MatchPlayer& row : *m->players) {
        RecordedPlayer r;
        if (const Player* p = demo.player(row.player)) {
          r.name = p->name;
          r.top = colour(p->colors, 0);
          r.bottom = colour(p->colors, 1);
        }
        r.team = row.team.value_or("");
        r.score = figure(row.score);
        r.deaths = figure(row.deaths);
        r.ping = figure(row.ping_ms);
        if (row.played_ms) r.minutes = figure(Whole((*row.played_ms + 30000) / 60000));
        f.players.push_back(std::move(r));
        played.push_back(row.player);
      }
  }
  // Those who only watched stand below.
  if (demo.players)
    for (const Player& p : *demo.players) {
      if (std::find(played.begin(), played.end(), p.id) != played.end()) continue;
      const bool ever = p.present && std::any_of(p.present->begin(), p.present->end(),
                                                 [](const Stretch& s) { return s.as == "player"; });
      RecordedPlayer r;
      r.name = p.name;
      r.spectator = p.present && !ever;
      if (m && m->players && !r.spectator) continue;  // played another match of the file
      if (r.spectator) r.ping = watched_with(p, m);
      f.players.push_back(std::move(r));
    }
  return f;
}

}  // namespace ge::replay::metadata
