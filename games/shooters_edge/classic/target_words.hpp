// WORDS FOR THE PLAYER AIMED AT, and for whoever hurt you last, in every classic game: said at once
// (`tell_target <words>`, `tell_attacker <words>`) or written in a chat line that names him
// (`chat_target`, `chat_attacker`: a key each). With nobody aimed at, or nobody who has hurt you,
// nothing is said and no chat line opens.
//
// THE GAME hands in who they are (`TargetWords`): the aim is its own (the name its crosshair
// shows, or the thing nearest the view's line), and so is what it knows of a blow. How a line
// reaches him is the game's servers' affair:
//
// - **A private word** (`aloud` false): `tell <who> <words>`, `who` as the server reads it (a
//   client's number), and the chat line's prompt names him ("Tell Visor:").
// - **Aloud** (`aloud`): a server with no private word. Everyone reads the line, begun with his
//   name ("Visor: words"), and the chat line is the one to everyone with that begun for you, so
//   nobody takes it for a secret.
//
// `keys` gives the two chat lines the names configs of the third generation bind them by
// (`messagemode3`, the shell's own meaning set aside while the game is loaded, and
// `messagemode4`).
//
// ge:summary Words for the player aimed at or the last one who hurt you: said, or a chat line
// ge:keywords tell_target tell_attacker chat_target chat_attacker messagemode3 messagemode4 tell
// ge:keywords target attacker aimed-at crosshair-player last-attacker chat say private aloud
// ge:skill classic console
// ge:test tests/classic_target_words_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "console/console.hpp"
#include "console/view.hpp"

namespace ge::classic {

struct TargetWords {
  // The player aimed at now and the last one who hurt you, as `tell` or the line names them; "":
  // nobody. What these read outlives the console's commands.
  std::function<std::string()> aimed = {}, attacker = {};
  // `who`'s name for the prompt; unset: `who` itself.
  std::function<std::string(std::string_view who)> name = {};
  bool aloud = false;  // the servers have no private word
  bool keys = false;   // messagemode3 and messagemode4 too
};

// The commands on `con`, in the layer it registers in now; without a `view` the two that say it
// at once alone.
void add_target_words(ge::console::Console& con, const TargetWords& words,
                      ge::console::ConsoleView* view);

// `name` as a line may begin with it: plain letters, without the marks a line's quotes, the
// console and the chat's codes read.
std::string sayable_name(std::string_view name);

}  // namespace ge::classic
