// The console language's text: splitting commands, words, $ expansion and alias arguments.
//
// ge:summary Tests the console lexer: ; and lines, quotes, comments, $ expansion, $1..$9 and $*
// ge:keywords test console lexer split_commands tokenize expand substitute_args quote
// ge:skill console testing
#include "check.hpp"
#include "console/lex.hpp"

using namespace ge::console;

TEST(commands_split_on_semicolons_and_lines_outside_quotes) {
  const auto l = split_commands("a 1; b \"x;y\" // c; d\n\n  e  \r\nf // only a comment\n// x\n");
  CHECK(l.size() == 4);
  CHECK(l[0].text == "a 1" && l[0].line == 1);
  CHECK(l[1].text == "b \"x;y\"" && l[1].line == 1);
  CHECK(l[2].text == "e" && l[2].line == 3);
  CHECK(l[3].text == "f" && l[3].line == 4);
  // A // inside quotes is kept (a URL).
  const auto u = split_commands("echo \"http://x\"");
  CHECK(u.size() == 1 && u[0].text == "echo \"http://x\"");
}

TEST(words_and_quotes) {
  const auto w = tokenize("bind  space \"+jump; say hi\" x");
  CHECK(w.size() == 4);
  CHECK(w[2] == "+jump; say hi");
  const auto e = tokenize("set name \"\"");
  CHECK(e.size() == 3 && e[2].empty());
  CHECK(tokenize("echo \"open").back() == "open");
  CHECK(rest_after("alias a \"b c\" d", 2) == "\"b c\" d");
  // A line's end is a word's own text outside a block (a trigger's message keeps it), and parts
  // words only in a command a block spreads over several lines.
  CHECK(tokenize("echo got: quad up\n").back() == "up\n");
  const auto b = tokenize("func f() {\necho hi\n}");
  CHECK(b.size() == 6 && b[3] == "echo" && b[5] == "}");
}

TEST(expansion) {
  auto lookup = [](std::string_view n, std::string& out) {
    if (n == "a") out = "1";
    if (n == "b.c") out = "two";
    return n == "a" || n == "b.c";
  };
  CHECK(expand("x $a ${a}b $b.c $nope $$a $", lookup) == "x 1 1b two $nope $a $");
  CHECK(expand("$1 ${ $", lookup) == "$1 ${ $");
}

TEST(alias_arguments) {
  CHECK(substitute_args("say $1 to $2; echo $*", {"greet", "hi", "two words"}) ==
        "say hi to two words; echo hi \"two words\"");
  CHECK(substitute_args("echo $3 $$x", {"a"}) == "echo  $$x");
  CHECK(quote("a b") == "\"a b\"" && quote("ab") == "ab" && quote("") == "\"\"");
}

TEST(alias_arguments_in_every_classic_form) {
  const std::vector<std::string> args = {"go", "a", "b", "c", "d"};
  CHECK(substitute_args("echo $0 $@", args) == "echo go a b c d");
  CHECK(substitute_args("echo ${2-3} ${3-} ${9-}.", args) == "echo b c c d .");
  CHECK(substitute_args("echo ${x} ${2-", args) == "echo ${x} ${2-");  // not a run: kept
  CHECK(substitute_args("say_team %2 %1 %h %%5 %0", args) == "say_team b a %h %5 a b c d");
  CHECK(substitute_args("say_team %h $1", args) == "say_team %h a");  // no %digit: kept
  CHECK(substitute_args("echo 100% sure %7", {"x"}) == "echo 100% sure ");
}

TEST(a_value_fitted_to_its_width) {
  CHECK(ge::console::fit_width("75", 4, 'l') == "75  ");
  CHECK(ge::console::fit_width("75", 4, 'r') == "  75");
  CHECK(ge::console::fit_width("75", 5, 'c') == " 75  ");
  CHECK(ge::console::fit_width("rocket", 3, 'l') == "roc");
  // Colour codes and braces take no room, and stay.
  CHECK(ge::console::fit_width("&cf00ra&r", 3, 'l') == "&cf00ra&r ");
  CHECK(ge::console::fit_width("{quad}", 2, 'l') == "{qu}");
}
