// A WRITTEN GAME FOR SEVERAL PLAYERS on any server of a third-generation game: what each of our
// clients does and when, as text (gen3_script_player.hpp plays it). One line is
//
//   <seconds> <player> <word> [rest]        # and the rest of a line after `#` is a note
//
// Players are 1 to 64; lines may stand in any order and are played by their time, equal times in
// the order written. The words are `kPlayWords` below; none is a game's own, so one script plays on
// every game and on either server, the original's and ours.
//
// ge:summary The play script: timed lines of what each client does on a server, read and checked
// ge:keywords play-script script-player interop words read_play_script kplaywords timed-lines
// ge:skill net labs gen3
// ge:test tests/shooters_edge_gen3_script_player_test.cpp
#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::labs {

inline constexpr int kPlayersMost = 64;

struct PlayWord {
  std::string_view word;
  int numbers = 0;    // how many numbers must follow it
  bool text = false;  // something must follow it
  std::string_view rest, does;
};

inline constexpr PlayWord kPlayWords[] = {
    {"join", 0, false, "", "asks the server to let the player in"},
    {"setup", 0, true, "<key> <value>", "a setting of the player's own that servers read"},
    {"leave", 0, false, "", "says goodbye and goes"},
    {"vanish", 0, false, "", "the line is cut with nothing said"},
    {"server", 0, true, "<line>", "a command to the server, such as say or team"},
    {"go", 2, false, "<forward> <side>", "the movement keys, each -1 to 1, held until told else"},
    {"to", 2, false, "<x> <y> [near]", "walks to a place, until within `near` units (24)"},
    {"look", 2, false, "<pitch> <yaw>", "turns the view, in degrees"},
    {"turn", 1, false, "<degrees a second>", "keeps turning, 0 to stop"},
    {"at", 3, false, "<x> <y> <z>", "turns the view to a point"},
    {"face", 1, false, "<player>", "turns the view to where another player of the script stands"},
    {"fire", 0, false, "[seconds]", "the trigger held, a tenth of a second when not said"},
    {"jump", 0, false, "[seconds]", "the jump key, the same way"},
    {"duck", 0, false, "[seconds]", "the crouch key, the same way"},
    {"use", 0, false, "[seconds]", "the use key, the same way"},
    {"key", 1, false, "<number>", "the weapon asked for, by its number"},
    {"rcon", 0, true, "<password> <line>", "a line to the server's remote console"},
    {"fetch", 0, true, "<pack> [file]", "asks the server for a pack, kept as `file`"},
    {"record", 0, true, "<file>", "starts a recording of what the player is sent"},
    {"recorded", 0, false, "", "ends it and writes the file"},
    {"where", 0, false, "", "tells the player's place, view and state"},
    {"sight", 0, false, "", "tells which players the server lets this one see, and where"},
};

struct PlayLine {
  double at_s = 0;
  int player = 0;  // 1 and up
  std::string word, rest;
};

// The next word of `text`, taken off it.
inline std::string_view next_play_word(std::string_view& text) {
  const size_t from = std::min(text.find_first_not_of(" \t"), text.size());
  text.remove_prefix(from);
  const size_t to = std::min(text.find_first_of(" \t"), text.size());
  const std::string_view word = text.substr(0, to);
  text.remove_prefix(to);
  return word;
}

inline bool play_number(std::string_view word, double& out) {
  const auto read = std::from_chars(word.data(), word.data() + word.size(), out);
  return !word.empty() && read.ec == std::errc() && read.ptr == word.data() + word.size();
}

// The numbers `rest` begins with, at most `out.size()` of them; how many there were.
inline size_t play_numbers(std::string_view rest, std::span<double> out) {
  size_t count = 0;
  while (count < out.size() && play_number(next_play_word(rest), out[count])) count++;
  return count;
}

// `text` as lines in the order they are played. False with the line and what is wrong in `error`.
inline bool read_play_script(std::string_view text, std::vector<PlayLine>& out,
                             std::string& error) {
  out.clear();
  for (int number = 1; !text.empty(); number++) {
    const size_t stop = std::min(text.find('\n'), text.size());
    std::string_view line = text.substr(0, stop);
    text.remove_prefix(std::min(stop + 1, text.size()));
    if (const size_t note = line.find('#'); note != line.npos) line = line.substr(0, note);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r'))
      line.remove_suffix(1);
    if (line.find_first_not_of(" \t") == line.npos) continue;
    const auto wrong = [&error, number](std::string why) {
      error = "line " + std::to_string(number) + " of the script: " + std::move(why);
      return false;
    };
    PlayLine one;
    double player = 0;
    if (!play_number(next_play_word(line), one.at_s) || one.at_s < 0)
      return wrong("it begins with the time in seconds");
    if (!play_number(next_play_word(line), player) || player < 1 || player > kPlayersMost ||
        player != double(int(player)))
      return wrong("after the time comes the player, 1 to " + std::to_string(kPlayersMost));
    one.player = int(player);
    one.word = next_play_word(line);
    line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
    one.rest = line;
    const auto* const known =
        std::find_if(std::begin(kPlayWords), std::end(kPlayWords),
                     [&one](const PlayWord& w) { return w.word == one.word; });
    if (known == std::end(kPlayWords)) {
      std::string all;
      for (const PlayWord& w : kPlayWords) all += (all.empty() ? "" : ", ") + std::string(w.word);
      return wrong("'" + one.word + "' is not a word it knows; they are " + all);
    }
    double read[3] = {};
    if (play_numbers(one.rest, {read, size_t(known->numbers)}) != size_t(known->numbers) ||
        (known->text && one.rest.empty()))
      return wrong("'" + one.word + "' is followed by " + std::string(known->rest));
    out.push_back(std::move(one));
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const PlayLine& a, const PlayLine& b) { return a.at_s < b.at_s; });
  if (out.empty()) error = "the script has no line; one is `<seconds> <player> <word> [rest]`";
  return !out.empty();
}

}  // namespace shooters_edge::labs
