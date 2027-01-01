// Tests: a setting's words (engine/console/words.hpp): the values grammar, which values fit, and
// the faults a cvar's words can have.
//
// ge:summary Tests: the values grammar, value_fits over patterns and ranges, words_fault
// ge:keywords test values help words_fault value_fits pattern sentence cvar_answer command_answer
// ge:skill console testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"

namespace con = ge::console;

TEST(the_values_grammar_parses_and_its_patterns_match) {
  std::vector<con::ValueEntry> e;
  CHECK(con::parse_values("0: off; 1: on", e) && e.size() == 2 && e[1].meaning == "on");
  CHECK(!con::parse_values("0 off", e));
  CHECK(!con::parse_values("", e));
  CHECK(con::pattern_fits("1..32", "7") && !con::pattern_fits("1..32", "33"));
  CHECK(con::pattern_fits("1..N", "20") && !con::pattern_fits("1..N", "0"));  // one and up
  CHECK(con::pattern_fits("N..0", "-5") && !con::pattern_fits("N..0", "1"));
  CHECK(con::pattern_fits("N", "-2.5") && !con::pattern_fits("N", "x"));
  CHECK(con::pattern_fits("lan", "lan") && !con::pattern_fits("lan", "listed"));
  CHECK(con::pattern_fits("\"\"", "") && !con::pattern_fits("\"\"", "a"));
  CHECK(con::pattern_fits("mono, square", "square") && !con::pattern_fits("mono, square", "round"));
  CHECK(con::pattern_fits("TEXT", "any words at all"));
  CHECK(con::pattern_fits("NAME", "duel"));
  CHECK(con::pattern_fits("N S T", "10 1 1") == false);  // S and T are literal words here
  CHECK(con::pattern_fits("N N N", "10 1 1") && !con::pattern_fits("N N N", "10 1"));
}

TEST(a_value_fits_the_kind_the_range_and_the_values) {
  con::Cvars cvars;
  con::Cvar& slots = cvars.add({.name = "sv_slots",
                                .fallback = "8",
                                .help = "The most players the server seats.",
                                .kind = con::CvarKind::integer,
                                .min = 1,
                                .max = 32,
                                .values = "1..32: that many players"});
  CHECK(con::value_fits(slots, "12") && !con::value_fits(slots, "40"));
  CHECK(!con::value_fits(slots, "many"));
  con::Cvar& vis = cvars.add({.name = "sv_vis",
                              .fallback = "lan",
                              .help = "Who may find the server.",
                              .kind = con::CvarKind::text,
                              .values = "lan: the local network; listed: everyone"});
  CHECK(con::value_fits(vis, "listed") && !con::value_fits(vis, "public"));
  CHECK(con::value_meaning(vis, "lan") == "the local network");
  CHECK(con::words_fault(slots).empty());
  CHECK(con::words_fault(vis).empty());
}

TEST(words_fault_names_what_is_wrong) {
  con::Cvars cvars;
  auto fault = [&](const char* name, const char* help, const char* values, const char* d) {
    return con::words_fault(cvars.add({.name = name,
                                       .fallback = d,
                                       .help = help,
                                       .kind = con::CvarKind::text,
                                       .values = values}));
  };
  CHECK(fault("a", "", "x: y", "").find("no help") != std::string::npos);
  CHECK(fault("b", "the slots.", "x: y", "").find("capital") != std::string::npos);
  CHECK(fault("c", "The slots", "x: y", "").find("full stop") != std::string::npos);
  CHECK(fault("d", "The slots. More here. And here. And more.", "x: y", "").find("three") !=
        std::string::npos);
  CHECK(fault("d2", "The slots. More here. And here.", "x: y", "").empty());
  CHECK(fault("e", "The slots.", "", "").find("no values") != std::string::npos);
  CHECK(fault("f", "The slots.", "nothing", "").find("do not parse") != std::string::npos);
  CHECK(fault("g", "The slots.", "1: one", "2").find("default") != std::string::npos);
  CHECK(fault("h", "The slots.", "1: one; \"\": none", "").empty());
  CHECK(fault("i", "The slots.", "1..M: some", "").find("no range") != std::string::npos);
}

