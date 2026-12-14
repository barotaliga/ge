// The roster over a recording (engine/replay/roster_layout.hpp): the pattern's fields, widths and
// sides, cut and unknown fields, the heading in the same columns, which seats get a line, plain
// names, and the seat to watch by a piece of a name.
//
// ge:summary Tests: roster pattern reading, lines, heading, plain names, watch by name
// ge:keywords test replay roster pattern heading plain_name seat_by_text
// ge:skill replay testing
// ge:test tests/replay_roster_layout_test.cpp
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/roster_layout.hpp"

namespace gr = ge::replay;

namespace {

// Each field reads as its letter twice, so a line shows which fields were asked.
std::string doubled(int, char letter) { return std::string(2, letter); }

std::string one_line(std::string_view pattern) {
  const auto pieces = gr::read_pattern(pattern);
  const std::vector<gr::RosterSeat> seats{{false, "x"}};
  const auto lines = gr::roster_lines(pieces, false, gr::RosterMoment::in_play, seats, doubled);
  return lines.empty() ? std::string("<none>") : lines.front().text;
}

std::vector<gr::RosterSeat> lobby() {
  return {{false, "Alpha"}, {false, ""}, {true, "ghost"}, {false, "Bravo"}, {false, "alfa"}};
}

std::string seat_text(int seat, char) { return "s" + std::to_string(seat); }

}  // namespace

TEST(plain_text_outside_fields_is_printed_as_written) {
  CHECK(one_line("score: [%f]") == std::string("score: [ff]"));
}

TEST(a_width_pads_on_the_left) { CHECK(one_line("%5h|") == std::string("   hh|")); }

TEST(a_minus_pads_on_the_right) { CHECK(one_line("%-5h|") == std::string("hh   |")); }

TEST(a_wider_value_is_not_cut) { CHECK(one_line("%1n") == std::string("nn")); }

TEST(widths_read_every_digit) { CHECK(one_line("%012a") == std::string("          aa")); }

TEST(an_unknown_letter_drops_its_field_and_goes_on) {
  CHECK(one_line("<%-7q>%l") == std::string("<>ll"));
}

TEST(a_field_cut_by_the_end_drops_the_rest) {
  CHECK(one_line("%n %-4") == std::string("nn "));
  CHECK(one_line("%w%") == std::string("ww"));
}

TEST(every_listed_letter_is_a_field) {
  CHECK(one_line("%n%h%a%f%l%w%W%v%P%p") == std::string("nnhhaaffllwwWWvvPPpp"));
}

TEST(the_heading_uses_the_columns_of_the_lines) {
  const auto pieces = gr::read_pattern("%-6n|%7h");
  const std::vector<gr::RosterSeat> seats{{false, "a"}};
  const auto lines = gr::roster_lines(pieces, true, gr::RosterMoment::in_play, seats, doubled);
  CHECK(lines.size() == size_t{2});
  CHECK(lines[0].heading);
  CHECK(!lines[1].heading);
  CHECK(lines[0].text == std::string("Nick  | Health"));
  CHECK(lines[1].text == std::string("nn    |     hh"));
}

TEST(heading_words_name_each_field) {
  CHECK(gr::heading_word('a') == std::string_view("Armor"));
  CHECK(gr::heading_word('w') == std::string_view("Cur.Weap."));
  CHECK(gr::heading_word('W') == std::string_view("Best Weap."));
  CHECK(gr::heading_word('l') == std::string_view("Location"));
  CHECK(gr::heading_word('p') == std::string_view("Powerup"));
  CHECK(gr::heading_word('z').empty());
}

TEST(only_named_playing_seats_get_lines_in_seat_order) {
  const auto pieces = gr::read_pattern("%n");
  const auto seats = lobby();
  const auto lines = gr::roster_lines(pieces, false, gr::RosterMoment::in_play, seats, seat_text);
  CHECK(lines.size() == size_t{3});
  CHECK(lines[0].text == std::string("s0"));
  CHECK(lines[1].text == std::string("s3"));
  CHECK(lines[2].text == std::string("s4"));
}

TEST(no_lines_from_one_players_recording) {
  const auto pieces = gr::read_pattern("%n");
  const auto seats = lobby();
  CHECK(gr::roster_lines(pieces, true, gr::RosterMoment::own_view, seats, seat_text).empty());
}

TEST(no_lines_at_the_intermission) {
  const auto pieces = gr::read_pattern("%n");
  const auto seats = lobby();
  CHECK(gr::roster_lines(pieces, true, gr::RosterMoment::intermission, seats, seat_text).empty());
}

TEST(plain_names_drop_the_high_bit_and_go_small) {
  const std::string shown{static_cast<char>('D' | 0x80), 'o', 'C'};
  CHECK(gr::plain_name(shown) == std::string("doc"));
}

TEST(plain_names_leave_out_whole_colour_marks_and_resets) {
  CHECK(gr::plain_name("&c0f0Ze&rro") == std::string("zero"));
}

TEST(a_colour_mark_cut_short_stays_in_the_name) {
  CHECK(gr::plain_name("ab&c0g") == std::string("ab&c0g"));
}

TEST(separators_become_underscores_and_ends_are_trimmed) {
  CHECK(gr::plain_name(" a b/c\\d\"e;f ") == std::string("a_b_c_d_e_f"));
}

TEST(a_name_of_only_separators_is_empty) { CHECK(gr::plain_name(" _/ ").empty()); }

TEST(nothing_is_watched_for_empty_text) {
  const auto seats = lobby();
  CHECK(!gr::seat_by_text("", seats).has_value());
}

TEST(the_earliest_match_in_a_name_wins) {
  const auto seats = lobby();
  CHECK(gr::seat_by_text("ra", seats) == std::optional<int>(3));
}

TEST(on_an_equal_start_the_lower_seat_wins) {
  const auto seats = lobby();
  CHECK(gr::seat_by_text("al", seats) == std::optional<int>(0));
}

TEST(watchers_are_never_picked) {
  const auto seats = lobby();
  CHECK(!gr::seat_by_text("gho", seats).has_value());
}

TEST(the_text_is_matched_as_written) {
  const auto seats = lobby();
  CHECK(!gr::seat_by_text("Al", seats).has_value());
}
