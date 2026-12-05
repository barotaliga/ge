// QUAKE III ARENA'S BOT CHAT: what a bot says when something happens and what it answers when it
// is spoken to, read from the chat files as the original bots read them, and the lines a bot sees
// on its console.
//
// - **The book** (one for every bot): the synonyms (`syn.c`: under context numbers, lists of
//   words that mean one thing, each with a weight; the first is the word they all stand for), the
//   random lines (`rnd.c`: a name and its lines), the match templates (`match.c`: under a context
//   number, pieces of text and numbered variables that a console line is matched against, each
//   with a type and a subtype) and the replies (`rchat.c`: keys, a priority and the lines to say).
//   A line to say is pieces: text, a variable by number, a random line by name.
// - **A bot's own chat** (`bots/<name>_t.c`): `chat "name" { type "kind" { lines } }`; a file read
//   for one name is kept and handed to every bot that asks for the same file and name (at most 64),
//   unless the setting to read characters again is on. Kept chats share when each line was said.
// - **Saying**: a line of a kind is drawn from those not said in the last 20 seconds (the oldest
//   when all were); its variables are filled (synonyms in their context put back to the word they
//   stand for), its random names drawn (ten deep at most), and in the message's context every
//   synonym list's words are swapped for one of them drawn by weight. A tilde is left out when
//   the line goes out.
// - **Answering**: every reply whose `&` keys are all there, whose `!` keys are all absent and of
//   whose other keys one is there (a word in the line, the bot's name in the line, one of a list
//   of names, the bot's gender, a match template) is a candidate; the one of highest priority
//   (the last written of equals) answers with one of its lines.
// - **The console**: lines the bot sees, with a handle (1 to 8192, then 1 again), a time and a
//   type; at most 1024 lines held for all bots together.
//
// ge:summary Quake III Arena's bot chat: synonyms, random lines, match templates, replies, consoles
// ge:keywords q3 bot-chat chat-file synonyms random-strings match-templates reply-chat rchat
// ge:keywords initial-chat console-messages q3_bot_initial_chat q3_bot_reply_chat q3_bot_find_match
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace shooters_edge::server {

inline constexpr size_t kQ3ChatSize = 256;      // a chat line's bytes, its end included
inline constexpr int32_t kQ3ChatVariables = 8;  // match variables 0 to 7
inline constexpr float kQ3ChatRecent = 20;      // seconds a said line rests

// Genders as the game hands them, and where a line goes.
inline constexpr int32_t kQ3ChatIt = 0, kQ3ChatFemale = 1, kQ3ChatMale = 2;
inline constexpr int32_t kQ3SayAll = 0, kQ3SayTeam = 1, kQ3SayTell = 2;

struct Q3ChatPiece {
  enum Kind : uint8_t { words, number, drawn };
  Kind kind = words;
  std::string text;  // the text, or a random line's name
  int32_t variable = 0;
};
using Q3ChatLine = std::vector<Q3ChatPiece>;

// Lines with the time each may be said again.
struct Q3ChatLines {
  std::vector<Q3ChatLine> lines;
  std::vector<float> rests_until;
};

// A match template's piece: a variable, or text with alternatives (an empty one: none needed).
struct Q3ChatPattern {
  int32_t variable = -1;
  std::vector<std::string> words;
};

struct Q3ChatTemplate {
  uint32_t context = 0;
  int32_t type = 0, subtype = 0;
  std::vector<Q3ChatPattern> pieces;
};

// A line matched: its text, its type and the variables' places in it (-1: not set).
struct Q3ChatMatch {
  std::string text;
  int32_t type = 0, subtype = 0;
  std::array<int32_t, kQ3ChatVariables> at{}, length{};
};

struct Q3ChatKey {
  enum Kind : uint8_t { word, own_name, names, female, male, genderless, pattern };
  enum Need : uint8_t { one_of, present, absent };
  Kind kind = word;
  Need need = one_of;
  std::string text;  // a word, or the names joined by a backslash
  std::vector<Q3ChatPattern> pieces;
};

struct Q3ChatReply {
  std::vector<Q3ChatKey> keys;  // the last written first
  float priority = 0;
  Q3ChatLines say;  // the last written first
};

struct Q3ChatSynonyms {
  uint32_t context = 0;
  std::vector<std::string> words;
  std::vector<float> weights;
  float total = 0;
};

struct Q3ChatRandom {
  std::string name;
  std::vector<Q3ChatLine> lines;
};

// A bot's own chat: lines by kind, the last written kind first.
struct Q3BotChat {
  std::string file, name;
  std::vector<std::string> kinds;
  std::vector<Q3ChatLines> lines;
};

struct Q3ChatFiles {
  std::string synonyms = "syn.c", randoms = "rnd.c", matches = "match.c", replies = "rchat.c";
  bool no_replies = false;
};

struct Q3BotChatBook {
  Q3ScriptOpen open;
  bool read_again = false;
  std::vector<Q3ChatSynonyms> synonyms;
  std::vector<Q3ChatRandom> randoms;
  std::vector<Q3ChatTemplate> templates;
  std::vector<Q3ChatReply> replies;  // the last written first
  std::vector<std::shared_ptr<Q3BotChat>> kept;
  int32_t most_console = 1024, console_held = 0;
  std::vector<std::string> notes;
};

struct Q3ConsoleLine {
  int32_t handle = 0;
  float time = 0;
  int32_t type = 0;
  std::string text;
};

struct Q3BotChatState {
  int32_t gender = kQ3ChatIt, client = 0;
  std::string name;
  std::string said;  // the line made, waiting to go out
  int32_t last_handle = 0;
  std::deque<Q3ConsoleLine> console;
  std::shared_ptr<Q3BotChat> chat;
};

// The book's shared files read through `book.open`; a file that can't be read leaves its part
// empty with a note. False when any could not be read.
bool q3_bot_setup_chat(Q3BotChatBook& book, const Q3ChatFiles& files = {});
// The bot's own chat `name` from `file`, kept or read; false with a note when it can't be.
bool q3_bot_load_chat(Q3BotChatBook& book, Q3BotChatState& bot, const std::string& file,
                      const std::string& name);
// Random names the lines of `chat` and of every reply use that no random list has.
std::vector<std::string> q3_bot_missing_randoms(const Q3BotChatBook& book, const Q3BotChat* chat);

// Makes a line of `kind` for the bot to say, the variables filled from `vars`.
void q3_bot_initial_chat(Q3BotChatBook& book, Q3BotChatState& bot, std::string_view kind,
                         uint32_t context, std::span<const std::string_view> vars, float now,
                         ge::core::Rng& rng);
int32_t q3_bot_initial_chat_count(const Q3BotChatState& bot, std::string_view kind);
// Makes the bot's answer to `line`: false when no reply fits.
bool q3_bot_reply_chat(Q3BotChatBook& book, Q3BotChatState& bot, std::string_view line,
                       uint32_t context, uint32_t var_context,
                       std::span<const std::string_view> vars, float now, ge::core::Rng& rng);
// The command that says the bot's line ("say ...", "say_team ...", "tell N ..."), the line cleared;
// "" when there is none.
std::string q3_bot_enter_chat(Q3BotChatState& bot, int32_t to_client, int32_t say_to);
// The bot's line without its tildes, cleared.
std::string q3_bot_take_chat(Q3BotChatState& bot);

// The first template in `context` that `line` fits: false when none does.
bool q3_bot_find_match(const Q3BotChatBook& book, std::string_view line, uint32_t context,
                       Q3ChatMatch& out);
std::string q3_bot_match_variable(const Q3ChatMatch& m, int32_t n);
// Synonyms in `context` put back to the word they stand for.
void q3_bot_replace_synonyms(const Q3BotChatBook& book, std::string& text, uint32_t context);
// Runs of characters other than letters, digits and ()?:'/,.[]-_+= made one space, none at the
// ends.
void q3_bot_unify_spaces(std::string& text);
// Where `part` starts in `text` (case ignored unless `exact`), -1 when it is not there.
int32_t q3_bot_text_contains(std::string_view text, std::string_view part, bool exact);

void q3_bot_queue_console(Q3BotChatBook& book, Q3BotChatState& bot, int32_t type,
                          std::string_view text, float now);
void q3_bot_remove_console(Q3BotChatBook& book, Q3BotChatState& bot, int32_t handle);
// Every console line given back to the book.
void q3_bot_clear_console(Q3BotChatBook& book, Q3BotChatState& bot);
// Every reply's lines may be said again.
void q3_bot_reset_chat(Q3BotChatBook& book);

}  // namespace shooters_edge::server
