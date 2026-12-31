// The recorded matches of Quake III Arena's rules, the plans (q3_scenarios.hpp): each
// scenario's timed lines for its scripted players (free for all, limits, duel, teams, flags,
// words, tricks) and how a stage plays them.
//
// ge:summary Quake III Arena's scenario plans: each match's timed lines for the scripted players
// ge:keywords q3 scenarios plan scripted-players fight walk-to restart next-map kick
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#include "shooters_edge/games/q3/server/q3_scenarios_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_scenarios;

namespace detail::q3_scenarios {

void run_rows(Q3Stage& s, std::span<const Row> rows) {
  for (const Row& r : rows) {
    if (r.frame != s.frame) continue;
    const std::string_view line = r.line;
    if (line.starts_with("+join ") || line.starts_with("+local ")) {
      const std::string_view rest = line.substr(line.find(' ') + 1);
      const size_t cut = rest.find('\\');
      s.join(r.client, rest.substr(0, cut),
             cut == rest.npos ? std::string_view{} : rest.substr(cut), line[1] == 'l');
    } else if (line.starts_with("+hold ")) {
      const std::vector<std::string_view> w = ge::gen3::split_words(line);
      s.hold_weapon[r.client] = ge::gen3::read_int(w[1]);
      s.hold_buttons[r.client] = ge::gen3::read_int(w[2]);
      s.hold_until[r.client] = s.frame + ge::gen3::read_int(w[3]);
    } else if (line.starts_with("+peace ")) {
      s.peace_until = s.frame + ge::gen3::read_int(line.substr(7));
    } else if (line.starts_with("+info ")) {
      s.retell(r.client, line.substr(6));
    } else if (line == "+leave") {
      s.leave(r.client);
    } else if (line.starts_with("+walk ")) {
      const std::vector<std::string_view> w = ge::gen3::split_words(line);
      s.errand[r.client] = sh::Vec3f{ge::gen3::read_float(w[1]), ge::gen3::read_float(w[2]),
                                     ge::gen3::read_float(w[3])};
      s.errand_until[r.client] = s.frame + ge::gen3::read_int(w[4]);
    } else if (r.client < 0) {
      s.console(line);
    } else {
      s.type(r.client, line);
    }
  }
}

// What a player's hand is made to hold, over whatever his plan set.
void hold(Q3Stage& s) {
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (s.frame < s.peace_until) s.held[n].buttons &= ~gc::kQ3ButtonAttack;
    if (s.frame >= s.hold_until[n]) continue;
    if (s.hold_weapon[n]) s.held[n].weapon = static_cast<uint8_t>(s.hold_weapon[n]);
    if (s.hold_buttons[n] >= 0) s.held[n].buttons = s.hold_buttons[n];
  }
}

// Everyone in the match does his errand while he has one (a watcher flies it), and fights
// otherwise.
void play(Q3Stage& s, std::span<const Row> rows) {
  run_rows(s, rows);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    const bool watching = s.game->clients[n].sess.team == gc::kQ3TeamSpectator;
    if (s.frame < s.errand_until[n] && (watching || s.alive(n)))
      s.walk_to(n, s.errand[n]);
    else
      s.fight(n);
  }
  hold(s);
}

