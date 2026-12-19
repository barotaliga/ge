// THE BOT LIBRARY'S BOT CHAT: what a bot says when something happens and what it answers when it
// is spoken to, read from the chat files as this generation's bots read them, and the lines a bot
// sees on its console.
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
// ge:summary The bot library's bot chat: synonyms, random lines, match templates, replies, consoles
// ge:keywords bot-chat chat-file synonyms random-strings match-templates reply-chat rchat
// ge:keywords initial-chat console-messages bot_initial_chat bot_reply_chat bot_find_match
// ge:skill gen3 bots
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
#include "gen3/script_reader.hpp"

namespace ge::gen3 {

inline constexpr size_t kChatSize = 256;      // a chat line's bytes, its end included
inline constexpr int32_t kChatVariables = 8;  // match variables 0 to 7
inline constexpr float kChatRecent = 20;      // seconds a said line rests

// Genders as the game hands them, and where a line goes.
inline constexpr int32_t kChatIt = 0, kChatFemale = 1, kChatMale = 2;
inline constexpr int32_t kSayAll = 0, kSayTeam = 1, kSayTell = 2;

struct ChatPiece {
  enum Kind : uint8_t { words, number, drawn };
  Kind kind = words;
  std::string text;  // the text, or a random line's name
  int32_t variable = 0;
};
using ChatLine = std::vector<ChatPiece>;

// Lines with the time each may be said again.
struct ChatLines {
  std::vector<ChatLine> lines;
  std::vector<float> rests_until;
};

// A match template's piece: a variable, or text with alternatives (an empty one: none needed).
struct ChatPattern {
  int32_t variable = -1;
  std::vector<std::string> words;
};

struct ChatTemplate {
  uint32_t context = 0;
  int32_t type = 0, subtype = 0;
  std::vector<ChatPattern> pieces;
};

// A line matched: its text, its type and the variables' places in it (-1: not set).
struct ChatMatch {
  std::string text;
  int32_t type = 0, subtype = 0;
  std::array<int32_t, kChatVariables> at{}, length{};
};

struct ChatKey {
  enum Kind : uint8_t { word, own_name, names, female, male, genderless, pattern };
  enum Need : uint8_t { one_of, present, absent };
  Kind kind = word;
  Need need = one_of;
  std::string text;  // a word, or the names joined by a backslash
  std::vector<ChatPattern> pieces;
};

struct ChatReply {
  std::vector<ChatKey> keys;  // the last written first
  float priority = 0;
  ChatLines say;  // the last written first
};

struct ChatSynonyms {
  uint32_t context = 0;
  std::vector<std::string> words;
  std::vector<float> weights;
  float total = 0;
};

struct ChatRandom {
  std::string name;
  std::vector<ChatLine> lines;
};

// A bot's own chat: lines by kind, the last written kind first.
struct BotChat {
  std::string file, name;
  std::vector<std::string> kinds;
  std::vector<ChatLines> lines;
};

struct ChatFiles {
  std::string synonyms = "syn.c", randoms = "rnd.c", matches = "match.c", replies = "rchat.c";
  bool no_replies = false;
};

struct BotChatBook {
  ScriptOpen open;
  bool read_again = false;
  std::vector<ChatSynonyms> synonyms;
  std::vector<ChatRandom> randoms;
  std::vector<ChatTemplate> templates;
  std::vector<ChatReply> replies;  // the last written first
  std::vector<std::shared_ptr<BotChat>> kept;
  int32_t most_console = 1024, console_held = 0;
  std::vector<std::string> notes;
};

struct BotConsoleLine {
  int32_t handle = 0;
  float time = 0;
  int32_t type = 0;
  std::string text;
};

struct BotChatState {
  int32_t gender = kChatIt, client = 0;
  std::string name;
  std::string said;  // the line made, waiting to go out
  int32_t last_handle = 0;
  std::deque<BotConsoleLine> console;
  std::shared_ptr<BotChat> chat;
};

// The book's shared files read through `book.open`; a file that can't be read leaves its part
// empty with a note. False when any could not be read.
bool bot_setup_chat(BotChatBook& book, const ChatFiles& files = {});
// The bot's own chat `name` from `file`, kept or read; false with a note when it can't be.
bool bot_load_chat(BotChatBook& book, BotChatState& bot, const std::string& file,
                   const std::string& name);
// Random names the lines of `chat` and of every reply use that no random list has.
std::vector<std::string> bot_missing_randoms(const BotChatBook& book, const BotChat* chat);

// Makes a line of `kind` for the bot to say, the variables filled from `vars`.
void bot_initial_chat(BotChatBook& book, BotChatState& bot, std::string_view kind, uint32_t context,
                      std::span<const std::string_view> vars, float now, ge::core::Rng& rng);
int32_t bot_initial_chat_count(const BotChatState& bot, std::string_view kind);
// Makes the bot's answer to `line`: false when no reply fits.
bool bot_reply_chat(BotChatBook& book, BotChatState& bot, std::string_view line, uint32_t context,
                    uint32_t var_context, std::span<const std::string_view> vars, float now,
                    ge::core::Rng& rng);
// The command that says the bot's line ("say ...", "say_team ...", "tell N ..."), the line cleared;
// "" when there is none.
std::string bot_enter_chat(BotChatState& bot, int32_t to_client, int32_t say_to);
// The bot's line without its tildes, cleared.
std::string bot_take_chat(BotChatState& bot);

// The first template in `context` that `line` fits: false when none does.
bool bot_find_match(const BotChatBook& book, std::string_view line, uint32_t context,
                    ChatMatch& out);
std::string bot_match_variable(const ChatMatch& m, int32_t n);
// Synonyms in `context` put back to the word they stand for.
void bot_replace_synonyms(const BotChatBook& book, std::string& text, uint32_t context);
// Runs of characters other than letters, digits and ()?:'/,.[]-_+= made one space, none at the
// ends.
void bot_unify_spaces(std::string& text);
// Where `part` starts in `text` (case ignored unless `exact`), -1 when it is not there.
int32_t bot_text_contains(std::string_view text, std::string_view part, bool exact);

void bot_queue_console(BotChatBook& book, BotChatState& bot, int32_t type, std::string_view text,
                       float now);
void bot_remove_console(BotChatBook& book, BotChatState& bot, int32_t handle);
// Every console line given back to the book.
void bot_clear_console(BotChatBook& book, BotChatState& bot);
// Every reply's lines may be said again.
void bot_reset_chat(BotChatBook& book);

}  // namespace ge::gen3
