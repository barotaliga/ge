// THE GAME CLI'S SERVER FINDER: each game's own JOIN A GAME page (serverlist/server_browser.hpp)
// run without a window, so what a player's agent finds, hides, sorts and is told before a join is
// what the player sees in the game: the same sources, search words, filters, favourites, friends
// and kept servers.
//
// ONE PAGE A GAME. A CLI that serves several games looks for all of them at once
// (`open_searches`); each keeps its own settings, filters and servers folder file. The player's
// settings say where to look and who the friends are; what his page hides is left out unless
// `--my-filters` asks for it, or an agent would miss servers without knowing why.
//
// A SERVER'S NAME, MAP AND PLAYERS ARE STRANGERS' WORDS: printed as plain short text
// (`plain_word`), never as anything to act on.
//
// ge:summary The game CLI's server finder: every game's server browser page run without a window
// ge:keywords gamecli server-finder open_searches game-search servers-find servers-join
// ge:keywords every-game my-filters plain_word match-making
// ge:skill agent-interface net
// ge:test tests/gamecli_servers_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "cli/game/player_config.hpp"
#include "serverlist/server_browser.hpp"

namespace ge::gamecli {

struct GameSearch {
  explicit GameSearch(const Ctx& c) : ctx(c) {}
  Ctx ctx;            // the caller's, with this game named
  std::string word;   // what `--game=` calls it ("": the CLI's one game)
  std::string title;  // for people
  // Why it can't be played here ("": it can): its files are missing. It is looked for all the same
  // when it was named.
  std::string unplayable;
  Player player;
  std::unique_ptr<serverlist::ServerBrowser> page;
  std::vector<std::string> unresolved;  // names given by a flag that no address was found for
};

// Which games: the one `--game` or the game's own flag names, every one the player has for
// `--game=all`, and with neither the CLI's own game or, `every`, all he has.
struct SearchAsk {
  bool every = false;
  bool my_filters = false;
  std::vector<std::string> servers;  // asked every time, `host[:port]`
  bool only_these = false;           // and nothing else
};
// The pages opened, asked and not yet stepped; empty with the refusal made and its exit code.
std::vector<GameSearch> open_searches(Ctx& ctx, const SearchAsk& ask, int& exit);
// Stepped on the wall clock until all have `settled`, or `seconds` passed (false).
bool run_searches(std::vector<GameSearch>& all, double seconds);

// One server asked in every game's language until the one it speaks has its whole answer.
struct Heard {
  std::vector<GameSearch> all;   // the pages asked; empty with the refusal made
  GameSearch* search = nullptr;  // the one it answered, null when none within `seconds`
  int entry = -1;
};
Heard hear_server(Ctx& ctx, const std::string& address, double seconds, int& exit);

// Each game once, by its first word, and the words that fit `--game`.
std::vector<GameWord> games_served(const Spec& spec);
std::string game_words_text(const Spec& spec);

// `text` as plain letters in at most `most` of them, for an answer.
std::string plain_word(const serverlist::ServerBrowser& page, std::string_view text,
                       size_t most = 64);
// One server found: its JSON object and its lines. `number` counts from 1.
std::string found_json(const GameSearch& s, int entry);
std::string found_text(const GameSearch& s, int entry, int number);
// The command that joins it (without the CLI's name).
std::string join_command(const GameSearch& s, int entry);

double seconds_flag(const Ctx& ctx, std::string_view name, double fallback);

}  // namespace ge::gamecli
