// WORDS FOR ONE PLAYER of a match: whom the crosshair was on a moment ago, or who hurt the player
// last (RtcwMatchScreen follows both). With nobody there they do nothing.
//
// - `tell_target <words>`, `tell_attacker <words>`: said at once, to that player alone.
// - `messagemode3`, `messagemode4`: the chat line opened to that player, the prompt naming them.
//
// ge:summary Words said to the player aimed at or to the last attacker, typed or in the chat line
// ge:keywords rtcw tell_target tell_attacker messagemode3 messagemode4 private-message whisper
// ge:keywords add_rtcw_talk_words
// ge:skill console shooter
// ge:test tests/rtcw_talk_words_test.cpp
#pragma once

namespace ge::console {
class Console;
class ConsoleView;
}  // namespace ge::console

namespace shooters_edge::client {

struct RtcwMatchScreen;

// Registers them on the game's layer. `match` and `view` outlive the console's words; `view` null:
// there is no chat line to open.
void add_rtcw_talk_words(ge::console::Console& c, const RtcwMatchScreen& match,
                         ge::console::ConsoleView* view);

}  // namespace shooters_edge::client
