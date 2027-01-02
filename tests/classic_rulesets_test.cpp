// games/shooters_edge/classic/rulesets.hpp: every book starts with `default` and holds nothing
// there, then `competition`; every other ruleset holds the shared list of what this engine adds
// and refuses the rocket jump helpers;
// smackdown holds the league's settings; the f_ruleset question is the word alone or with digits;
// the answer reads server, version, ruleset and the aids; one answer every 20 seconds.
//
// ge:summary Test: the classic rulesets' books, f_ruleset's question, answer and pace
// ge:keywords test ruleset competition smackdown duel f_ruleset fair_query ruleset_reply rsn
// ge:skill classic testing
#include "shooters_edge/classic/rulesets.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

#include "check.hpp"
#include "console/console.hpp"
#include "console/ruleset.hpp"

namespace cl = ge::classic;
namespace gc = ge::console;

namespace {

const gc::RuleLock* lock_of(const gc::Ruleset& r, std::string_view name) {
  for (const gc::RuleLock& l : r.locks)
    if (l.name == name) return &l;
  return nullptr;
}

bool refuses(const gc::Ruleset& r, std::string_view cmd) {
  for (const gc::RuleRefusal& f : r.refused)
    if (f.command == cmd) return true;
  return false;
}

void check_book(std::span<const gc::Ruleset> book) {
  CHECK(!book.empty());
  CHECK(book.front().name == "default");
  CHECK(book.front().locks.empty() && book.front().refused.empty());
  // `competition` is every game's, under that one name; and every ruleset of every game holds the
  // shared list of what we add, which the plain book (no game's own locks) says.
  CHECK(book.size() >= 2 && book[1].name == "competition");
  const gc::Ruleset& plain = cl::competition_rulesets()[1];
  size_t shared = 0;
  for (const gc::RuleLock& ours : plain.locks) {
    if (ours.name == "cl_hit_markers") break;  // the community clients' aids, the list's end
    shared++;
    for (const gc::Ruleset& r : book.subspan(1)) {
      const gc::RuleLock* l = lock_of(r, ours.name);
      CHECK_MSG(l != nullptr && l->value == ours.value && l->max == ours.max,
                std::string(r.name) + " " + std::string(ours.name));
    }
  }
  CHECK(shared >= 18);
  for (const gc::Ruleset& r : book.subspan(1)) {
    for (size_t i = 0; i < r.locks.size(); i++)  // a setting is held once
      CHECK_MSG(lock_of(r, r.locks[i].name) == &r.locks[i], std::string(r.locks[i].name));
    CHECK(refuses(r, "+rjump") && refuses(r, "+rrjump"));
    // The recipe commands drive a window by themselves: never under a ruleset, match or not.
    for (const char* recipe : {"sleep", "menu_press", "menu_select", "menu_list", "entlist"}) {
      CHECK(refuses(r, recipe));
      for (const gc::RuleRefusal& f : r.refused)
        if (f.command == recipe) CHECK(!f.match_only);
    }
    CHECK(!r.title.empty() && r.title.back() == '.');
    for (char c : r.name) CHECK(c >= 'a' && c <= 'z');
  }
}

}  // namespace

TEST(every_book_starts_free_and_turns_ours_off_elsewhere) {
  check_book(cl::qw_rulesets());
  check_book(cl::q2_rulesets());
  check_book(cl::competition_rulesets());
  CHECK(cl::qw_rulesets().size() == 7);
  CHECK(cl::q2_rulesets().size() == 3 && cl::q2_rulesets()[2].name == "duel");
  CHECK(cl::competition_rulesets().size() == 2);
}

TEST(smackdown_holds_the_league_settings) {
  const gc::Ruleset& s = cl::qw_rulesets()[2];
  CHECK(s.name == "smackdown");
  CHECK(lock_of(s, "allow_scripts")->value == "0");
  CHECK(lock_of(s, "cl_hud")->value == "0");
  CHECK(lock_of(s, "scr_allowsnap")->value == "1");
  CHECK(lock_of(s, "cl_physfps")->max == 77);
  CHECK(lock_of(s, "v_rollangle")->max == 5);
  CHECK(refuses(s, "timerefresh"));
  // Nothing shows what is out of view: no shadow of a player, an item or a shot, no light of
  // theirs reaching further than the game's.
  for (const char* n : {"r_shadows_live", "r_shadows", "r_fx_lights_reach", "r_fx_lights_bold"})
    CHECK_MSG(lock_of(s, n) != nullptr && lock_of(s, n)->value == "0", n);
  // The level's own reflections stay, and liquids are clear only where the map is so.
  for (const char* n : {"r_mirrors", "r_water_clear"})
    CHECK_MSG(lock_of(s, n) != nullptr && lock_of(s, n)->value == "2", n);
  // From under water nothing shows through its surface.
  CHECK(lock_of(s, "r_water_under") != nullptr && lock_of(s, "r_water_under")->value == "0");
  // An explosion bends to the level, never to a player beside it.
  CHECK(lock_of(s, "r_explosions_bend") != nullptr && lock_of(s, "r_explosions_bend")->max == 1);
  // The modern picture and its light stay the player's.
  CHECK(lock_of(s, "r_enhance") == nullptr && lock_of(s, "r_living") == nullptr);
}

