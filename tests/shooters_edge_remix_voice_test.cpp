// Classic remix's voice (games/shooters_edge/client/remix/remix_voice.hpp): Quake III Arena's
// announcer heard in a game that has none, by its own rules, from the scores any mode tells it; and
// the two settings that ask for it (`cr_announcer`, `cr_awards`), told by the server.
//
// ge:summary Tests classic remix's voice: the count down, the lead, the limits, awards on and off
// ge:keywords cr_announcer cr_awards remix-voice remix_voice_frame voice_game test
// ge:keywords cr_hurt cr_hitsound remix_hurt_frame remix_hit_frame
// ge:skill shooter audio
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_hurt.hpp"
#include "shooters_edge/client/remix/remix_voice_q3.hpp"

// Quake III Arena's voice, awards and medals: the test goes with that game's module.
// needs-module: shooters_edge/games/q3

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

using Names = std::vector<std::string>;

// The words a frame starts.
Names hear(cl::RemixVoice& v, const cl::VoiceStanding& now, bool awards = true) {
  std::vector<gc::Q3Word> words;
  cl::remix_voice_frame(v, now, awards, words);
  Names out;
  for (const gc::Q3Word& w : words) out.emplace_back(w.file);
  return out;
}

cl::VoiceStanding match_at(int32_t ms) {
  cl::VoiceStanding s;
  s.in_game = true;
  s.level = 1;
  s.time_ms = ms;
  s.played_ms = ms;
  s.others = true;
  return s;
}

// A medal earned shows three seconds, fading at the end; one earned meanwhile waits its turn. A row
// of as many as the player has, or from ten on one and the count under it.
TEST(a_medal_shows_its_time_and_the_next_waits) {
  gc::Q3MedalShow show;
  gc::Q3AwardCounts none = {}, one = {}, two = {};
  one[size_t(gc::Q3Award::excellent)] = 1;
  two = one;
  two[size_t(gc::Q3Award::humiliation)] = 1;
  gc::q3_medal_frame(show, none, one, 1000);
  CHECK(show.award == int(gc::Q3Award::excellent) && show.count == 1);
  gc::q3_medal_frame(show, one, two, 2000);
  CHECK(show.award == int(gc::Q3Award::excellent) && show.waiting_n == 1);
  CHECK(gc::q3_medal_alpha(show, 2000) == 1.0F);
  CHECK(gc::q3_medal_alpha(show, 3900) < 1.0F && gc::q3_medal_alpha(show, 3900) > 0);
  gc::q3_medal_frame(show, two, two, 4000);
  CHECK(show.award == int(gc::Q3Award::humiliation) && show.since_ms == 4000);
  CHECK(gc::q3_medal_alpha(show, 7000) == 0);

  const gc::Q3MedalLayout three = gc::q3_medal_layout(3, 1);
  CHECK(three.medals == 3 && !three.count_shown && three.x == (640 - 3 * 48) / 2.0F);
  const gc::Q3MedalLayout twelve = gc::q3_medal_layout(12, 2);
  CHECK(twelve.medals == 1 && twelve.count_shown && twelve.count_x == (640 - 16) / 2.0F);
}

