// CHAT IGNORE ON A CLASSIC SERVER JOINED: the engine's ignore lists (console/chat_ignore.hpp) fed
// the classic games' printed lines
// (porting/shooters-edge/chat-ignore.md holds the facts).
//
// - The players: each place's name, team and spectator flag from the server's user info, the
//   local player's place, `teamplay` and the match running (the server's `status` not `standby`).
// - A chat line (print level 3) by its start: `name: ` chat to everyone (a spectator's when the
//   speaker watches), `(name): ` team chat (when the speaker is you or, in a team game, on your
//   team), `[SPEC] name: ` spectators' own chat (while you watch), `#<digits>:` a TV viewer's. The
//   longest name that fits wins, so a name that begins another is not confused with it.
// - A team line with a tag (`filter`, console/chat_ignore.hpp): hidden, or shown without its tag.
// - A server line (print level 2): always kept.
// - Then the regex triggers (`re_trigger`), on the lines kept and the centre message; then each
//   line's extras (chat_lines.hpp: its sound, `msg_filter`, the time and the mark), and each kept
//   line that is not chat, and the centre message, through Quake II's message triggers
//   (`trigger`, chat_lines.hpp).
// - A new level clears the players' flags and the flood's memory.
//
// ge:summary The classic games' chat lines read for the engine's ignore lists on a server joined
// ge:keywords chat-ignore classic-chat ignore drop_ignored chat_line_of ignore_qtv
// ge:keywords game_lines listen-lines
// ge:skill net shooter
// ge:test tests/shooters_edge_chat_ignore_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "console/chat_ignore.hpp"
#include "console/console.hpp"
#include "console/re_triggers.hpp"
#include "shooters_edge/client/chat/chat_lines.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct QwIgnore {
  ge::console::ChatIgnore lists;
  int levels = -1;  // the level the lists are for
  // The player's regex triggers on the lines kept (console/re_triggers.hpp), and the console
  // their aliases run in.
  ge::console::ReTriggers triggers;
  ge::console::Console* con = nullptr;
  // The players of the window's own match, `me` -1 while none is played (voices_heard.hpp's
  // `listen_roster`): then the lists and the commands are about them. Null: a server joined only.
  std::function<ge::console::ChatRoster()> here;
  ChatExtras chat;  // each kept line's sound, filter, stamp and mark (chat_lines.hpp)
};

// The engine's ignore commands and settings over `g`, the players read from `s` (both must
// outlive `con`), each in its layer.
void add_qw_ignore(ge::console::Console& con, QwIgnore& g, const DemoState& s);
// The players as the engine's lists read them.
ge::console::ChatRoster roster_of(const DemoState& s);
// A printed line read as a chat line (kind none: not a player's chat).
ge::console::ChatLine chat_line_of(const DemoState& s, const DemoPrint& p);
// `prints` without the lines the lists and the team tags drop, at `now_s` (wall
// clock); then each line kept, and the centre message `centre` (when given), through the regex
// triggers (by print level: 0 low, 1 medium, 2 high, 3 chat), a `remove` taking it away.
// Each line kept then has its extras (chat_lines.hpp): its sound into `s.started`, `msg_filter`,
// the stamp and the mark (at `clock`, the local time).
void drop_ignored(QwIgnore& g, DemoState& s, std::vector<DemoPrint>& prints, double now_s,
                  std::string* centre = nullptr, const ChatClock& clock = chat_clock_now());

// A third-generation server's chat (its lines carry colour marks): the lists alone put to
// `s.prints`, its own client printing and sounding what is left.
void drop_ignored_chat(QwIgnore& g, DemoState& s);

// A line the window's own game printed at `level` (0 low .. 3 chat), at `now_s`: through the
// regex triggers (false: one took it away, so it is not shown), then the message triggers of its
// level (`msg_trigger`) and Quake II's (a chat line not).
bool game_line(QwIgnore& g, std::string_view text, int level, double now_s);
// `lines` from `from` on through `game_line`, each kept one `show`n; their levels by index in
// `levels` (2, high, past its end). Pieces of one level are joined up to each newline (a program
// prints a name, then the rest), so a shown line is whole. Answers where the next look starts
// (`lines.size()`).
size_t game_lines(QwIgnore& g, const std::vector<std::string>& lines,
                  const std::vector<int>& levels, size_t from, double now_s,
                  const std::function<void(const std::string&)>& show);
// `game_lines` with the pieces of one line joined: a line may come in several prints (a backpack's
// "You get ", "25 shells", ", ", "5 rockets", the newline), so each whole line is `show`n once its
// newline comes, and what is left without one at the end is shown as it stands.
size_t game_lines_joined(QwIgnore& g, const std::vector<std::string>& lines,
                         const std::vector<int>& levels, size_t from, double now_s,
                         const std::function<void(const std::string&)>& show);

}  // namespace shooters_edge::client
