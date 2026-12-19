// engine/console/markup: the glyph escapes (the caret's second set, $xHH, the one-character
// dollar escapes with the gold digits, chat leaving the caret alone, one pass that never reads
// its own output, malformed escapes kept as typed) and the colour codes (&cRGB, &r, ^0..^9 read
// into runs, bad codes shown, the rules con_colorcodes gives, a colour carried to the next line
// of one print), and the console's echo and chat under con_escapes.
//
// ge:summary Tests text markup: glyph escapes, colour code runs, con_escapes and con_colorcodes
// ge:keywords test markup glyph-escapes gold-digits second-set colour-codes con_escapes
// ge:keywords con_colorcodes echo chat carry_code
// ge:skill console testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/markup.hpp"
#include "console/view.hpp"

namespace con = ge::console;

namespace {

// Cells as the engine's text, for comparing.
std::string cells(std::initializer_list<int> list) {
  std::string out;
  for (const int c : list) con::append_cell(out, static_cast<uint8_t>(c));
  return out;
}

std::vector<std::pair<std::string, con::Tint>> runs(std::string_view text,
                                                    con::CodeRules rules = {}) {
  std::vector<std::pair<std::string, con::Tint>> out;
  con::MarkupScan scan(text, rules);
  for (con::MarkedRun r; scan.next(r);) out.emplace_back(std::string(r.text), r.tint);
  return out;
}

con::Tint rgb(int r, int g, int b) {
  return {false, static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
}

}  // namespace

TEST(a_caret_moves_the_next_character_into_the_second_set) {
  CHECK(con::glyph_escapes("^h^i") == cells({'h' + 128, 'i' + 128}));
  CHECK(con::glyph_escapes("^^") == cells({'^' + 128}));
  // Before a space or at the end it stays a caret.
  CHECK(con::glyph_escapes("a ^ b^") == "a ^ b^");
  // A cell already in the second set stays as it is; the caret is used up.
  CHECK(con::glyph_escapes("^" + cells({200})) == cells({200}));
}

TEST(dollar_x_and_two_hex_digits_give_that_cell_and_zero_gives_a_space) {
  CHECK(con::glyph_escapes("$x8a") == cells({138}));
  CHECK(con::glyph_escapes("$x8A$x41") == cells({138, 'A'}));
  CHECK(con::glyph_escapes("$x00") == " ");
  CHECK(con::glyph_escapes("$x01") == cells({1}));
  // A bad digit, too few characters or an upper-case X: nothing is replaced.
  CHECK(con::glyph_escapes("$xzz") == "$xzz");
  CHECK(con::glyph_escapes("$x4") == "$x4");
  CHECK(con::glyph_escapes("$X41") == "$X41");
}

TEST(the_dollar_digits_are_the_gold_digits_and_the_rest_of_the_table_holds) {
  CHECK(con::glyph_escapes("$0$9") == cells({18, 27}));
  CHECK(con::glyph_escapes("$[$1$]") == cells({16, 19, 17}));
  CHECK(con::glyph_escapes("$G$R$Y$B$W") == cells({134, 135, 136, 137, 132}));
  CHECK(con::glyph_escapes("$($=$)$a") == cells({128, 129, 130, 131}));
  CHECK(con::glyph_escapes("$<$-$>$,") == cells({29, 30, 31, 28}));
  CHECK(con::glyph_escapes("$.$b$c$d") == cells({156, 139, 141, 141}));
  CHECK(con::glyph_escapes("$\\$:") == cells({13, 10}));
  CHECK(con::glyph_escapes("$$ $^") == "$ ^");
  // Case sensitive, unknown and trailing dollar signs stay.
  CHECK(con::glyph_escapes("$g $q $") == "$g $q $");
}

TEST(one_pass_never_reads_what_it_wrote) {
  CHECK(con::glyph_escapes("$^h") == "^h");
  CHECK(con::glyph_escapes("$$x41") == "$x41");
  CHECK(con::glyph_escapes("$x24x41") == "$x41");  // $x24 is a dollar sign, and stays one
}

TEST(chat_reads_the_dollar_escapes_but_sends_a_caret_as_a_caret) {
  CHECK(con::glyph_escapes("^h $5", con::Escapes::chat) == "^h " + cells({23}));
}

TEST(cells_cross_to_and_from_raw_bytes) {
  const std::string raw(
      "\x12\xe8"
      "a",
      3);
  CHECK(con::cells_text(raw) == cells({18, 232, 'a'}));
  CHECK(con::text_cells(cells({18, 232, 'a'})) == raw);
  CHECK(con::text_cells("\xe2\x82\xac") == "?");  // past the sheet
}

TEST(colour_codes_split_text_into_runs_and_take_no_room) {
  const auto r = runs("a&cf00red&rwhite");
  CHECK(r.size() == 3);
  CHECK(r[0].first == "a" && r[0].second.own);
  CHECK(r[1].first == "red" && r[1].second == rgb(255, 0, 0));
  CHECK(r[2].first == "white" && r[2].second.own);
  CHECK(con::shown_text("&c0F8x&c123") == "x");
  CHECK(runs("&C123")[0].first == "&C123");  // the c is lower case
  // The engine's ten digit colours read alongside.
  CHECK(runs("^2go")[0].second == rgb(0, 255, 0));
}

TEST(a_code_that_is_not_whole_is_shown_as_typed) {
  CHECK(con::shown_text("a&b &c12 &c12g &") == "a&b &c12 &c12g &");
  CHECK(con::shown_text("&c12") == "&c12");
}

TEST(con_colorcodes_reads_colours_shows_them_typed_or_removes_them_plain) {
  CHECK(con::shown_text("&cf00x", con::code_rules(0)) == "&cf00x");
  CHECK(con::shown_text("&cf00x", con::code_rules(1)) == "x");
  const auto plain = runs("&cf00x^1y", con::code_rules(2));
  CHECK(plain.size() == 2 && plain[0].second.own && plain[1].second.own);
}

TEST(a_colour_carries_to_the_next_line_of_one_print_and_not_to_the_next_print) {
  CHECK(con::tint_after("a&c0f0b", {}) == rgb(0, 255, 0));
  CHECK(con::carry_code(rgb(0, 255, 0)) == "&c0f0");
  CHECK(con::carry_code({}).empty());
  con::Console c;
  con::ConsoleView v(c);
  v.add(con::LineKind::output, "&c00fblue\nstill blue");
  v.add(con::LineKind::output, "own");
  const auto page = v.page(3);
  CHECK(page.size() == 3);
  CHECK(page[1]->text == "&c00fstill blue");
  CHECK(page[2]->text == "own");
}

TEST(echo_reads_the_escapes_only_under_con_escapes) {
  con::Console c;
  std::vector<std::string> printed;
  c.set_sink([&](std::string_view line) { printed.emplace_back(line); });
  c.execute("echo \"$1^a\"");
  c.execute("con_escapes 1");
  c.execute("echo \"$1^a\"");
  CHECK(printed.size() >= 2);
  CHECK(printed[printed.size() - 2] == "$1^a");
  CHECK(printed.back() == cells({19, 'a' + 128}));
}

TEST(chat_under_con_escapes_sends_the_glyphs_and_keeps_the_caret) {
  con::Console c;
  con::ConsoleView v(c);
  std::string sent;
  v.set_chat([&](con::ChatTo, std::string_view, std::string_view text) {
    sent = std::string(text);
    return true;
  });
  c.execute("con_escapes 1");
  v.say(con::ChatTo::all, "", "gg $2^x");
  CHECK(sent == "gg " + cells({20}) + "^x");
}
