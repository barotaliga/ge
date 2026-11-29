// Functions, conditions, variables and blocks in the console language: `func` with parameters and
// `return`, called as a command and inside an expression; `cond` as a named test for `if`; `var`
// in a function's frame and in the session; `{ }` blocks over several lines for if, else, func and
// alias; a function that waits or loops forever is stopped; the names they may not take.
//
// ge:summary Tests the console's functions, conditions, variables and { } blocks
// ge:keywords test console func cond return var block braces multi-line expression-call
// ge:skill console testing
#include <string>

#include "check.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"
#include "console/lex.hpp"

using namespace ge::console;

namespace {

struct Fixture {
  Console con;
  Fixture() {
    con.cvars().add({.name = "health", .fallback = "100"});
    con.cvars().add({.name = "out", .fallback = "", .kind = CvarKind::text});
  }
  std::string out() { return con.cvars().find("out")->value; }
  std::string last() { return con.output().empty() ? "" : con.output().back(); }
};

}  // namespace

TEST(a_block_keeps_its_lines_in_one_command) {
  const auto lines = split_commands("if 1 {\n  echo a; echo b\n} else {\n  echo c\n}\necho d");
  CHECK_MSG(lines.size() == 2, std::to_string(lines.size()));
  CHECK(lines[0].line == 1 && lines[1].line == 6 && lines[1].text == "echo d");
  // A brace inside a word or in quotes is text.
  CHECK(split_commands("say {red}; echo x").size() == 2);
  CHECK(split_commands("say \"{\"\necho x").size() == 2);
}

TEST(an_if_block_runs_one_branch_of_several_lines) {
  Fixture f;
  f.con.execute("if $health > 50 then {\n  set out big\n  echo yes\n} else {\n  set out small\n}");
  CHECK_MSG(f.out() == "big", f.out());
  f.con.execute("set health 10\nif (%health > 50) { set out big } else { set out small }");
  CHECK_MSG(f.out() == "small", f.out());
  f.con.execute("if $health == 5 { set out five } else if $health == 10 { set out ten }");
  CHECK_MSG(f.out() == "ten", f.out());
}

TEST(a_function_answers_what_return_gives) {
  Fixture f;
  f.con.execute(
      "func half(x) {\n"
      "  if (x < 2) {\n"
      "    return 0\n"
      "  }\n"
      "  return x / 2\n"
      "  set out never\n"
      "}\n"
      "set_eval out half(9) + 1");
  CHECK_MSG(f.out() == "5.5", f.out());
  f.con.execute("set_eval out half(1)");
  CHECK_MSG(f.out() == "0", f.out());
  f.con.execute("func greet(who) { set out \"hi $who\" }\ngreet bob");
  CHECK_MSG(f.out() == "hi bob", f.out());
}

TEST(a_condition_is_a_named_test_for_if) {
  Fixture f;
  f.con.execute("cond low %health < 30\nif low { set out low } else { set out fine }");
  CHECK_MSG(f.out() == "fine", f.out());
  f.con.execute("set health 20\nif low then set out low");
  CHECK_MSG(f.out() == "low", f.out());
  f.con.execute("if (low and %health > 10) { set out both }");
  CHECK_MSG(f.out() == "both", f.out());
}

TEST(a_variable_is_the_functions_own_or_the_sessions) {
  Fixture f;
  f.con.execute(
      "var count 0\n"
      "func bump() {\n"
      "  var step = 2\n"
      "  var count = count + step\n"
      "}\n"
      "bump\nbump\nset out $count");
  CHECK_MSG(f.out() == "4", f.out());
  CHECK(f.con.var("step") == nullptr);  // the call's own, gone with it
  CHECK(f.con.session_vars().count("count") == 1);
  f.con.execute("var health 3");
  CHECK_MSG(f.last().find("is a setting") != std::string::npos, f.last());
  f.con.execute("unvar count\nset out $count");
  CHECK_MSG(f.out() == "$count", f.out());
}

TEST(a_function_cannot_wait_and_cannot_run_forever) {
  Fixture f;
  f.con.execute("func slow() { wait; set out late }\nslow\nset out after");
  CHECK_MSG(f.out() == "after", f.out());
  bool said = false;
  for (const std::string& l : f.con.output()) said = said || l.find("a wait") != std::string::npos;
  CHECK(said);
  f.con.execute("func again() { again }\nagain\nset out survived");
  CHECK_MSG(f.out() == "survived", f.out());
}

TEST(the_builtins_answer_inside_any_expression) {
  Fixture f;
  f.con.execute("set_eval out max(3, min(9, 7), 2) + abs(-1)");
  CHECK_MSG(f.out() == "8", f.out());
  f.con.execute("set_eval out clamp(%health, 0, 50) + len(\"abc\")");
  CHECK_MSG(f.out() == "53", f.out());
  f.con.execute("if (contains(\"Quad Damage\", \"quad\") and exists(\"health\")) { set out ok }");
  CHECK_MSG(f.out() == "ok", f.out());
  f.con.execute("func max() { echo no }");
  CHECK_MSG(f.last().find("is a command") != std::string::npos, f.last());
}

TEST(an_alias_block_runs_its_lines_and_saves_as_one) {
  Fixture f;
  f.con.execute("alias both {\n  set out one\n  set out two\n}\nboth");
  CHECK_MSG(f.out() == "two", f.out());
  const std::string saved = f.con.save_text();
  CHECK_MSG(saved.find("alias both {\nset out one\n  set out two\n}\n") != std::string::npos,
            saved);
  Console again;
  again.cvars().add({.name = "out", .fallback = "", .kind = CvarKind::text});
  again.execute(saved + "\nboth");
  CHECK(again.cvars().find("out")->value == "two");
}