// A demo watched or a server joined tells the voice its player's frags against the best of the
// others', the limits off the server's info and the time since its level began.
TEST(a_demo_or_a_joined_server_tells_the_voice_its_player_s_standing) {
  cl::DemoState ds;
  ds.protocol = 28;
  ds.map = "dm2";
  ds.levels = 1;
  ds.time = 40;
  ds.player = 1;
  ds.names[0] = "a", ds.names[1] = "me", ds.names[2] = "b";
  ds.frags[0] = 3, ds.frags[1] = 5, ds.frags[2] = 7;
  ds.serverinfo = {{"timelimit", "10"}, {"fraglimit", "20"}};
  ds.stats[cl::kStatActiveWeapon] = 4096;
  cl::DemoVoiceClock clock;
  cl::VoiceStanding s = cl::demo_voice_standing(ds, clock);
  CHECK(s.in_game && s.score == 5 && s.others && s.best_other == 7);
  CHECK(s.time_limit == 10 && s.frag_limit == 20 && s.melee);
  CHECK(s.played_ms == 0);
  ds.time = 42.5;
  s = cl::demo_voice_standing(ds, clock);
  CHECK(s.played_ms == 2500 && s.time_ms == 42500);
  ds.levels = 2, ds.time = 50;  // a new level starts its clock again
  CHECK(cl::demo_voice_standing(ds, clock).played_ms == 0);

  cl::DemoState q2;  // Quake II: the player's own frags stat
  q2.protocol = 34;
  q2.map = "q2dm1";
  q2.q2_stats[14] = 9;
  const cl::VoiceStanding t = cl::demo_voice_standing(q2, clock);
  CHECK(t.score == 9 && !t.others);
  CHECK(!cl::demo_voice_standing(cl::DemoState{}, clock).in_game);
}

// A game whose match is told another way fills the standing itself; while its module does not know
// it, the shared reading stands.
TEST(a_game_s_module_tells_its_own_standing) {
  constexpr cl::ClientModule kStub{
      .id = "stub", .voice_standing = [](const cl::DemoState& s, cl::VoiceStanding& out) {
        if (s.player != 1) return false;
        out.in_game = out.teams = true;
        out.score = 40, out.time_limit = 12, out.starts_ms = 5000;
        return true;
      }};
  cl::DemoState ds;
  ds.module = &kStub;
  ds.protocol = 28;
  ds.map = "dm2";
  ds.player = 1;
  ds.serverinfo = {{"timelimit", "10"}};
  cl::DemoVoiceClock clock;
  cl::VoiceStanding s = cl::demo_voice_standing(ds, clock);
  CHECK(s.in_game && s.teams && s.score == 40 && s.time_limit == 12 && s.starts_ms == 5000);
  ds.player = 0;
  s = cl::demo_voice_standing(ds, clock);
  CHECK(s.in_game && !s.teams && s.score == 0 && s.time_limit == 10 && s.starts_ms == 0);
}

// Quake II on our server tells every player's frags, so the lead is known there; the railgun in
// hand and its slugs judge impressive.
TEST(a_joined_quake_ii_server_tells_the_lead_and_the_railgun) {
  cl::DemoState q2;
  q2.protocol = 34;
  q2.map = "q2dm1";
  q2.levels = 1;
  q2.player = 0;
  q2.names[0] = "me", q2.names[1] = "them";
  q2.frags[0] = 4, q2.frags[1] = 6;
  q2.q2_stats[14] = 4;
  q2.scores_told = true;
  q2.models = {"", "models/weapons/v_rail/tris.md2"};
  q2.stats[cl::kStatWeapon] = 1;
  q2.stats[cl::kStatAmmo] = 10;
  q2.hits = 3;
  cl::DemoVoiceClock clock;
  const cl::VoiceStanding s = cl::demo_voice_standing(q2, clock);
  CHECK(s.score == 4 && s.others && s.best_other == 6);
  CHECK(s.precise && s.precise_rounds == 10 && s.hits == 3);
}

