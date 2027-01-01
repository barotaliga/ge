// Tests: `scope <game>` in a config file (engine/console/scope.hpp): braces and the open form,
// whose each line is, what runs for the loaded game and what is kept for the others, line numbers,
// and one setting changed inside and outside a scope.
//
// ge:summary Tests: scopes in a config: lines for one game, kept, passed over, edited in place
// ge:keywords test scope scope_parts text_for braces per-game cfg_with exec
// ge:skill console testing
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cfg_edit.hpp"
#include "console/console.hpp"
#include "console/scope.hpp"

namespace con = ge::console;

namespace {

std::string told(std::string_view text) {
  std::string out;
  for (const con::ScopePart& p : con::scope_parts(text)) {
    if (p.mark) continue;
    out += std::to_string(p.line) + "[";
    for (const std::string& n : p.names) out += (out.back() == '[' ? "" : " ") + n;
    out += "]" + std::string(text.substr(p.from, p.to - p.from)) + "|";
  }
  return out;
}

// `got` and what it should be, on lines of their own.
std::string told_apart(const std::string& got, const std::string& want) {
  return "\n  got  " + got + "\n  want " + want;
}
#define CHECK_TEXT(got, want) CHECK_MSG((got) == (want), told_apart((got), (want)))

// A console of several games with Quake II loaded, its files `files`.
struct Games {
  con::Console c{false};
  std::map<std::string, std::string> files;
  std::vector<std::string> ran;
  Games() {
    for (const char* n : {"gamma", "volume"})
      c.cvars().add({.name = n, .fallback = "1", .flags = con::kArchive});
    c.cvars().know_scope("q3", "baseq3");
    c.cvars().know_scope("q2", "baseq2");
    c.cvars().set_scope_names({"q2"});
    c.cvars().set_scope("baseq2");
    c.set_files(
        [this](std::string_view n, std::string& t) {
          const auto at = files.find(std::string(n));
          if (at == files.end()) return false;
          t = at->second;
          return true;
        },
        {});
    c.add_command("note", "note <word>: for the test", [this](con::Console&, const con::Args& a) {
      ran.push_back(a.size() > 1 ? a[1] : "");
    });
  }
  std::string noted() const {
    std::string out;
    for (const std::string& r : ran) out += r + " ";
    return out;
  }
  std::string own(const char* name, const char* scope) {
    const con::Cvar* v = c.cvars().find(name);
    const auto at = v->scoped.find(scope);
    return at == v->scoped.end() ? "-" : at->second;
  }
};

}  // namespace

TEST(every_line_knows_whose_it_is) {
  CHECK_TEXT(told("a 1\nscope qw {\n  b 2 // x\n  c 3; d 4\n}\ne 5\n"),
             std::string("1[]a 1|3[qw]b 2|4[qw]c 3|4[qw]d 4|6[]e 5|"));
  CHECK_TEXT(told("scope QW\nb 2\nscope q2 q3\nc 3\nscope\nd 4"),
             std::string("2[qw]b 2|4[q2 q3]c 3|6[]d 4|"));
  // The brace below, both on one line, one inside another, and back to the open one after it.
  CHECK_TEXT(told("scope qw // mine\n{\nb 2\n}\nc 3"), std::string("3[qw]b 2|5[]c 3|"));
  CHECK_TEXT(told("scope qw { b 2; c 3 } ; d 4"), std::string("1[qw]b 2|1[qw]c 3|1[]d 4|"));
  CHECK_TEXT(told("scope qw\na 1\nscope q2 {\nb 2\n}\nc 3"),
             std::string("2[qw]a 1|4[q2]b 2|6[qw]c 3|"));
  // Another command's block is one command; a brace never closed runs to the end.
  CHECK_TEXT(told("scope qw {\nif $x then {\n a 1\n}\nb 2"),
             std::string("2[qw]if $x then {\n a 1\n}|5[qw]b 2|"));
}

TEST(a_file_without_scopes_reads_as_it_was) {
  // An alias by that name, quoted and commented words, and a brace of its own.
  const std::string old =
      "alias scope \"fov 30\"\nscope\n// scope qw {\nsay \"scope qw\"\nscope 30\n";
  CHECK_TEXT(told(old),
             std::string("1[]alias scope \"fov 30\"|2[]scope|4[]say \"scope qw\"|5[]scope 30|"));
  CHECK(!con::may_have_scopes("gamma 1\nbind x fire"));
}