TEST(a_bindif_releases_the_button_its_press_took) {
  Fixture f;
  Button& attack = f.con.add_button("attack", "fire");
  Button& jump = f.con.add_button("jump", "jump");
  f.con.execute("var ready 1\nbindif mouse1 (ready == 1) +attack else +jump");
  CHECK_MSG(
      f.con.binds().get(BindMode::game, "mouse1") == "if (ready == 1) then +attack else +jump",
      f.con.binds().get(BindMode::game, "mouse1"));
  f.con.key("mouse1", true);
  f.con.run();
  CHECK(attack.down() && !jump.down());
  f.con.execute("var ready 0");  // the condition turns while the key is down
  f.con.key("mouse1", false);
  f.con.run();
  CHECK(!attack.down() && !jump.down());
  f.con.key("mouse1", true);
  f.con.run();
  CHECK(jump.down() && !attack.down());
  f.con.key("mouse1", false);
  f.con.run();
  CHECK(!jump.down());
  // A condition's name, and a branch of several commands.
  f.con.execute(
      "cond hurt %health < 50\nbindif f \"hurt\" \"set out heal; echo low\" else set out ok");
  f.con.key("f", true);
  f.con.run();
  CHECK_MSG(f.out() == "ok", f.out());
  f.con.execute("set health 10");
  f.con.key("f", true);
  f.con.run();
  CHECK_MSG(f.out() == "heal", f.out());
  // It saves as the bind it is, and reads back the same.
  const std::string saved = f.con.save_text();
  CHECK_MSG(saved.find("bind f \"if hurt then set out heal; echo low else set out ok\"") !=
                std::string::npos,
            saved);
}

TEST(a_game_value_and_a_game_function_are_held_by_a_rulesets_limit) {
  Fixture f;
  int hp = 30;
  f.con.add_macro("hp", [&hp] { return std::to_string(hp); }, MacroKind::team);
  f.con.add_game_func(
      "has_weapon",
      [](const std::vector<ExprValue>& a, ExprValue& out, std::string& why) {
        if (a.size() != 1) {
          why = "has_weapon takes 1 value";
          return false;
        }
        out = {ExprValue::Kind::integer, a[0].num == 7 ? 1.0 : 0.0, {}};
        return true;
      },
      MacroKind::team);
  // With no ruleset, every game value and function is the script's.
  f.con.execute("if (hp < 50 and has_weapon(7)) { set out low }");
  CHECK_MSG(f.out() == "low", f.out());
  f.con.execute("cond weak hp < 50\nfunc state() { return hp }\nset_eval out state() + 1");
  CHECK_MSG(f.out() == "31", f.out());
  // A strict ruleset: a line that read one, itself or through a function or condition it called,
  // runs only the limit's commands.
  f.con.limit_team_macros({.owner = "ruleset", .why = " is not allowed here", .allowed = {"echo"}});
  f.con.execute("set out none\nif weak { set out acted }");
  CHECK_MSG(f.out() == "none", f.out());
  f.con.execute("if (state() > 0) { set out acted }");
  CHECK_MSG(f.out() == "none", f.out());
  f.con.execute("if weak { echo weak now }");
  CHECK_MSG(f.last() == "weak now", f.last());
  f.con.add_button("attack", "fire");
  f.con.execute("bindif mouse1 weak +attack");
  f.con.key("mouse1", true);
  f.con.run();
  CHECK_MSG(f.last() == "+attack is not allowed here", f.last());
  // Lines that read no team value are the player's as ever.
  f.con.execute("set out free");
  CHECK_MSG(f.out() == "free", f.out());
}

TEST(the_players_hands_read_as_functions) {
  Fixture f;
  f.con.add_button("attack", "fire");
  f.con.add_button("jump", "jump");
  f.con.execute("bind mouse1 +attack");
  ExprValue v;
  std::string why;
  f.con.key("mouse1", true);
  f.con.run();
  CHECK_MSG(f.con.eval("is_firing() + held('+attack') + held('jump') + key_down('MOUSE1')", v, why),
            why);
  CHECK_MSG(expr_text(v) == "3", expr_text(v));
  f.con.key("mouse1", false);
  f.con.run();
  CHECK(f.con.eval("is_firing() + key_down('mouse1')", v, why) && expr_text(v) == "0");
}

// The reference manual and `script help` read every value's and function's description off the
// console: the expressions' own functions and the console's game functions carry one each.
TEST(every_builtin_and_engine_function_says_what_it_answers) {
  Fixture f;
  for (const ValueDoc& d : Console::builtin_func_docs()) {
    CHECK_MSG(!d.help.empty() && !d.args.empty(), d.name);
    CHECK(Console::builtin_func(d.name));
  }
  CHECK(!Console::builtin_func("health"));
  const std::vector<ValueDoc> funcs = f.con.game_func_docs();
  CHECK(!funcs.empty());
  for (const ValueDoc& d : funcs) CHECK_MSG(!d.help.empty(), d.name);
  f.con.add_macro("health", [] { return std::string("7"); }, MacroKind::team, "Your health.");
  bool found = false;
  for (const ValueDoc& d : f.con.value_docs())
    found = found || (d.name == "health" && d.team && d.help == "Your health.");
  CHECK(found);
}