// A match server's count down, printed in the centre each second, is said as Quake III Arena
// counts down: prepare, three, two, one, fight; one stopped by a break says no fight.
TEST(a_match_server_s_count_down_is_heard_from_its_centre_prints) {
  cl::DemoState ds;
  ds.protocol = 28;
  ds.map = "dm2";
  ds.levels = 1;
  ds.names[0] = "me";
  cl::DemoVoiceClock clock;
  cl::RemixVoice v;
  Names said;
  for (int tenth = 0; tenth <= 70; tenth++) {
    ds.time = 100 + tenth / 10.0;
    const int left = 5 - tenth / 10;
    ds.centre = tenth % 10 == 0 && left > 0 ? "\x83"
                                              "Countdown"
                                              "\x83"
                                              ": " +
                                                  std::to_string(left) + "\n\nDeathmatch 1\n"
                                            : "";
    std::vector<gc::Q3Word> words;
    cl::remix_voice_frame(v, cl::demo_voice_standing(ds, clock), true, words);
    for (const gc::Q3Word& w : words) said.push_back(std::string(w.file));
  }
  CHECK(said == Names({"feedback/prepare.wav", "feedback/three.wav", "feedback/two.wav",
                       "feedback/one.wav", "feedback/fight.wav"}));

  cl::DemoVoiceClock stopped;
  ds.centre = "Countdown: 9";
  ds.time = 200;
  CHECK(cl::demo_voice_standing(ds, stopped).warm_up);
  ds.centre.clear();
  ds.time = 204;
  const cl::VoiceStanding after = cl::demo_voice_standing(ds, stopped);
  CHECK(!after.warm_up && after.starts_ms == -1);
}

}  // namespace

// The lobby's count down: "prepare" as it is set, each of its last three seconds, "fight" as the
// match starts on the map the lobby restarted for it.
TEST(the_count_down_says_prepare_three_two_one_fight) {
  cl::RemixVoice v;
  cl::VoiceStanding s = match_at(10000);
  s.warm_up = true;
  s.starts_ms = 20000;
  CHECK(hear(v, s) == Names{"feedback/prepare.wav"});
  s.time_ms = s.played_ms = 17100;
  CHECK(hear(v, s) == Names{"feedback/three.wav"});
  s.time_ms = s.played_ms = 17600;
  CHECK(hear(v, s).empty());
  s.time_ms = s.played_ms = 19100;
  CHECK(hear(v, s) == Names{"feedback/one.wav"});  // "two" was passed over
  s = match_at(0);                                 // the map restarted for the match
  s.level = 2;
  CHECK(hear(v, s) == Names{"feedback/fight.wav"});
}

// A game of no teams: the lead taken, tied and lost, each word holding the line a moment.
TEST(the_lead_is_taken_tied_and_lost) {
  cl::RemixVoice v;
  cl::VoiceStanding s = match_at(1000);
  s.score = 0, s.best_other = 1;
  CHECK(hear(v, s).empty());  // the first frame heard says nothing
  s.time_ms = 2000, s.score = 1;
  CHECK(hear(v, s) == Names{"feedback/tiedlead.wav"});
  s.time_ms = 3000, s.score = 2;
  CHECK(hear(v, s) == Names{"feedback/takenlead.wav"});
  s.time_ms = 4000, s.best_other = 3;
  CHECK(hear(v, s) == Names{"feedback/lostlead.wav"});
  s.time_ms = 5000, s.teams = true, s.score = 4;  // a team game says nothing of the lead
  CHECK(hear(v, s).empty());
}

// The frags left and the time left, each once a level; none while the warm-up runs.
TEST(the_limits_speak_once_and_never_in_the_warm_up) {
  cl::RemixVoice v;
  cl::VoiceStanding s = match_at(1000);
  s.frag_limit = 10, s.time_limit = 10;
  s.score = 6, s.best_other = 7;
  s.warm_up = true;
  CHECK(hear(v, s).empty());
  s.time_ms = s.played_ms = 2000;
  CHECK(hear(v, s).empty());  // seven of ten: three left, but the warm-up runs
  s.warm_up = false;
  s.time_ms = s.played_ms = 3000;
  CHECK(hear(v, s) == Names{"feedback/3_frags.wav"});
  s.time_ms = s.played_ms = 4000;
  CHECK(hear(v, s).empty());
  s.time_ms = s.played_ms = 5 * 60000 + 1;
  CHECK(hear(v, s) == Names{"feedback/5_minute.wav"});
  s.time_ms = s.played_ms = 5 * 60000 + 1000;
  CHECK(hear(v, s).empty());
}