constexpr Row kFreeForAll[] = {
    {1, 0, "+join Anna"},
    {1, 1, "+join Bo\\handicap\\70\\cg_predictItems\\1"},
    {3, 2, "+join ^1Cy^4an  the   ^2Red\\model\\visor/blue\\headmodel\\visor"},
    {10, 3, "+join Dee\\team\\s"},
    {12, 0, "give all"},
    {12, 1, "give all"},
    {14, 2, "give all"},
    {40, 4, "+join Eve"},
    {60, 3, "follow 0"},
    {100, 3, "follownext"},
    {140, 3, "followprev"},
    {150, 0, "say well met"},
    {180, 3, "team f"},
    {200, 0, "setviewpos 432 0 24 180"},
    {230, 4, "give all"},
    {260, 1, "setviewpos -432 0 24 0"},
    {300, 1,
     "+info \\name\\  Bo   the    2nd \\ip\\10.0.0.2:27960\\handicap\\50\\teamoverlay\\1"
     "\\cg_predictItems\\1"},
    {310, 4, "kill"},
    {320, 2, "setviewpos 0 400 24 90"},
    {380, 0, "setviewpos -268 332 40 0"},
    {440, 1, "setviewpos 470 232 24 0"},
    {500, 2, "setviewpos 0 -432 24 0"},
    {560, 4, "setviewpos 232 -432 24 0"},
    {620, 0, "setviewpos -448 448 60 0"},
    {680, 1, "setviewpos 448 448 30 0"},
    {700, 2, "setviewpos -370 -380 24 0"},
    {700, 2, "+walk 200 -380 24 160"},
    {760, 3, "setviewpos -370 -330 24 0"},
    {760, 3, "+walk 100 -330 24 140"},
    {820, 4, "setviewpos -220 380 24 0"},
    {820, 4, "+walk 320 380 24 160"},
    {900, 0, "setviewpos 80 330 24 0"},
    {900, 0, "+walk 370 330 24 120"},
    {960, 1, "setviewpos -80 330 24 180"},
    {960, 1, "+walk -170 330 24 60"},
    {1000, 4, "+leave"},
    {1040, 2, "setviewpos 448 -448 30 0"},
    {1100, 4, "+join Eve again"},
    {1150, 0, "setviewpos -470 -168 24 180"},
    {1200, 1, "kill"},
    {1260, 2, "setviewpos 470 232 24 0"},
    {1300, 3, "team s"},
    {1340, 3, "follow Anna"},
    {1400, 0, "setviewpos 432 0 24 180"},
};
void plan_free_for_all(Q3Stage& s) { play(s, kFreeForAll); }

constexpr Row kLimit[] = {
    {1, 0, "+join Anna"},  {1, 1, "+join Bo"},    {2, 2, "+join Cy"},    {6, 0, "give all"},
    {6, 1, "give all"},    {6, 2, "give all"},    {300, 0, "give all"},  {300, 1, "give all"},
    {300, 2, "give all"},  {700, 0, "give all"},  {700, 1, "give all"},  {700, 2, "give all"},
    {1100, 0, "give all"}, {1100, 1, "give all"}, {1100, 2, "give all"},
};
void plan_limit(Q3Stage& s) {
  play(s, kLimit);
  // The leader crows now and then.
  if (s.frame % 90 == 0 && s.in(0)) s.type(0, "vtaunt");
}

constexpr Row kDuel[] = {
    {1, 0, "+join Anna"},     {2, 1, "+join Bo"},       {20, 2, "+join Cy"},
    {30, 0, "give all"},      {30, 1, "give all"},      {200, 3, "+join Dee"},
    {260, 0, "give all"},     {260, 1, "give all"},     {400, 2, "follow1"},
    {210, 3, "+hold 0 0 60"}, {212, 3, "team follow2"}, {250, 2, "+hold 0 0 40"},
    {252, 2, "team follow1"}, {419, 3, "+hold 0 0 60"}, {420, 3, "team follow2"},
    {500, 0, "give all"},     {500, 1, "give all"},     {700, 3, "team scoreboard"},
    {760, 3, "team s"},       {800, 0, "give all"},     {800, 1, "give all"},
    {800, 2, "give all"},     {1100, 0, "give all"},    {1100, 1, "give all"},
    {1100, 2, "give all"},    {1100, 3, "give all"},    {1500, 0, "give all"},
    {1500, 1, "give all"},    {1500, 2, "give all"},    {1500, 3, "give all"},
    {1700, 1, "team s"},      {1900, 1, "team f"},      {600, 2, "team follow1"},
    {640, 3, "team follow2"}, {2000, 0, "+leave"},      {2060, 0, "+join Anna"},
    {2100, 1, "+leave"},
};
void plan_duel(Q3Stage& s) {
  play(s, kDuel);
  // Once, the one behind walks out of a match under way, and comes back to wait his turn.
  constexpr std::string_view kNames[] = {"Anna", "Bo", "Cy", "Dee"};
  const Q3Level& level = s.game->level;
  const bool under_way = !level.warmup_time && !level.intermission_time &&
                         level.playing_clients == 2 && s.frame > 1150;
  if (under_way && s.once(1)) {
    s.kept = level.sorted_clients[1];
    s.kept_frame = s.frame + 50;
    for (int n = 0; n < gc::kQ3MaxClients; ++n)
      if (s.in(n) && !s.alive(n)) s.type(n, "follow " + std::to_string(s.kept));
    s.leave(s.kept);
  }
  if (s.kept >= 0 && s.frame == s.kept_frame) s.join(s.kept, kNames[s.kept]);
}

