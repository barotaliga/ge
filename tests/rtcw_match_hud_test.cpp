// ge:summary A Return to Castle Wolfenstein match's words, HUD, scoreboard and deaths told
// ge:keywords rtcw multiplayer match-hud scoreboard obituary crosshair-name round-clock chat-wrap
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_screen.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_deaths.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
using rtcw_tape::Tape;
using rtcw_tape::Watch;

constexpr int kProtocol = 60;

// A match of two a side, begun at ten seconds, with one goal the Allies hold.
struct Match : Tape<cn::RtcwMpRecords> {
  Match() : Tape(kProtocol) {
    auto& s = game.strings;
    s[0] +=
        "\\g_gametype\\5\\timelimit\\8\\g_redlimbotime\\30000\\g_bluelimbotime\\20000\\g_"
        "voteFlags\\72";
    s[13] = "10000";
    s[15] = "\\numobjectives\\1";
    s[18] =
        "\\axis_desc\\Hold the wall\\allied_desc\\Breach the wall\\short_axis_desc\\Wall"
        "\\short_allied_desc\\Breach";
    s[24] = "\\status\\1";
    s[36] = "\\gamestate\\0";
    s[576] = "\\n\\Anna\\t\\1";
    s[577] = "\\n\\Bo\\t\\2";
    s[578] = "\\n\\Cid\\t\\1";
    s[641] = "Upper Bunker";
    now.player.persistant[3] = hud::kRtcwAxis;
  }
};

// The list drawn for the newest frame of a playback.
struct Drawn {
  hud::RtcwMatchNow now;
  hud::RtcwHudMemory memory;
  hud::RtcwWords words;
  hud::RtcwHudInput in;
  hud::RtcwHudOps ops;
  explicit Drawn(const cl::RtcwDemoView& v) : memory(v.hud) {
    now.told = &v.match;
    now.entities = v.entities;
    in.player = &v.player;
    in.memory = &memory;
    in.words = &words;
    in.time = v.time_ms;
    in.match = &now;
  }
  bool over(std::string_view text) {
    ops.clear();
    hud::rtcw_match_over(in, ops);
    return says(text);
  }
  bool says(std::string_view text) const {
    return std::any_of(ops.begin(), ops.end(), [&](const hud::RtcwHudOp& op) {
      return op.text.find(text) != std::string::npos;
    });
  }
};

struct DeathStep {
  int32_t dead, by, cause;
  std::string_view line, killer;
};

}  // namespace

TEST(a_matchs_texts_and_words_reach_the_hud) {
  Match t;
  t.begin();
  t.tick();
  t.tick({"tinfo 1 65 1 0 1 90 0 0", "chat \"Anna: over here\"", "lchat \"Bo: ready\"",
          "print \"Bo joined\n\"", "cp \"Reinforcements\" 2",
          "scores 2 5 7 1 12 40 3 0 0 2 0 0 3 48 2 0 0 0 1"});
  Watch play(std::move(t.file));
  play.next();
  const cl::RtcwDemoView& v = play.next();
  CHECK(v.match.texts != nullptr);
  const hud::RtcwMatchTexts& m = *v.match.texts;
  CHECK(m.goals.size() == 1 && m.goals[0].holder == 1 && m.goals[0].brief[0] == "Wall");
  CHECK(m.players[1].name == "Bo" && m.players[1].side == hud::kRtcwAllies);
  CHECK(m.votable == (hud::kRtcwVoteKick | hud::kRtcwVoteNext));
  CHECK(m.places[1] == "Upper Bunker");
  CHECK(v.match.mates.size() == 1 && v.match.mates[0].health == 90);
  CHECK(v.match.looked_client == 1 && v.match.looked_health == 65);
  CHECK(v.match.rows.size() == 2 && v.match.rows[0].score == 12);
  CHECK(v.match.side_scores[0] == 5 && v.match.side_scores[1] == 7);
  CHECK(v.match.chat.size() == 1 && v.match.notices.size() == 1);
  CHECK(v.match.page_chat.size() == 2 && v.match.page_chat[1].text == "Bo: ready");
  // Shown by the match itself, the lines are for the console alone.
  const auto& prints = play.demo.state.prints;
  CHECK(prints.size() == 4 && std::ranges::all_of(prints, &cl::DemoPrint::quiet));

  Drawn d(v);
  CHECK(d.over("7:59"));
  CHECK(d.over("Upper Bunker"));
  CHECK(d.says("Reinforcements"));  // told with its weight, it stands two seconds longer
  d.in.time += 6500;
  CHECK(d.over("Reinforcements"));
  d.in.time += 1000;
  CHECK(!d.over("Reinforcements"));
}

