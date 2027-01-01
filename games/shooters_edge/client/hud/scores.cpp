// What the scores key shows, read off the game playing (scores.hpp).
//
// ge:summary Reads the scoreboard's rows and the level's statistics off the listen server
// ge:keywords scores_of level_stats_of scores_screen userinfo frags-field entered_at draw_scores
// ge:skill ui shooter
// ge:test tests/shooters_edge_scores_test.cpp
#include "shooters_edge/client/hud/scores.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

namespace shooters_edge::client {

namespace {

int number_of(const std::string& s) { return s.empty() ? 0 : std::atoi(s.c_str()); }

void clock_of(double seconds, int& minutes, int& secs) {
  const auto whole = static_cast<int64_t>(std::floor(std::max(seconds, 0.0)));
  minutes = static_cast<int>(whole / 60);
  secs = static_cast<int>(whole % 60);
}

}  // namespace

menu::Scoreboard scores_of(const Listen& l) {
  menu::Scoreboard b;
  if (l.server == nullptr) return b;
  const sv::RulesCommon& s = *l.server;
  const ge::console::Cvar* tp = s.cvars.find("teamplay");
  b.teamplay = tp != nullptr && tp->on();
  clock_of(s.sv.time - l.entered_at, b.minutes, b.seconds);
  for (int slot = 0; slot < sh::kMaxClients; slot++) {
    const sv::ClientInfo& c = s.clients[slot];
    if (!c.active) continue;
    menu::ScoreRow r;
    r.name = sv::info_value(c.userinfo, "name");
    if (r.name.empty()) continue;
    r.team = sv::info_value(c.userinfo, "team");
    r.spectator = c.spectator || !sv::info_value(c.userinfo, "*spectator").empty();
    r.score = static_cast<int>(field_named(l, slot + 1, "frags"));
    r.ping_ms = c.ping_ms;
    r.minutes = static_cast<int>(std::max(0.0, s.sv.time - c.entered_at) / 60);
    r.local = slot == 0;
    b.add(std::move(r), {number_of(sv::info_value(c.userinfo, "topcolor")),
                         number_of(sv::info_value(c.userinfo, "bottomcolor")),
                         slot < 32 && (l.muted >> slot & 1u) != 0});
  }
  return b;
}

bool teammate_in_game(const menu::Scoreboard& board) {
  if (!board.teamplay) return false;
  const menu::ScoreRow* me = nullptr;
  for (const menu::ScoreRow& r : board.rows)
    if (r.local) me = &r;
  if (me == nullptr || me->spectator) return false;
  for (const menu::ScoreRow& r : board.rows)
    if (!r.local && !r.spectator && r.team == me->team) return true;
  return false;
}

menu::LevelStats level_stats_of(const Listen& l) {
  menu::LevelStats st;
  const CampaignView& c = l.campaign;
  // A single-player program's level time is the server's clock itself (it starts each map at
  // 1 s, and a load carries the saved clock on), as the original's solo panel and intermission
  // show it.
  const double start = l.campaign_host != nullptr ? 0.0 : l.entered_at;
  if (c.end == LevelEnd::none && l.server != nullptr) {
    CampaignView now = c;
    now.ended_at = l.server->sv.time;
    completed_time(now, start, st.minutes, st.seconds);
  } else {
    completed_time(c, start, st.minutes, st.seconds);
  }
  st.secrets = static_cast<int>(c.secrets);
  st.total_secrets = static_cast<int>(c.total_secrets);
  st.kills = static_cast<int>(c.monsters);
  st.total_kills = static_cast<int>(c.total_monsters);
  return st;
}

ScoresScreen scores_screen(const Listen& l, bool held, bool teams_held) {
  if (l.server == nullptr) return ScoresScreen::none;
  // Rules that draw their own screens (Quake II's layout, TAB bound to `inven` by its config).
  if (listen_own_screens(l)) return ScoresScreen::none;
  // A single-player program's player: the solo panel while the scores key is held, and in place
  // of the status bar while he is dead.
  if (l.campaign_host)
    return (held || teams_held || player_state(l).dead) && l.campaign.end == LevelEnd::none
               ? ScoresScreen::solo
               : ScoresScreen::none;
  if (teams_held) return ScoresScreen::teams;
  if (held) return ScoresScreen::players;
  const PlayerState p = player_state(l);
  if (p.dead) return ScoresScreen::teams;
  return ScoresScreen::none;
}

// A campaign's figures: its strip in the status bar's place, the level card over it when asked.
// The modern card already holds the strip's figures; where the strip would lie on the HUD's own
// (`bar_unit` below 0) the card says them alone.
static void draw_solo(ge::ui::DrawList& dl, const menu::ClassicArt& art, int w, int h,
                      std::string_view title, const menu::LevelStats& st, float bar_unit,
                      bool level_stats) {
  const bool strip = bar_unit >= 0 && (!level_stats || !art.glyphs.empty());
  if (level_stats || !strip) menu::draw_level_stats(dl, art, w, h, title, st);
  if (strip) menu::draw_solo_scorebar(dl, art, w, h, title, st, bar_unit);
}

void draw_scores(ge::ui::DrawList& dl, const Listen& l, const shooters_edge::menu::ClassicArt& art,
                 int w, int h, bool held, bool level_stats, shooters_edge::menu::BoardView& board,
                 bool teams_held, bool show_pause, double print_speed, float bar_unit) {
  const CampaignView& c = l.campaign;
  // The game paused (`pause`): its picture, over whatever else is drawn below.
  // Rules with their own campaign in the listen server (Quake II's) have it a little lower.
  const bool own_rules =
      l.rules != nullptr && l.rules->calls != nullptr && l.rules->calls->own_words;
  if (show_pause && (l.campaign_host || own_rules) && l.server != nullptr && l.server->paused)
    menu::draw_plaque(dl, art, w, h, "pause", !l.campaign_host);
  if (l.campaign_host && c.end == LevelEnd::intermission) {
    menu::draw_intermission(dl, art, w, h, level_stats_of(l));
    return;
  }
  if (l.campaign_host && c.end != LevelEnd::none) {
    const double now = l.server != nullptr ? l.server->sv.time : c.ended_at;  // its text typed out
    menu::draw_level_text(dl, art, w, h, c.text, typed_chars(c, now, print_speed),
                          c.end == LevelEnd::finale);
    return;
  }
  switch (scores_screen(l, held, teams_held)) {
    case ScoresScreen::solo: {
      const menu::LevelStats st = level_stats_of(l);
      draw_solo(dl, art, w, h, map_title(l), st, bar_unit, level_stats);
      break;
    }
    case ScoresScreen::players: {
      const menu::Scoreboard b = scores_of(l);
      menu::draw_scoreboard(dl, art, w, h, b, board);
      if (bar_unit >= 0) menu::draw_scorebar(dl, art, w, h, b, bar_unit);
      break;
    }
    case ScoresScreen::teams: {
      const menu::Scoreboard b = scores_of(l);
      menu::draw_team_scoreboard(dl, art, w, h, b, board);
      if (bar_unit >= 0) menu::draw_scorebar(dl, art, w, h, b, bar_unit);
      break;
    }
    case ScoresScreen::none:
      break;
  }
}

bool draw_joined_level_end(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                           int w, int h, double print_speed) {
  if (!ds.intermission || ds.ended_at < 0) return false;
  // A match's end is its scoreboard's, whether the server's info or its first message says so.
  if (ds.game_type == 1 && ds.max_clients > 1) return false;
  for (const auto& [key, value] : ds.serverinfo)
    if (key == "deathmatch" && number_of(value) != 0) return false;
  if (!ds.finale.empty() && ds.finale_at >= 0) {
    const double typed = std::max(0.0, (ds.time - ds.finale_at) * print_speed);
    menu::draw_level_text(dl, art, w, h, ds.finale, static_cast<size_t>(typed), true);
    return true;
  }
  menu::LevelStats st;
  clock_of(ds.ended_at, st.minutes, st.seconds);
  st.total_secrets = ds.stats[11];
  st.total_kills = ds.stats[12];
  st.secrets = ds.stats[13];
  st.kills = ds.stats[14];
  menu::draw_intermission(dl, art, w, h, st);
  return true;
}

bool watched_match(const DemoState& ds) {
  for (const auto& [key, value] : ds.serverinfo)
    if (key == "deathmatch") return number_of(value) != 0;
  return ds.max_clients > 1;
}

menu::Scoreboard scores_of(const DemoState& ds) {
  menu::Scoreboard b;
  for (const auto& [key, value] : ds.serverinfo)
    if (key == "teamplay") b.teamplay = number_of(value) != 0;
  clock_of(ds.time, b.minutes, b.seconds);
  for (size_t slot = 0; slot < ds.names.size(); slot++) {
    if (ds.names[slot].empty()) continue;
    menu::ScoreRow r;
    r.name = ds.names[slot];
    r.score = ds.frags[slot];
    r.team = ds.teams[slot];
    r.spectator = ds.spectator[slot];
    r.ping_ms = ds.ping[slot];
    r.loss_pct = ds.loss[slot];
    r.minutes = static_cast<int>(std::max(0.0, ds.time - ds.entered[slot]) / 60);
    r.local = static_cast<int>(slot) == ds.player;
    b.add(std::move(r), {ds.top[slot], ds.bottom[slot], slot < 32 && (ds.muted >> slot & 1u) != 0});
  }
  return b;
}

ScoresScreen watched_scores_screen(const DemoState& ds, bool held, bool teams_held) {
  if (ds.protocol == 34 || ds.map.empty()) return ScoresScreen::none;
  if (ds.module_view != nullptr) return ScoresScreen::none;  // it draws its own board
  // His own death; a watcher's screen is not the dead player's.
  const size_t me = static_cast<size_t>(std::clamp(ds.player, 0, 31));
  const bool dead = ds.format != DemoFormat::multiview && !ds.spectator[me] && !ds.eye_unset &&
                    ds.stats[kStatHealth] <= 0;
  if (!watched_match(ds))
    return (held || teams_held || dead) && !ds.intermission ? ScoresScreen::solo
                                                            : ScoresScreen::none;
  if (teams_held) return ScoresScreen::teams;
  if (held) return ScoresScreen::players;
  return dead || ds.intermission ? ScoresScreen::teams : ScoresScreen::none;
}

void draw_watched_scores(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                         int w, int h, bool held, bool teams_held, menu::BoardView& board,
                         float bar_unit, bool level_stats) {
  const ScoresScreen screen = watched_scores_screen(ds, held, teams_held);
  if (screen == ScoresScreen::none) return;
  if (screen == ScoresScreen::solo) {
    menu::LevelStats st;
    clock_of(ds.time, st.minutes, st.seconds);
    st.total_secrets = ds.stats[kStatTotalSecrets];
    st.total_kills = ds.stats[kStatTotalMonsters];
    st.secrets = ds.stats[kStatSecrets];
    st.kills = ds.stats[kStatMonsters];
    const std::string& title = ds.title.empty() ? ds.map : ds.title;
    draw_solo(dl, art, w, h, title, st, bar_unit, level_stats);  // as on a map played here
    return;
  }
  const menu::Scoreboard b = scores_of(ds);
  if (screen == ScoresScreen::teams)
    menu::draw_team_scoreboard(dl, art, w, h, b, board);
  else
    menu::draw_scoreboard(dl, art, w, h, b, board);
  if (bar_unit >= 0) menu::draw_scorebar(dl, art, w, h, b, bar_unit);
}

void draw_watched_screens(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                          int w, int h, double print_speed, const ControlSettings& keys,
                          menu::BoardView& board, float bar_unit, bool scores_on,
                          bool level_stats) {
  if (draw_joined_level_end(dl, ds, art, w, h, print_speed)) return;
  if (scores_on)
    draw_watched_scores(dl, ds, art, w, h, scores_held(keys), team_scores_held(keys), board,
                        bar_unit, level_stats);
  // A spectator following nobody: his strip in the bar's place, over the scores' strip too.
  const size_t me = static_cast<size_t>(std::clamp(ds.player, 0, 31));
  if (ds.protocol != 34 && !ds.map.empty() && ds.spectator[me] && !ds.following)
    menu::draw_spectator_bar(dl, art, w, h, std::max(bar_unit, 0.0f));
}

}  // namespace shooters_edge::client