constexpr Row kTeams[] = {
    {1, 0, "+join Anna"},
    {1, 1, "+join Bo"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee\\teamoverlay\\1"},
    {4, 0, "team red"},
    {5, 1, "team b"},
    {8, 0, "give all"},
    {8, 1, "give all"},
    {8, 2, "give all"},
    {8, 3, "give all"},
    {30, 4, "+join Eve\\teamoverlay\\1"},
    {60, 0, "say_team hold the middle"},
    {70, 1, "tell 0 good luck"},
    {80, 2, "vsay_team defend"},
    {90, 3, "teamtask 3"},
    {120, 0, "callteamvote leader Anna"},
    {130, 2, "teamvote yes"},
    {140, 3, "teamvote no"},
    {200, 1, "team red"},
    {300, 1, "team blue"},
    {360, 0, "gc 1 2"},
    {420, 2, "vtell 0 thanks"},
    {480, 3, "vosay cheers"},
    {540, 4, "team s"},
    {600, 4, "team"},
    {640, 4, "team auto"},
    {700, 0, "give all"},
    {700, 1, "give all"},
    {700, 2, "give all"},
    {700, 3, "give all"},
    {900, -1, "forceteam 2 spectator"},
    {940, -1, "forceteam Cy red"},
    {150, 1, "vtaunt"},
    {450, 0, "vtaunt"},
    {650, 2, "vtaunt"},
    {850, 3, "vtaunt"},
    {1000, 0, "callteamvote leader 9"},
    {1001, 0, "callteamvote leader 77"},
    {1002, 0, "callteamvote leader Zed"},
    {1003, 0, "callteamvote kick Bo"},
    {1004, 0, "callteamvote leader Anna"},
    {1005, 2, "callteamvote leader Cy"},
    {1006, 2, "teamvote yes"},
    {1010, 0, "callteamvote leader Cy"},
    {1011, 2, "teamvote no"},
    {1020, 0, "levelshot"},
    {1050, 1, "team red"},
    {1051, 3, "team red"},
    {1052, 4, "team red"},
    {1160, 1, "team blue"},
    {1161, 3, "team blue"},
    {1162, 4, "team blue"},
    {1163, 0, "team blue"},
    {1164, 2, "team blue"},
};
void plan_teams(Q3Stage& s) { play(s, kTeams); }

constexpr Row kFlags[] = {
    {1, 0, "+join Anna\\teamoverlay\\1"},
    {1, 1, "+join Bo\\teamoverlay\\1"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee"},
    {4, 0, "team red"},
    {4, 1, "team blue"},
    {5, 2, "team red"},
    {5, 3, "team blue"},
    {10, 0, "give all"},
    {10, 1, "give all"},
    {10, 2, "give all"},
    {10, 3, "give all"},
    {900, 0, "give all"},
    {900, 1, "give all"},
    {900, 2, "give all"},
    {900, 3, "give all"},
    {1800, 2, "team blue"},
    {1900, 2, "team red"},
};
// The first of each side goes for the other side's flag and brings it home; the rest fight.
void plan_flags(Q3Stage& s) {
  run_rows(s, kFlags);
  const sh::Vec3f red_base{-300, 0, 24}, blue_base{300, 0, 24};
  // Once, a side walks out while a later match counts down, and comes back when it may.
  constexpr int kBlues[] = {1, 3};
  if (s.game->level.warmup_time > 0 && s.frame > 100 && s.once(8)) {
    for (const int n : kBlues) s.type(n, "team s");
    s.kept_frame = s.frame + 110;
  }
  if (s.frame == s.kept_frame)
    for (const int n : kBlues) s.type(n, "team blue");
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    const Q3Client& c = s.game->clients[n];
    const bool red = c.sess.team == gc::kQ3TeamRed;
    if (n > 1 || !s.alive(n) || (!red && c.sess.team != gc::kQ3TeamBlue)) {
      s.fight(n);
      continue;
    }
    if (s.frame < s.errand_until[n]) {
      s.walk_to(n, s.errand[n]);
      continue;
    }
    // The one who died in the lava keeps to his base while his flag lies there.
    if (n == s.kept && s.frame < s.peace_until) {
      s.walk_to(n, red ? red_base : blue_base);
      continue;
    }
    const bool carries = q3_carried_flag(c.ps) != 0;
    // Once each, in a match under way: a carrier uses a teleporter he is given; one gives up,
    // his flag going home without him; and one walks into the lava, everyone standing by while
    // his flag lies there its time.
    const Q3Level& level = s.game->level;
    const bool staged = carries && !level.warmup_time && !level.intermission_time;
    if (staged && s.once(1)) {
      s.type(n, "give Personal Teleporter");
      s.hold_weapon[n] = 0;
      s.hold_buttons[n] = gc::kQ3ButtonUseHoldable;
      s.hold_until[n] = s.frame + 6;
    } else if (staged && s.frame > 600 && s.once(2)) {
      s.type(n, "kill");
    } else if (staged && s.frame > 1000 && s.once(4)) {
      s.type(n, "setviewpos 448 448 24 0");
      for (int m = 0; m < gc::kQ3MaxClients; ++m) {
        const bool reds = s.game->clients[m].sess.team == gc::kQ3TeamRed;
        s.errand[m] = m == n ? sh::Vec3f{448, 448, 24} : reds ? red_base : blue_base;
        s.errand_until[m] = s.frame + (m == n ? 100 : 700);
      }
      s.peace_until = s.frame + 700;
      s.kept = n;
    }
    s.walk_to(n, carries == red ? red_base : blue_base);
  }
  hold(s);
}

constexpr Row kWords[] = {
    {1, 0, "+local Anna"},
    {1, 1, "+join \\password\\guess"},
    {2, 1, "+join \\password\\sesame"},
    {3, 2, "+join ^^^1^2   Cy^7^7\\password\\sesame"},
    {4, 3, "+join 0123456789012345678901234567890123456789\\password\\sesame"},
    {6, 0, "give all"},
    {7, 0, "god"},
    {8, 0, "noclip"},
    {9, 0, "notarget"},
    {10, 0, "where"},
    {11, 0, "score"},
    {13, 0, "setviewpos 1 2"},
    {14, 0, "stats"},
    {15, 0, "dance all night"},
    {20, 0, "callvote"},
    {21, 0, "callvote teleport me"},
    {22, 0, "callvote kick Cy;quit"},
    {23, 0, "callvote g_gametype 9"},
    {24, 0, "callvote timelimit 5"},
    {25, 1, "callvote fraglimit 9"},
    {26, 1, "vote y"},
    {27, 2, "vote no"},
    {28, 3, "vote 1"},
    {29, 0, "vote yes"},
    {100, 1, "callvote fraglimit 9"},
    {101, 0, "vote yes"},
    {102, 2, "vote yes"},
    {120, 1, "callvote timelimit 7"},
    {121, 0, "vote no"},
    {122, 2, "vote no"},
    {180, 2, "callvote map hall2"},
    {181, 0, "vote no"},
    {182, 1, "vote no"},
    {183, 3, "vote no"},
    {250, 3, "callvote nextmap"},
    {260, 0, "callvote clientkick 3"},
    {300, 0, "say"},
    {301, 0, "say \"quoted words here\""},
    {302, 0, "tell 9 nobody"},
    {303, 0, "tell x nobody"},
    {304, 0, "tell 1"},
    {305, 0, "tell 1 a b  c"},
    {306, 1, "vsay hello"},
    {307, 1, "vtaunt"},
    {308, 1, "vtell 0 hi"},
    {309, 1, "votell 0 hi"},
    {310, 1, "vosay_team hi"},
    {311, 2, "gc 0 1"},
    {312, 2, "gc 9 9"},
    {313, 2, "teamtask 2"},
    {314, 2, "callteamvote leader 0"},
    {315, 2, "teamvote yes"},
    {320, 2, "follow"},
    {321, 2, "follow 2"},
    {322, 2, "follow nobody"},
    {323, 2, "follow 0"},
    {324, 2, "follow 99"},
    {325, 2, "follow 7"},
    {326, 2,
     "follow \x1b"
     "qanna"},
    {330, 2, "follownext"},
    {331, 2, "followprev"},
    {340, 2, "team"},
    {341, 2, "team free"},
    {342, 2, "team q"},
    {890, 2, "team scoreboard"},
    {892, 2, "+info \\name\\Cy\\ip\\10.0.0.3:27960\\password\\sesame\\rate\\9000"},
    {400, -1, "addip 10.0.0.9"},
    {401, -1, "addip 10.0.*.2"},
    {402, -1, "addip nonsense"},
    {403, -1, "listip"},
    {404, -1, "removeip 10.0.0.9"},
    {405, -1, "removeip 1.2.3.4"},
    {406, -1, "entitylist"},
    {407, -1, "forceteam"},
    {408, -1, "forceteam 77 red"},
    {409, -1, "forceteam Anna s"},
    {410, -1, "forceteam 0 f"},
    {411, -1, "say the server speaks"},
    {412, -1, "status of things"},
    {420, 4, "+join Eve\\password\\sesame"},
    {430, -1, "removeip 10.0.*.2"},
    {440, 4, "+join Eve\\password\\sesame"},
    {500, 4, "kill"},
    {600, 0, "give health"},
    {601, 0, "give weapons"},
    {602, 0, "give ammo"},
    {603, 0, "give armor"},
    {604, 0, "give excellent"},
    {605, 0, "give impressive"},
    {606, 0, "give gauntletaward"},
    {607, 0, "give defend"},
    {608, 0, "give assist"},
    {609, 0, "give Quad Damage"},
    {610, 0, "give no such thing"},
    {611, 0, "give Railgun"},
    {700, 1, "+info \\name\\\\ip\\10.0.0.2:27960\\password\\sesame"},
    {710, 1,
     "+info \\name\\Bo\\ip\\10.0.0.2:27960\\password\\sesame\\handicap\\5\\cg_predictItems\\1"},
    {720, 1, "+info \\name\\Bo\\ip\\10.0.0.2:27960\\handicap\\500"},
    {800, 3, "+leave"},
    {880, 2, "callvote g_gametype 3"},
    {881, 0, "callvote nextmap"},
    {882, 0, "vote no"},
    {1100, 0, "levelshot"},
};
// Everyone drifts; nobody is told to do anything from frame 900 on, so the idle are put out.
void plan_words(Q3Stage& s) {
  run_rows(s, kWords);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    if (s.frame < 900 || n == 0)
      s.wander(n);
    else
      s.held[n] = {};
  }
  hold(s);
}