// `cr_awards q3`: a medal says its word and holds the line three seconds, the lead waiting its
// turn. Off, the medal says nothing and still keeps the lead quiet that frame.
TEST(an_award_speaks_only_while_the_awards_are_given) {
  cl::RemixVoice v;
  cl::VoiceStanding s = match_at(1000);
  CHECK(hear(v, s).empty());
  s.time_ms = 2000;
  s.awards[size_t(gc::Q3Award::excellent)] = 1;
  CHECK(hear(v, s) == Names{"feedback/excellent.wav"});
  s.time_ms = 2500, s.awards[size_t(gc::Q3Award::humiliation)] = 1;
  CHECK(hear(v, s).empty());  // waits for the line
  s.time_ms = 5000;
  CHECK(hear(v, s) == Names{"feedback/humiliation.wav"});

  cl::RemixVoice quiet;
  s = match_at(1000);
  CHECK(hear(quiet, s, false).empty());
  s.time_ms = 2000, s.awards[size_t(gc::Q3Award::impressive)] = 1;
  CHECK(hear(quiet, s, false).empty());
}

// A new level starts afresh: what was said is said again, and nothing about the first frame.
TEST(a_new_level_starts_the_voice_afresh) {
  cl::RemixVoice v;
  cl::VoiceStanding s = match_at(1000);
  s.frag_limit = 5, s.best_other = 2;
  CHECK(hear(v, s).empty());
  s.time_ms = 2000, s.best_other = 4;
  CHECK(hear(v, s) == Names{"feedback/1_frag.wav"});
  s.level = 2, s.time_ms = s.played_ms = 100, s.best_other = 1;
  CHECK(hear(v, s).empty());
  s.time_ms = 2000, s.best_other = 4;
  CHECK(hear(v, s) == Names{"feedback/1_frag.wav"});
  CHECK(hear(v, cl::VoiceStanding{}).empty());  // out of the match: forgotten
  CHECK(!v.heard);
}

// The settings name Quake III Arena's or the played game's own, told to every client by the
// server's info while another game is played; in Quake III Arena they ask for nothing.
TEST(the_settings_name_the_voice_and_the_server_tells_them) {
  cl::RemixSettings s;
  s.enabled = true;
  s.announcer = "q3";
  cl::RemixState state;
  state.on = true;
  state.other = "q3";
  CHECK(cl::voice_game(s.announcer, state, "q1") == "q3");
  CHECK(cl::voice_game(s.announcer, state, "q3").empty());
  CHECK(cl::voice_game(s.awards, state, "q1").empty());
  CHECK(cl::voice_game("q2", state, "q1").empty());  // no other game has an announcer
  state.on = false;
  CHECK(cl::voice_game(s.announcer, state, "q1").empty());

  cl::RemixFiles r;
  r.state.on = true;
  r.state.other = "q3";
  r.played = "q1";
  s.awards = "q3";
  CHECK(cl::remix_dress(r, s, "q1"));
  CHECK(r.voice == "q3" && r.awards == "q3");
  const std::vector<std::string> lines = cl::remix_info_lines(r);
  CHECK(lines == (std::vector<std::string>{"serverinfo cr_enabled 1", "serverinfo cr_announcer q3",
                                           "serverinfo cr_awards q3"}));
  const std::vector<std::pair<std::string, std::string>> info = {
      {"cr_enabled", "1"}, {"cr_announcer", "q3"}, {"cr_awards", "q3"}};
  const cl::RemixSettings told = cl::remix_told(info);
  CHECK(told.announcer == "q3" && told.awards == "q3");
  CHECK(cl::remix_parts(told) != cl::remix_parts(cl::RemixSettings{}));
}