// What the original games have of their own stays allowed: Quake II's round shadows, and Quake III
// Arena's, are the game.
TEST(competition_leaves_each_game_what_it_always_had) {
  const gc::Ruleset& any = cl::competition_rulesets()[1];
  const gc::Ruleset& quake = cl::qw_rulesets()[1];
  for (const char* n : {"r_shadows", "r_powershells", "r_itempulse"}) {
    CHECK_MSG(lock_of(any, n) == nullptr, n);
    CHECK_MSG(lock_of(quake, n) != nullptr && lock_of(quake, n)->value == "0", n);
  }
  for (const gc::Ruleset* r : {&any, &quake}) CHECK(r->quiet_triggers && refuses(*r, "+rjump"));
}

// What the leagues mean: the picture is the player's, what plays or times for him is not. Quake's
// `competition` is smackdown's list; other games' keeps the community clients' aids off, which no
// server of theirs limits.
TEST(competition_follows_smackdown) {
  const gc::Ruleset& quake = cl::qw_rulesets()[1];
  const gc::Ruleset& smackdown = cl::qw_rulesets()[2];
  CHECK(quake.locks.size() == smackdown.locks.size());
  for (const gc::RuleLock& l : smackdown.locks)
    CHECK_MSG(lock_of(quake, l.name) != nullptr, std::string(l.name));
  const gc::Ruleset& any = cl::competition_rulesets()[1];
  for (const char* n : {"v_viewheight", "r_fullbrightskins"}) {
    CHECK_MSG(lock_of(quake, n) == nullptr, n);
    CHECK_MSG(lock_of(any, n) != nullptr && lock_of(any, n)->value == "0", n);
  }
  for (const gc::Ruleset* r : {&quake, &any, &cl::q2_rulesets()[1], &cl::q2_rulesets()[2]}) {
    for (const char* n : {"exec", "play", "packet", "set_calc", "set_eval", "timerefresh"})
      CHECK_MSG(refuses(*r, n), n);
    for (const char* n : {"enemyskin", "enemycolor", "crosshair", "fov", "r_enhance"})
      CHECK_MSG(lock_of(*r, n) == nullptr, n);
  }
}

TEST(the_ruleset_rides_in_the_user_info) {
  CHECK(cl::ruleset_info_key(false) == "*rsn");
  CHECK(cl::ruleset_info_key(true) == "rsn");
}

TEST(f_ruleset_is_the_word_alone_or_with_digits) {
  CHECK(cl::fair_query("bob: f_ruleset\n", "f_ruleset"));
  CHECK(cl::fair_query("bob: f_ruleset 4812  \n", "f_ruleset"));
  CHECK(cl::fair_query("a: b: f_ruleset", "f_ruleset"));  // a name holding ": "
  std::string red = "bob: f_ruleset";
  for (size_t i = 5; i < red.size(); ++i) red[i] = static_cast<char>(red[i] | 0x80);
  CHECK(cl::fair_query(red, "f_ruleset"));                     // coloured letters count as plain
  CHECK(cl::fair_query("bob^7: ^2f_ruleset\n", "f_ruleset"));  // and colour codes are passed over
  CHECK(!cl::fair_query("bob: f_rulesets", "f_ruleset"));
  CHECK(!cl::fair_query("bob: f_ruleset please", "f_ruleset"));
  CHECK(!cl::fair_query("f_ruleset", "f_ruleset"));  // no speaker
}