constexpr Row kTricks[] = {
    {1, 0, "+local Anna"},
    {1, 1, "+join Bo"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee"},
    {6, 0, "give all"},
    {6, 1, "give all"},
    {6, 2, "give all"},
    {6, 3, "give all"},
    {50, 2, "+info \\name\\Cy;x\\ip\\10.0.0.3:27960"},
    // The hook thrown and held.
    {8, 0, "give Grappling Hook"},
    {30, 1, "vsay hello there"},
    {60, 0, "+hold 10 1 90"},
    {160, 0, "+hold 10 1 60"},
    // A fist against one who stands still, and the hook thrown at them and let go.
    {170, -1, "+peace 230"},
    {250, 0, "give Grappling Hook"},
    {250, 0, "god"},
    {330, 0, "god"},
    {236, 3, "+walk 400 400 24 110"},
    {250, 0, "setviewpos -80 -300 24 0"},
    {250, 0, "+walk -80 -300 24 100"},
    {252, 0, "+hold 10 1 60"},
    {312, 0, "+hold 10 0 10"},
    {240, 1, "setviewpos 0 -300 24 0"},
    {240, 2, "setviewpos 44 -300 24 180"},
    {240, 1, "+walk 44 -300 24 160"},
    {240, 1, "+hold 1 1 160"},
    {240, 2, "+walk 44 -300 24 160"},
    {240, 2, "+hold 0 0 160"},
    // Nobody fires while one stays under water until it kills.
    {400, -1, "+peace 490"},
    {420, 3, "setviewpos -448 448 30 0"},
    {420, 3, "+walk -448 448 24 470"},
    {420, 3, "+hold 0 0 470"},
    // What is carried is used.
    {440, 0, "give Personal Teleporter"},
    {442, 0, "+hold 0 4 4"},
    {470, 0, "give Medkit"},
    {472, 0, "+hold 0 4 4"},
    // A long way down.
    {500, 1, "setviewpos 0 300 350 0"},
    {500, 1, "+hold 0 0 40"},
    // One rides the lift up and stays; another stands under it when it comes down.
    {560, 0, "setviewpos -268 332 140 0"},
    {560, 0, "+walk -268 332 140 70"},
    {560, 0, "+hold 0 0 70"},
    {610, 1, "setviewpos -268 332 24 0"},
    {610, 1, "+walk -268 332 24 140"},
    {610, 1, "+hold 0 0 140"},
    // One under a slab that comes down; one rides a slab into a post.
    {700, 2, "setviewpos 350 -250 24 0"},
    {700, 2, "+walk 350 -250 24 120"},
    {700, 2, "+hold 0 0 120"},
    {760, 0, "setviewpos -200 200 140 180"},
    {760, 0, "+walk -257 200 140 120"},
    {760, 0, "+hold 0 0 120"},
    // One dies beside the corner where nothing may lie, what he held thrown into it; then one
    // dies in it.
    {826, 2, "give all"},
    {828, 1, "setviewpos -448 -448 24 0"},
    {828, 1, "+walk -448 -448 24 40"},
    {828, 1, "+hold 0 0 40"},
    {828, 2, "setviewpos -340 -448 24 180"},
    {828, 2, "+walk -340 -448 24 30"},
    {828, 2, "+hold 5 0 30"},
    {850, 2, "kill"},
    {856, 1, "kill"},
    // One stands in the doorway while the others fight on.
    {895, 2, "setviewpos 0 448 24 270"},
    {895, 2, "+walk 0 448 24 95"},
    {895, 2, "+hold 0 0 95"},
    // A watcher flies at the shut door, and into the teleporter.
    {999, 3, "+hold 0 0 132"},
    {1000, 3, "team s"},
    {1010, 3, "setviewpos 0 380 40 90"},
    {1010, 3, "+walk 0 480 40 60"},
    {1080, 3, "setviewpos -480 0 24 0"},
    {1080, 3, "+walk -432 0 24 40"},
    {1130, 3, "team f"},
    {1140, -1, "say the server speaks to all"},
    {1141, -1, "status please"},
    {1142, -1, "addip"},
    {1143, -1, "removeip"},
    // Votes that pass: a player put out, the match started again, the next map.
    {1200, 0, "callvote kick Dee"},
    {1201, 1, "vote yes"},
    {1202, 2, "vote yes"},
    {1300, 3, "+join Dee"},
    {1320, 1, "callvote map_restart"},
    {1321, 0, "vote yes"},
    {1322, 2, "vote yes"},
    {1323, 3, "vote yes"},
    {1500, 2, "callvote nextmap"},
    {1501, 0, "vote yes"},
    {1502, 1, "vote yes"},
    {1503, 3, "vote yes"},
};
void plan_tricks(Q3Stage& s) { play(s, kTricks); }

Q3Settings with(void (*change)(Q3Settings&)) {
  Q3Settings set;
  set.cheats = true;
  set.map_name = "hall";
  change(set);
  return set;
}

}  // namespace detail::q3_scenarios

}  // namespace shooters_edge::server