TEST(a_scope_sets_its_games_own_value_and_runs_its_commands_only_there) {
  Games g;
  g.files["a.cfg"] =
      "gamma 1.1\n"
      "scope q2 {\n  gamma 1.2\n  note two\n  exec b\n}\n"
      "scope q3 {\n  seta gamma 1.3\n  note three\n  sv_only_there 1\n}\n"
      "scope q2 q3\nvolume 0.5\nnote both\n";
  g.files["b.cfg"] = "note inner\nscope q3\nnote never\n";
  CHECK(g.c.exec_file("a"));
  g.c.run();
  CHECK_TEXT(g.noted(), std::string("two inner both "));
  CHECK_TEXT(g.c.cvars().find("gamma")->value, std::string("1.2"));
  CHECK_TEXT(g.c.cvars().find("gamma")->common, std::string("1.1"));
  CHECK_TEXT(g.own("gamma", "baseq3"), std::string("1.3"));
  CHECK_TEXT(g.own("volume", "baseq2"), std::string("0.5"));
  CHECK_TEXT(g.own("volume", "baseq3"), std::string("0.5"));
  CHECK(g.c.problems().empty());
  // The same as the prefix on each line: a save writes it so.
  CHECK(g.c.save_text({}).find("baseq3:gamma") != std::string::npos);
}

TEST(a_name_no_game_has_is_told_with_its_line_and_problems_keep_theirs) {
  Games g;
  g.files["a.cfg"] = "gamma 1\nscope quaek2 {\n  gamma 5\n}\nscope q2 {\n  nonsense_word\n}\n";
  g.c.exec_file("a");
  g.c.run();
  CHECK(g.c.problems().size() == 2);
  CHECK(g.c.problems()[0].where.line == 2);
  CHECK(g.c.problems()[0].severity == con::Problem::Severity::warning);
  CHECK(g.c.problems()[1].where.line == 6);
  CHECK_TEXT(g.c.cvars().find("gamma")->value, std::string("1"));
}

TEST(a_program_of_one_game_reads_its_own_lines_plain) {
  con::Console c{false};
  c.cvars().add({.name = "rate", .fallback = "1"});
  c.cvars().set_scope_names({"qw"});
  c.append("rate 2\nscope qw { rate 3 }\nscope q2 { rate 4 }\n", con::Source::local,
           {"server.cfg", 1});
  c.run();
  CHECK_TEXT(c.cvars().find("rate")->value, std::string("3"));
  CHECK_TEXT(
      con::text_for("a 1\nscope q2 {\nb 2\n}\nc 3", [](const std::string& n) { return n == "qw"; }),
      std::string("a 1\n;\n\n;\nc 3"));
}

TEST(one_setting_changed_in_a_file_with_scopes) {
  Games g;
  const std::string cfg = "gamma 1\nscope q2 {\n  gamma 2 // dim\n}\nscope q3\ngamma 3\n";
  // The loaded game's own, where it stands.
  CHECK_TEXT(con::cfg_with(g.c, cfg, "game:gamma", "4"),
             std::string("gamma 1\nscope q2 {\n  gamma \"4\" // dim\n}\nscope q3\ngamma 3\n"));
  CHECK_TEXT(con::cfg_with(g.c, cfg, "game:gamma", std::nullopt),
             std::string("gamma 1\nscope q2 {\n}\nscope q3\ngamma 3\n"));
  // Everybody's: the common line, and the loaded game's own gives way, as a typed name does.
  CHECK_TEXT(con::cfg_with(g.c, cfg, "gamma", "4"),
             std::string("gamma \"4\"\nscope q2 {\n}\nscope q3\ngamma 3\n"));
  // A new line never lands in the scope that runs to the end.
  CHECK_TEXT(
      con::cfg_with(g.c, cfg, "volume", "4"),
      std::string("gamma 1\nscope q2 {\n  gamma 2 // dim\n}\nvolume \"4\"\nscope q3\ngamma 3\n"));
  CHECK(!con::cfg_sets(g.c, "scope q3 {\ngamma 3\n}\n", "gamma"));
  // Said for several games: left alone.
  const std::string now = con::cfg_with(g.c, "scope q2 q3 {\n gamma 3\n}\n", "game:gamma", "4");
  CHECK_TEXT(now, std::string("scope q2 q3 {\n gamma 3\ngame:gamma \"4\"\n}\n"));
  g.files["a.cfg"] = now;
  g.c.exec_file("a");
  g.c.run();
  CHECK_TEXT(g.own("gamma", "baseq2"), std::string("4"));
  CHECK_TEXT(g.own("gamma", "baseq3"), std::string("3"));
}

TEST(a_game_named_before_a_setting_is_the_scopes_game) {
  Games g;
  g.files["a.cfg"] = "Q2:gamma 2\nq3:gamma 3\nother:gamma 4\n";
  CHECK(g.c.exec_file("a"));
  g.c.run();
  CHECK_TEXT(g.own("gamma", "baseq2"), std::string("2"));
  CHECK_TEXT(g.own("gamma", "baseq3"), std::string("3"));
  CHECK_TEXT(g.own("gamma", "other"), std::string("4"));  // nobody's name stays as it is
}