// The awards judged from the player's own numbers: two frags within three seconds are excellent,
// a frag with the axe in hand a humiliation, two railgun hits in a row impressive; none while the
// warm-up runs.
TEST(the_awards_are_judged_from_the_player_s_numbers) {
  cl::RemixAwards a;
  cl::VoiceStanding s = match_at(10000);
  const auto at = [&](int32_t ms) {
    s.time_ms = s.played_ms = ms;
    cl::remix_awards_frame(a, s);
    return s.awards;
  };
  const auto n = [](const gc::Q3AwardCounts& c, gc::Q3Award w) { return c[size_t(w)]; };
  at(10000);
  s.score = 1;
  CHECK(n(at(11000), gc::Q3Award::excellent) == 0);  // the first kill, ten seconds in
  s.score = 2;
  CHECK(n(at(13500), gc::Q3Award::excellent) == 1);  // 2.5 s after it
  s.score = 3;
  CHECK(n(at(17000), gc::Q3Award::excellent) == 1);  // 3.5 s after: none
  s.melee = true;
  at(17100);
  s.score = 4;
  CHECK(n(at(30000), gc::Q3Award::humiliation) == 1);

  s.melee = false, s.precise = true, s.precise_rounds = 10, s.hits = 0;
  at(31000);
  s.precise_rounds = 9, s.hits = 1;
  CHECK(n(at(32000), gc::Q3Award::impressive) == 0);
  s.precise_rounds = 8, s.hits = 2;
  CHECK(n(at(33500), gc::Q3Award::impressive) == 1);
  s.precise_rounds = 7, s.hits = 3;
  at(35000);
  s.precise_rounds = 6;  // a miss starts over
  at(36500);
  s.precise_rounds = 5, s.hits = 4;
  CHECK(n(at(38000), gc::Q3Award::impressive) == 1);

  cl::RemixAwards warm;
  s = match_at(1000);
  s.warm_up = true;
  cl::remix_awards_frame(warm, s);
  s.time_ms = s.played_ms = 2000, s.score = 2;
  cl::remix_awards_frame(warm, s);
  CHECK(n(s.awards, gc::Q3Award::excellent) == 0);
}

// `cr_hurt` and `cr_hitsound`: the player's own switches, Quake III Arena's alone, taken in Quake
// and Quake II while the remix is on, kept by the player when a server tells its remix.
TEST(cr_hurt_and_cr_hitsound_are_the_player_s_own) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  for (const char* name : {"cr_hurt", "cr_hitsound"}) {
    const ge::console::Cvar* v = cvars.find(name);
    CHECK(v != nullptr && (v->flags & ge::console::kServer) == 0);
  }
  cvars.set("cr_hurt", "q3", ge::console::Source::local);
  cvars.set("cr_hitsound", "q3", ge::console::Source::local);
  CHECK(s.hurt == "q3" && s.hitsound == "q3");
  CHECK(cl::remix_parts(s)[12] == "q3" && cl::remix_parts(s)[13] == "q3");
  cl::RemixFiles r;
  r.state.on = true;
  r.played = "q1";
  CHECK(cl::remix_dress(r, s, "q1"));
  CHECK(r.hurt == "q3" && r.hitsound == "q3");
  CHECK(cl::remix_info_lines(r).size() == 1);  // no server tells them: only cr_enabled
  CHECK(cl::remix_dress(r, s, "q3") && r.hurt.empty() && r.hitsound.empty());  // its own already
  r.state.on = false;
  CHECK(!cl::remix_dress(r, s, "q1") || r.hurt.empty());

  cl::ServerRemix server;
  server.follow(std::vector<std::pair<std::string, std::string>>{{"cr_enabled", "1"}});
  const cl::RemixSettings& played = server.of(s);
  CHECK(played.enabled && played.hurt == "q3" && played.hitsound == "q3");
}

namespace {

cl::VoiceStanding hurt_at(int32_t ms) {
  cl::VoiceStanding s;
  s.seen = true;
  s.level = 1;
  s.time_ms = ms;
  s.health = 100;
  s.eye = {0, 0, 22};
  s.view_angles = {0, 0, 0};  // looking along +x
  return s;
}

}  // namespace