// The record of lines a page keeps beside the picture: what everyone read across the screen is in
// it, what was said to the one watched is not.
TEST(everyones_news_across_the_screen_is_told_with_the_deaths) {
  Match t;
  t.begin();
  t.tick();
  t.tick({"cp \"[lof]Bo^7 [lon]joined the Allied team.\n\"", "cp \"Arming dynamite...\" 1",
          "cp \"Dynamite planted near the Sea Wall!\" 1",
          "cp \"Allies have stolen\nthe War Documents!\n\" 2",
          "cp \"Ten seconds until inactivity drop!\n\""});
  Watch play(std::move(t.file));
  play.next();
  play.next();
  std::vector<std::string> told;
  told.reserve(play.demo.state.prints.size());
  for (const cl::DemoPrint& p : play.demo.state.prints) told.push_back(p.text);
  const std::vector<std::string> news = {"Bo^7 joined the Allied team.\n",
                                         "Dynamite planted near the Sea Wall!\n",
                                         "Allies have stolen the War Documents!\n"};
  CHECK(told == news);
}

// He alone may press jump, and who watches him reads "following" where he reads that.
TEST(only_the_wounded_himself_is_told_to_wait_for_a_medic) {
  Match t;
  t.begin();
  t.tick();
  t.tick();
  Watch play(std::move(t.file));
  play.next();
  Drawn d(play.next());
  gc::RtcwPlayerState wounded = *d.in.player;
  wounded.stats[gc::kRtcwStatHealth] = 0;
  d.in.player = &wounded;
  CHECK(d.over("waiting for a medic"));
  CHECK(d.says("Press JUMP"));
  CHECK(!d.says("following"));

  wounded.move_flags |= gc::kRtcwFlagFollow;
  CHECK(!d.over("waiting for a medic"));
  CHECK(!d.says("Press JUMP"));
  CHECK(!d.says("Reinforcements deploy"));
  CHECK(d.says("following"));
}

// The place a player is told to stand near: its strip of the game's blue, round the words.
TEST(the_words_of_a_place_nearby_stand_in_a_strip_that_fades) {
  Match t;
  t.begin();
  t.tick();
  t.tick();
  Watch play(std::move(t.file));
  play.next();
  Drawn d(play.next());
  d.memory.objective = "You are near the Sea Wall door\n";
  d.memory.objective_since = d.in.time;
  const auto strip = [&d]() -> hud::RtcwHudOp {
    for (const hud::RtcwHudOp& op : d.ops)
      if (op.name == "gfx/2d/colorbar" && op.at.y == 397) return op;
    return {};
  };
  CHECK(d.over("You are near the Sea Wall door"));
  const hud::RtcwHudOp now = strip();
  CHECK(now.at.x == 195 && now.at.w == 254 && now.at.h == 18);
  CHECK(now.tint.r == 1 && now.tint.b == 1 && now.tint.a == 0.5F);
  d.in.time += 150;
  CHECK(d.over("You are near"));
  const float fading = strip().tint.a;
  CHECK(fading > 0 && fading < 0.5F);
}

TEST(the_sides_list_and_the_chat_go_by_their_settings) {
  Match t;
  t.begin();
  t.tick();
  t.tick({"tinfo 1 65 1 0 1 90 0 0", "chat \"Anna: over here\""});
  Watch play(std::move(t.file));
  play.next();
  Drawn d(play.next());
  const auto said = [&d] {
    d.ops.clear();
    hud::rtcw_match_under(d.in, d.ops);
    return d.says("over here");
  };
  CHECK(d.over("Upper Bunker") && said());
  d.in.on.side_list = 1;
  CHECK(!d.over("Upper Bunker") && d.says(" 90"));
  d.in.on.side_list = 0;
  CHECK(!d.over(" 90"));
  d.in.on.chat_rows = 0;
  CHECK(!said());
}

TEST(the_board_stands_while_asked_for_and_fades) {
  Match t;
  t.begin();
  t.tick({"scores 2 5 7 1 12 40 3 0 0 2 0 0 3 48 2 0 0 0 1"});
  Watch play(std::move(t.file));
  Drawn d(play.next());
  CHECK(hud::rtcw_match_board_solid(d.in) == 0);
  d.now.board = true;
  CHECK(hud::rtcw_match_board_solid(d.in) == 1);
  hud::rtcw_match_board(d.in, 1, d.ops);
  for (const std::string_view name : {"Anna", "Bo", "48"}) CHECK_MSG(d.says(name), "missing");
}

TEST(a_muted_player_is_marked_on_the_board_and_not_read) {
  Match t;
  t.begin();
  t.tick({"scores 2 5 7 1 12 40 3 0 0 2 0 0 3 48 2 0 0 0 1", "chat \"Anna^7: over here\"",
          "chat \"Bo^7: behind you\"", "tchat \"[lof](Bo^7) (The Gate): medic\"",
          "chat \"[Bo^7]: psst\"", "chat \"Bo^7: joined\" 1"});
  Watch play(std::move(t.file));
  play.demo.state.muted = 1U << 1;
  const cl::RtcwDemoView view = play.next();
  const cl::DemoState& s = play.demo.state;
  const auto said = [&](std::string_view words) {
    return std::ranges::any_of(s.prints, [&](const cl::DemoPrint& p) {
      return p.level == 3 && p.text.find(words) != std::string::npos;
    });
  };
  CHECK(said("over here") && said("joined"));  // the server's own line names him
  CHECK(!said("behind you") && !said("medic") && !said("psst"));
  Drawn d(view);
  CHECK(!d.over("behind you"));
  const auto signs = [&] {
    d.ops.clear();
    hud::rtcw_match_board(d.in, 1, d.ops);
    return std::ranges::count(d.ops, hud::RtcwHudOp::Kind::muted, &hud::RtcwHudOp::kind);
  };
  CHECK(signs() == 0);
  d.now.muted = 1U << 1;
  CHECK(signs() == 1);
}