// The default a values text names: a literal entry marked "(the default)", or the value inside
// "(<value> the default)"; none when it names none.
TEST(the_values_name_their_default) {
  CHECK(con::stated_default("0: easy; 1: normal (the default); 2: hard") == "1");
  CHECK(con::stated_default("0..1000: that rate (10 the default)") == "10");
  CHECK(con::stated_default("lan: on the LAN (the default); listed: on the masters") == "lan");
  CHECK(con::stated_default("N: that many").empty());
  CHECK(con::stated_default("1..N: that many (the default)").empty());  // a range names no value
  CHECK(con::stated_default("").empty());
}

// A shared cvar registered with a game's own default: the marks that name it stay, the others go.
TEST(the_values_follow_a_games_own_default) {
  const std::string levels = "0: easy; 1: normal (the default); 2: hard";
  CHECK(con::values_for_default(levels, "1") == levels);
  CHECK(con::values_for_default(levels, "2") == "0: easy; 1: normal; 2: hard");
  const std::string rate = "0: none; 0..4: that strength (0.2 the default)";
  CHECK(con::values_for_default(rate, "0.2") == rate);
  CHECK(con::values_for_default(rate, "1") == "0: none; 0..4: that strength");
  const std::string solid = "0..1: 1 solid (the default), 0.5 half";
  CHECK(con::values_for_default(solid, "1") == solid);  // the entry names it as a word
  CHECK(con::values_for_default(solid, "0.5") == "0..1: 1 solid, 0.5 half");
  CHECK(con::values_for_default("TEXT: a skin (base, the default)", "base") ==
        "TEXT: a skin (base, the default)");
  CHECK(con::values_for_default("TEXT: a skin (base, the default)", "") == "TEXT: a skin");
  CHECK(con::values_for_default("N: that many", "3") == "N: that many");
}

TEST(value_choices_spells_out_a_few_values_and_nothing_for_many) {
  con::Cvar c;
  c.kind = con::CvarKind::text;
  c.values = "lan: the LAN; invite: by invitation; \"\": none";
  CHECK((con::value_choices(c) == std::vector<std::string>{"lan", "invite", "\"\""}));
  c.kind = con::CvarKind::integer;
  c.values = "0: off; 1..3: that level";
  CHECK((con::value_choices(c) == std::vector<std::string>{"0", "1", "2", "3"}));
  c.values = "0: off; 1..N: that many";
  CHECK(con::value_choices(c).empty());
  c.values = "0: off; 1..32: that many";
  CHECK(con::value_choices(c).empty());  // more than eight
  c.kind = con::CvarKind::number;
  c.values = "0..1: that share";
  CHECK(con::value_choices(c).empty());  // any number in between
  c.values = "TEXT: a name";
  CHECK(con::value_choices(c).empty());
  c.values.clear();
  c.kind = con::CvarKind::boolean;
  CHECK((con::value_choices(c) == std::vector<std::string>{"0", "1"}));
  c.kind = con::CvarKind::integer;
  c.min = -1;
  c.max = 1;
  CHECK((con::value_choices(c) == std::vector<std::string>{"-1", "0", "1"}));
  c.max = 100;
  CHECK(con::value_choices(c).empty());
}

TEST(a_name_alone_answers_its_value_help_and_values) {
  con::Cvar c;
  c.name = "r_viewmodel_fov";
  c.value = "64";
  c.fallback = "0";
  c.help = "The held weapon's own lens. A narrower one draws it bigger.";
  c.values = "0: the view's lens (the default); 1..170: that many degrees";
  c.related = "fov r_viewmodel";
  CHECK(
      (con::cvar_answer(c) ==
       std::vector<std::string>{"\"r_viewmodel_fov\" is \"64\" (default \"0\")", "", c.help, "",
                                "  0: the view's lens (the default)", "> 1..170: that many degrees",
                                "", "Related: fov and r_viewmodel"}));
  c.value = "0";
  CHECK(con::cvar_answer(c)[0] == "\"r_viewmodel_fov\" is \"0\" (default)");
  CHECK(con::cvar_answer(c)[4] == "> 0: the view's lens (the default)");
  CHECK(con::related_text("a b c") == "Related: a, b and c");
  CHECK(con::related_text("").empty());
  CHECK(con::sentence_count(c.help) == 2);
  // A command: the usage before its first ": ", the help after it, its values with one marked.
  CHECK((con::command_answer("bind", "bind <key> [command]: Ties a key to a command.", "", "",
                             "unbind") == std::vector<std::string>{"bind <key> [command]", "",
                                                                   "Ties a key to a command.", "",
                                                                   "Related: unbind"}));
  CHECK(con::command_answer("-attack", "+attack: Fires while held.")[0] == "+attack");
  CHECK((con::command_answer("quit", "Leaves the game.", "0: now; 1: later", "1") ==
         std::vector<std::string>{"quit", "", "Leaves the game.", "", "  0: now", "> 1: later"}));
}

