// THE CLASSIC GAMES' COMPETITION RULESETS (docs/porting/settings.md § Rulesets): the books the
// engine's rulesets (console/ruleset.hpp) choose from, and how a player tells the others which one
// they keep.
//
// - ONE SHARED LIST (`kOurs` in the .cpp) names everything this engine adds that shows or does
//   more for a player than the original game did: the remix, players, items and shots in a
//   reflection or casting a shadow, a shot's light reaching further than the game's, the
//   teleporter windows, markers, the easy jump, and our deaths and gibs (bodies that fall limp and
//   tear): the dead die as the game made them. The modern picture itself is the player's to
//   choose, with the level's own reflections and shadows in it. Every
//   ruleset but `default` holds all of it. What the original game has itself is never on it.
// - `competition` IS IN EVERY GAME'S BOOK under that one name, after the idea of Quake's leagues:
// how
//   the game looks is the player's, what plays, times or counts for him is refused. It is the
//   shared list, no script that reads what the player holds, no command from a file, no sum and no
//   sound of his own in a match. In Quake it holds just what `smackdown` holds; elsewhere the aids
//   community clients added too (bright enemies, hit marks, a raised eye). A server asks for it
//   with `sv_ruleset competition`.
// - A GAME WITH NO BOOK OF ITS OWN HAS `competition_rulesets` (`default` and `competition`): its
//   module's row leaves `rulesets` unanswered.
// - QUAKEWORLD'S BOOK adds the five rulesets its leagues ask for by name: `smackdown` (duels and
//   team games), `smackdrive`, `qcon`, `thunderdome` and `mtfl` (team fortress). QUAKE II'S adds
//   `duel`. Each is the shared list and what those leagues forbid; what they allow stays allowed.
// - TELLING OTHERS: the ruleset rides in the user info (`*rsn` on QuakeWorld, which every server
//   keeps and shows in `user <name>` and its demos; `rsn` on Quake II), and the client answers a
//   chat line `f_ruleset` (said by anyone, or by `f_ruleset check`) with its server, its version
//   and its ruleset, at most once every 20 seconds (`FairReplies`). The answer's ending says
//   which aids are on and off: `+` then the letters on, `-` then the letters off, in the order
//   m (the game's models or sounds changed: classic enhance or the remix on), s (movement
//   scripts), f (one skin forced on every enemy), i (the side-step aid).
//
// ge:summary The classic games' competition rulesets, the ruleset in user info, f_ruleset replies
// ge:keywords ruleset rulesets smackdown smackdrive qcon thunderdome mtfl duel competition
// ge:keywords tournament official rsn f_ruleset fair-play fairness-reply q1_rulesets q2_rulesets
// ge:keywords fakeshaft_words f_fakeshaft cl_fakeshaft
// ge:keywords fair_query ruleset_reply fairreplies r_enhance cr_enabled cl_speedjump rjump
// ge:keywords r_teleports_view r_water_clear r_mirrors r_shadows_live unfair-advantage shared-list
// ge:keywords competition_rulesets league
// ge:skill classic console
// ge:test tests/classic_rulesets_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "console/ruleset.hpp"

namespace ge::classic {

// The book of every game that brings none of its own: `default` and `competition`.
std::span<const console::Ruleset> competition_rulesets();
// QuakeWorld's book (Quake played on its servers too), `default` first.
std::span<const console::Ruleset> qw_rulesets();
// Quake II's book, `default` first.
std::span<const console::Ruleset> q2_rulesets();
// `book` for a player who only watches a recording or TV: the same names and refused commands, no
// setting held (nobody gains by what he sees there). Kept for the program's life.
std::span<const ge::console::Ruleset> watching_rulesets(std::span<const ge::console::Ruleset> book);

// The user info key that carries the ruleset: "*rsn" on QuakeWorld, "rsn" on Quake II.
std::string_view ruleset_info_key(bool q2);

// Whether a chat line asks the fairness question `word` ("f_ruleset"): the text after a
// speaker's "name: " is the word alone, or the word and digits (a check's fresh number), then
// only spaces. The charset's coloured letters count as plain.
bool fair_query(std::string_view chat_line, std::string_view word);

// What the client knows to answer with.
struct FairFacts {
  std::string server;   // the server's address as joined ("host:port")
  std::string version;  // the client's name and version
  std::string ruleset;  // the ruleset in force
  bool modified = false, scripts = false, forced_skins = false, side_step = false;
};
// The answer said in chat: "<server> <version> <ruleset>+<on>-<off>".
std::string ruleset_reply(const FairFacts& f);
// The answer to `f_ruleset` typed alone: what it is for and how to read the answers.
std::string fair_help();
// The answer to `f_fakeshaft` and the line said when `cl_fakeshaft` changes in a match, from its
// value (0..1): "fakeshaft on" (1), "fakeshaft off" (0), else "fakeshaft 37.5%".
std::string fakeshaft_words(double value);

// At most one answer of each kind every kFairEveryS seconds; a question inside it is ignored.
inline constexpr double kFairEveryS = 20;
struct FairReplies {
  double ruleset_at_s = -1e9;
  // Whether an answer may be said now (and, if so, that it was).
  bool may_answer(double now_s);
};

}  // namespace ge::classic
