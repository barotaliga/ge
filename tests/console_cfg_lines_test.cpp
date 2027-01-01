// Tests: a cfg read as what each of its lines sets, and one of them changed with every other byte
// kept (engine/console/cfg_lines.hpp).
//
// ge:summary Tests: a cfg's settings, binds and aliases by line, and one changed in place
// ge:keywords test cfg-lines cfg_lines cfg_name cfg_with_line line-number crlf block
// ge:skill console testing
#include <optional>
#include <string>

#include "check.hpp"
#include "console/cfg_lines.hpp"

namespace con = ge::console;

namespace {

con::CfgName name(const std::string& words) {
  con::CfgName n;
  CHECK_MSG(con::cfg_name(words, n), words);
  return n;
}
std::string with(const std::string& text, const std::string& words, const std::string& value,
                 const std::string& verb = "") {
  return con::cfg_with_line(text, name(words), value, verb);
}
std::string without(const std::string& text, const std::string& words) {
  return con::cfg_with_line(text, name(words), std::nullopt);
}

}  // namespace

TEST(each_command_is_read_with_its_line) {
  const auto l = con::cfg_lines(
      "// timelimit 5\nset TimeLimit 20; fraglimit \"3 0\" // both\r\n\nalias go {\n  fov 90\n}\n"
      "bind -menu X \"say hi; quit\"\nunbind y\nunbindall");
  CHECK(l.size() == 6);
  if (l.size() != 6) return;
  CHECK(l[0].name == name("timelimit") && l[0].verb == "set" && l[0].value == "20" &&
        l[0].line == 2);
  CHECK(l[1].name == name("fraglimit") && l[1].value == "3 0" && l[1].line == 2);
  CHECK(l[2].name == name("alias go") && l[2].line == 4);
  CHECK(l[3].name == name("bind -menu x") && l[3].value == "say hi; quit" && l[3].line == 7);
  CHECK(l[4].name == name("bind y") && l[4].value.empty() && l[4].line == 8);
  CHECK(l[5].name.kind == con::CfgKind::command && l[5].line == 9);
  con::CfgName n;
  CHECK(!con::cfg_name("two words", n) && !con::cfg_name("", n) && !con::cfg_name("bind nokey", n));
}

TEST(a_value_is_changed_where_it_stands) {
  // The word before the name, the spacing, the comment and the line ends stay.
  CHECK(with("set  timelimit   20  // min\r\nx 1\r\n", "TIMELIMIT", "10") ==
        "set  timelimit   10  // min\r\nx 1\r\n");
  CHECK(with("hostname \"a b\"; x 1", "hostname", "c") == "hostname \"c\"; x 1");
  CHECK(with("x 1", "x", "a b") == "x \"a b\"");
  // Said twice: the last counts, the others go.
  CHECK(with("x 1 // old\ny 2; x 2; z 3\nx 3\n", "x", "4") == "y 2; z 3\nx 4\n");
  // What is in a block or in quotes is another command's.
  const std::string inner = "alias a {\n  x 1\n}\nbind k \"x 2\"\n";
  CHECK(with(inner, "x", "4", "set") == inner + "set x \"4\"\n");
}

TEST(a_new_line_goes_to_the_end_as_the_file_is_written) {
  CHECK(with("a 1\r\n", "x", "2") == "a 1\r\nx \"2\"\r\n");
  CHECK(with("a 1\r\nb 2", "x", "2") == "a 1\r\nb 2\r\nx \"2\"");
  CHECK(with("", "x", "") == "x \"\"\n");
}

TEST(lines_are_taken_out_whole) {
  CHECK(without("a 1\nx 1 // gone\nb 2\n", "x") == "a 1\nb 2\n");
  CHECK(without("x 1; a 1; x 2 // kept\n", "x") == "a 1 // kept\n");
  CHECK(without("x 1", "x").empty());
  CHECK(without("a 1\n", "x") == "a 1\n");
}

TEST(keys_and_aliases_are_changed_as_settings_are) {
  CHECK(with("bind -menu x a\nbind x b\n", "bind x", "say hi") ==
        "bind -menu x a\nbind x \"say hi\"\n");
  CHECK(with("bind -menu x a\n", "bind -menu x", "b") == "bind -menu x b\n");
  CHECK(with("bind x a\n", "bind x", "") == "unbind x\n");
  CHECK(with("unbind x\n", "bind x", "a") == "bind x \"a\"\n");
  // Below the line that clears every key, or it would do nothing.
  CHECK(with("bind x a\nunbindall\nbind y b\n", "bind x", "c") ==
        "unbindall\nbind x \"c\"\nbind y b\n");
  CHECK(with("alias go {\n  a\n}\n", "alias go", "b") == "alias go \"b\"\n");
  CHECK(without("alias go {\n  a\n}\ny 1\n", "alias go") == "y 1\n");
}

TEST(one_games_lines_are_told_from_everybodys) {
  const std::string cfg =
      "timelimit 10\nscope q2 {\n  timelimit 20 // ours\n  bind x a; fraglimit 3 }\n"
      "q3:timelimit 30\nscope qw q3 { timelimit 40 }\n";
  CHECK(with(cfg, "timelimit", "1").starts_with("timelimit 1\nscope q2 {\n  timelimit 20 "));
  CHECK(without(cfg, "timelimit") == cfg.substr(13));
  CHECK(with(cfg, "q2:timelimit", "5").find("\n  timelimit 5 // ours\n") != std::string::npos);
  CHECK(with(cfg, "Q2:bind x", "b c").find("\n  bind x \"b c\"; fraglimit") != std::string::npos);
  CHECK(without(cfg, "q2:fraglimit").find("\n  bind x a }\n") != std::string::npos);
  CHECK(without(cfg, "q2:timelimit").find("scope q2 {\n  bind x a;") != std::string::npos);
  // Said for two games: left, and this game's own goes below it.
  CHECK(with(cfg, "qw:timelimit", "7") == cfg + "qw:timelimit \"7\"\n");
  CHECK(with(cfg, "q3:timelimit", "7").ends_with("{ timelimit 40 }\nq3:timelimit \"7\"\n") &&
        with(cfg, "q3:timelimit", "7").find("timelimit 30") == std::string::npos);
  CHECK(without(cfg, "qw:timelimit") == cfg);
  CHECK(with("q2:x \"\"\n", "q2:x", "1") == "q2:x \"1\"\n");
  CHECK(with("a 1\n", "qw:bind x", "b") == "a 1\nscope qw { bind x \"b\" }\n");
}

TEST(a_new_line_stays_out_of_a_scope_with_no_braces) {
  CHECK(with("a 1\nscope q2\nb 2\n", "x", "3") == "a 1\nx \"3\"\nscope q2\nb 2\n");
  CHECK(with("scope q2\nb 2\n", "q2:b", "3") == "scope q2\nb 3\n");
  // The one it takes the place of stood below the new line.
  CHECK(
      with("a 1\nscope q2\nbind x a\nscope q2 q3\nbind x b\n", "q2:bind x", "c").find("bind x a") ==
      std::string::npos);
}