TEST(the_answer_names_server_version_ruleset_and_aids) {
  cl::FairFacts f{
      .server = "10.0.0.1:27500", .version = "ShootersEdge 0.1", .ruleset = "smackdown"};
  CHECK(cl::ruleset_reply(f) == "10.0.0.1:27500 ShootersEdge 0.1 smackdown-msfi");
  f.ruleset = "default";
  f.modified = true;
  f.side_step = true;
  CHECK(cl::ruleset_reply(f) == "10.0.0.1:27500 ShootersEdge 0.1 default+mi-sf");
  CHECK(cl::fair_help().find("f_ruleset check") != std::string::npos);
}

TEST(one_answer_every_twenty_seconds) {
  cl::FairReplies r;
  CHECK(r.may_answer(100));
  CHECK(!r.may_answer(110));
  CHECK(r.may_answer(120));
}

TEST(a_classic_book_holds_the_window_settings) {
  gc::Console con{false};
  gc::Cvar& ce = con.cvars().add({.name = "r_enhance", .fallback = "1", .flags = gc::kArchive});
  gc::Cvar& mirrors =
      con.cvars().add({.name = "r_mirrors", .fallback = "1", .flags = gc::kArchive});
  gc::Rulesets r(con);
  r.set_book(cl::q2_rulesets());
  con.execute("ruleset duel");
  r.update();
  CHECK(ce.value == "1");       // the modern picture is allowed,
  CHECK(mirrors.value == "2");  // its mirrors showing the level alone
  con.clear_output();
  con.execute("r_mirrors 1");
  CHECK(mirrors.value == "2");
  bool said = false;
  for (const std::string& l : con.output())
    said = said || l.find("r_mirrors is locked by the duel ruleset.") != std::string::npos;
  CHECK(said);
}

// Neither the lamp on a player's chest nor the look of a power on its carrier, who is easier to
// spot by it, is allowed in any competition of any game.
TEST(the_flashlight_and_the_powers_looks_are_off_in_every_competition) {
  for (const auto& book : {cl::qw_rulesets(), cl::q2_rulesets(), cl::competition_rulesets()})
    for (const gc::Ruleset& r : book)
      for (const std::string_view name : {"r_flashlight", "r_powerups"}) {
        const bool held = std::ranges::any_of(
            r.locks, [&](const gc::RuleLock& l) { return l.name == name && l.value == "0"; });
        CHECK_MSG(held == (r.name != "default"), std::string(r.name) + " " + std::string(name));
      }
}

// The dead die as each game made them: no limp bodies of ours, no more blood of a burst.
TEST(only_the_games_own_deaths_and_gibs_are_shown_in_every_competition) {
  for (const auto& book : {cl::qw_rulesets(), cl::q2_rulesets(), cl::competition_rulesets()})
    for (const gc::Ruleset& r : book) {
      for (const std::string_view name : {"v_ragdoll", "r_blood_gibs"}) {
        const gc::RuleLock* l = lock_of(r, name);
        CHECK_MSG((l != nullptr && l->value == "0") == (r.name != "default"),
                  std::string(r.name) + " " + std::string(name));
      }
      // Hiding them altogether is the player's choice, as the leagues have it.
      CHECK(lock_of(r, "cl_deadbodyfilter") == nullptr && lock_of(r, "cl_gibfilter") == nullptr);
    }
}

TEST(the_strict_sets_keep_scripts_off_the_team_macros) {
  const auto allows = [](const gc::Ruleset& r, std::string_view cmd) {
    for (std::string_view c : r.team_macro_commands)
      if (c == cmd) return true;
    return false;
  };
  for (const gc::Ruleset& r : cl::qw_rulesets()) {
    const bool strict = r.name == "smackdown" || r.name == "smackdrive" || r.name == "qcon" ||
                        r.name == "thunderdome" || r.name == "competition";
    CHECK(r.quiet_triggers == strict);
    CHECK(r.team_macro_commands.empty() == !strict);
    if (strict) {
      CHECK(allows(r, "say_team") && allows(r, "if") && allows(r, "tp_msgreport"));
      CHECK(!allows(r, "impulse") && !allows(r, "weapon"));
    }
    CHECK(r.wait_limit == (r.name == "qcon" ? 10 : 0));
  }
  // Quake II's duel keeps scripts off them too: the team macros are every classic game's.
  for (const gc::Ruleset& r : cl::q2_rulesets())
    CHECK(r.team_macro_commands.empty() == (r.name == "default"));
}

TEST(f_fakeshaft_says_the_beams_smoothing) {
  CHECK(cl::fakeshaft_words(1) == "fakeshaft on");
  CHECK(cl::fakeshaft_words(0) == "fakeshaft off");
  CHECK(cl::fakeshaft_words(0.375) == "fakeshaft 37.5%");
}