TEST(a_death_under_the_board_names_the_killer) {
  Match t;
  t.begin();
  t.tick({"scores 2 5 7 1 12 40 3 0 0 2 0 0 3 48 2 0 0 0 1"});
  Watch play(std::move(t.file));
  Drawn d(play.next());
  hud::RtcwMatchTold told = *d.now.told;
  told.killed_by = "Bo";
  told.killed_at = 500;
  d.now.told = &told;
  d.now.board = true;
  d.now.board_since = 400;
  hud::rtcw_match_board(d.in, 1, d.ops);
  CHECK(d.says("Killed by Bo"));
  d.ops.clear();
  d.now.board_since = 600;  // the board came up after the death
  hud::rtcw_match_board(d.in, 1, d.ops);
  CHECK(!d.says("Killed by Bo"));
}

TEST(each_death_is_told_by_its_cause) {
  Match t;
  std::vector<std::string> strings(t.game.strings.begin(), t.game.strings.end());
  const hud::RtcwMatchTexts texts = hud::rtcw_match_texts(strings);
  constexpr int32_t kWorld = 1022, kFall = gc::kRtcwDeathFalling + 3;
  const DeathStep steps[] = {
      {0, 1, gc::kRtcwDeathMp40, "Anna^7 was killed by Bo^7's MP40", {}},
      {1, 0, gc::kRtcwDeathDynamiteSplash, "Bo^7 was blasted by Anna^7's dynamite",
       "You killed Bo"},
      {2, 0, gc::kRtcwDeathLuger, "Cid^7 ^1WAS KILLED BY TEAMMATE^7 Anna",
       "You killed ^1TEAMMATE^7 Cid"},
      {0, 0, gc::kRtcwDeathGrenadeSplash, "Anna^7 dove on his own grenade.", {}},
      {0, kWorld, kFall, "Anna^7 fell to his death.", {}},
      {1, kWorld, gc::kRtcwDeathMachinegun, "Bo^7 was riddled by machinegun fire", {}},
      {99, 0, 0, {}, {}},
  };
  for (const DeathStep& s : steps) {
    const hud::RtcwDeathTold told = hud::rtcw_match_death(texts, s.dead, s.by, s.cause, 0);
    CHECK_MSG(told.line == s.line && told.killer == s.killer, told.line);
  }
}

TEST(the_crosshair_is_on_the_nearest_body_in_sight) {
  std::vector<gc::RtcwEntityState> all(3);
  constexpr int32_t kBody = 18 | 24 << 8 | (48 + 32) << 16;
  for (int32_t n = 0; n < 3; ++n) {
    gc::RtcwEntityState& e = all[size_t(n)];
    e.number = n;
    e.type = gc::kRtcwTypePlayer;
    e.solid = kBody;
    e.pos.base[0] = float(n) * 200;
  }
  const auto who = [&all](ge::shooter::Vec3f angles, const cl::RtcwClearLine& clear = {}) {
    return cl::rtcw_under_crosshair(all, 0, {0, 0, 40}, angles, clear);
  };
  CHECK(who({}) == 1);
  CHECK(who({0, 180, 0}) == -1);
  all[1].solid = 0;  // fallen: seen past
  CHECK(who({}) == 2);
  CHECK(who({}, [](ge::shooter::Vec3f, ge::shooter::Vec3f) { return false; }) == -1);
}

TEST(a_long_line_of_chat_is_folded_in_its_colour) {
  std::vector<hud::RtcwSaidLine> lines;
  hud::rtcw_match_say(lines, "^2" + std::string(70, 'a') + " " + std::string(20, 'b'), 8, 5);
  CHECK(lines.size() == 2);
  CHECK(lines.back().text == "^2" + std::string(20, 'b') && lines.back().at == 5);
}

TEST(the_compass_stands_over_another_games_bar) {
  Match t;
  t.begin();
  t.tick();
  Watch play(std::move(t.file));
  Drawn d(play.next());
  const auto dial = [&d] {
    d.over("");
    const auto at = std::ranges::find(d.ops, "gfx/2d/compass", &hud::RtcwHudOp::name);
    return at == d.ops.end() ? -1.0F : at->at.y;
  };
  const float own = dial();
  CHECK(own > 0);
  d.in.over = true;
  CHECK(dial() == own - hud::kRtcwOverLift);
}