// A blow splashes the blood toward its side, as large as it was hard, gone after half a second;
// a health lost with no blow told splashes in the middle.
TEST(cr_hurt_splashes_toward_the_blow) {
  cl::RemixHurt h;
  cl::VoiceStanding s = hurt_at(1000);
  cl::remix_hurt_frame(h, s);
  CHECK(h.since_ms == 0);  // the first frame heard: nothing
  const auto blow = [&](int32_t ms, ge::shooter::Vec3f from, int32_t cost) {
    s.time_ms = ms;
    s.blows++;
    s.blow_from = from;
    s.blow_cost = cost;
    s.health -= cost;
    cl::remix_hurt_frame(h, s);
  };
  blow(2000, {0, 200, 22}, 10);  // from the left (+y)
  CHECK(h.since_ms == 2000 && h.kick >= 5 && h.kick <= 10);
  const float left = h.side;
  blow(3000, {0, -200, 22}, 10);  // from the right
  CHECK(left != 0 && h.side == -left);
  CHECK(std::abs(h.up) < 0.01f);
  blow(4000, {0, 0, 222}, 60);  // from above, hard
  CHECK(h.up != 0 && h.kick == 10);

  ge::ui::DrawList dl;
  h.picture.width = h.picture.height = 4;
  h.picture.rgba.assign(64, 255);
  dl.begin(640, 480);
  cl::draw_remix_hurt(dl, 640, 480, h);
  CHECK(dl.size() == 1);
  s.time_ms = 4600;
  cl::remix_hurt_frame(h, s);
  dl.begin(640, 480);
  cl::draw_remix_hurt(dl, 640, 480, h);
  CHECK(dl.size() == 0);  // faded

  s.time_ms = 5000;
  s.health -= 20;  // a blow told without its way
  s.hurts++;
  cl::remix_hurt_frame(h, s);
  CHECK(h.since_ms == 5000 && h.side == 0 && h.up == 0);
  s.level = 2, s.time_ms = 100;  // a new level
  cl::remix_hurt_frame(h, s);
  CHECK(h.since_ms == 0);
}

// A mega health counting down is no blow and splashes nothing; a blow taken above 100 health does.
TEST(cr_hurt_leaves_a_health_counted_down_alone) {
  cl::RemixHurt h;
  cl::VoiceStanding s = hurt_at(1000);
  s.health = 200;
  cl::remix_hurt_frame(h, s);
  while (s.health > 100) {
    s.time_ms += 1000;
    s.health--;
    cl::remix_hurt_frame(h, s);
    CHECK(h.since_ms == 0);
  }
  s.health = 150, s.time_ms += 1000;
  cl::remix_hurt_frame(h, s);
  s.health -= 1, s.hurts++, s.time_ms += 1000;  // hurt for a single point, told by Quake II
  cl::remix_hurt_frame(h, s);
  CHECK(h.since_ms == s.time_ms);
  s.health -= 10, s.blows++, s.blow_cost = 10, s.time_ms += 1000;  // Quake's told blow
  cl::remix_hurt_frame(h, s);
  CHECK(h.since_ms == s.time_ms);
}

// The beep once a frame the hits rise: the server's count where it reports one, else the blood
// the player's shots raised; silent on a new level.
TEST(cr_hitsound_beeps_when_the_hits_rise) {
  cl::RemixHits h;
  CHECK(!cl::remix_hit_frame(h, 1, 0, 0));
  CHECK(!cl::remix_hit_frame(h, 1, 0, 0));
  CHECK(cl::remix_hit_frame(h, 1, 0, 1));   // blood off his aim
  CHECK(!cl::remix_hit_frame(h, 1, 0, 1));  // nothing new
  CHECK(cl::remix_hit_frame(h, 1, 1, 2));   // the server reports: its count alone from here
  CHECK(!cl::remix_hit_frame(h, 1, 1, 5));
  CHECK(cl::remix_hit_frame(h, 1, 3, 5));
  CHECK(!cl::remix_hit_frame(h, 2, 0, 0));  // a new level
}