TEST(command_fault_names_what_is_wrong_with_a_commands_help) {
  CHECK(con::command_fault("bind", "bind <key> [command]: Ties a key to a command.").empty());
  CHECK(con::command_fault("-attack", "+attack: Fires while held.").empty());
  CHECK(con::command_fault("quit", "").find("no help") == 0);
  CHECK(con::command_fault("quit", "Leaves the game.").find("how to type it") != std::string::npos);
  CHECK(con::command_fault("quit", "quit: leaves the game.").find("capital") != std::string::npos);
  CHECK(con::command_fault("quit", "quit: Leaves the game").find("full stop") != std::string::npos);
  CHECK(con::command_fault("quit", "quit: One. Two. Three. Four.").find("three") !=
        std::string::npos);
}

TEST(every_builtin_command_explains_itself) {
  con::Console c{false};
  int count = 0;
  for (const auto& [name, cmd] : c.commands()) {
    const std::string fault = con::command_fault(name, cmd.help);
    CHECK_MSG(fault.empty(), std::string(name).append(": ").append(fault));
    count++;
  }
  CHECK(count > 20);
}

// A text setting that lists only words takes those and no other, from a player's line or a config.
TEST(a_closed_list_refuses_another_word_by_name) {
  con::Console c;
  std::string look;
  c.cvars().bind({.name = "r_look_test",
                  .fallback = "classic",
                  .help = "The look.",
                  .kind = con::CvarKind::text,
                  .values = "classic: as first made (the default); forge: made again"},
                 &look);
  const auto said = [&c] { return c.output().empty() ? std::string() : c.output().back(); };
  c.execute("r_look_test Forge");  // a capital is no difference
  CHECK(look == "forge");
  for (const char* line : {"r_look_test warden", "set r_look_test warden"}) {
    c.clear_output();
    c.execute(line);
    CHECK(look == "forge");
    CHECK_MSG(said().find("r_look_test has no \"warden\". It takes classic or forge.") !=
                  std::string::npos,
              said());
  }
  con::Cvar& v = *c.cvars().find("r_look_test");
  CHECK(c.cvars().set(v, "", con::Source::local) == con::SetResult::unlisted);
  CHECK(c.cvars().set(v, "warden", con::Source::code) == con::SetResult::changed);  // code may
  // A config read before the setting was registered: the default stands, not the word it held.
  c.cvars().set("hud_look_test", "warden", con::Source::local, true);
  const con::Cvar& late = c.cvars().add({.name = "hud_look_test",
                                         .fallback = "bar",
                                         .kind = con::CvarKind::text,
                                         .values = "bar: a bar (the default); none: nothing"});
  CHECK(late.value == "bar" && late.is_default());
}

TEST(only_a_list_of_plain_words_is_closed) {
  const auto closed = [](const char* values, con::CvarKind kind = con::CvarKind::text) {
    con::Cvar v;
    v.kind = kind;
    v.values = values;
    return con::closed_list(v);
  };
  using Words = std::vector<std::string>;
  CHECK((closed("mono, square: that charset; \"\": the game's") == Words{"mono", "square", ""}));
  for (const char* open : {"empty: no password", "\"\": none; NAME: that one", "\"\": none",
                           "auto: chosen; 0: off", "red: a team; N: a number",
                           "off: none; two words: both", "off: none; HOST:PORT: there", ""})
    CHECK_MSG(closed(open).empty(), open);
  CHECK(closed("low: a; high: b", con::CvarKind::number).empty());
}
