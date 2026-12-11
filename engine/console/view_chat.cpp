// The drop-down console's chat, defined: a line said to all, the team or one player, the chat
// line opened and closed, its prompt and its keys.
//
// ge:summary The console's chat line: say and whisper, the chat prompt and its keys
// ge:keywords console chat say whisper team chat-prompt chat-key messagemode
// ge:skill console
// ge:test tests/console_view_test.cpp
#include "console/view.hpp"

#include "console/lex.hpp"
#include "console/words.hpp"

namespace ge::console {

void ConsoleView::say(ChatTo to, std::string_view nick, std::string_view text) {
  // `say "a b"` says a b: the quotes round the whole line are the command's, not the message's.
  if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
    text = text.substr(1, text.size() - 2);
  if (text.empty()) return;
  if (chat_) {
    chat_(to, nick, text);
    return;
  }
  const Cvar* name = c_.cvars().find("name");
  const std::string me = name != nullptr ? name->value : "player";
  switch (to) {
    case ChatTo::all:
      add(LineKind::chat, me + ": " + std::string(text));
      break;
    case ChatTo::team:
      add(LineKind::team, "(" + me + "): " + std::string(text));
      break;
    case ChatTo::nearby:
      add(LineKind::nearby, me + " (nearby): " + std::string(text));
      break;
    case ChatTo::one:
      add(LineKind::whisper, "[to " + std::string(nick) + "]: " + std::string(text));
      break;
  }
}

void ConsoleView::open_chat(ChatTo to) {
  chatting_ = true;
  chat_to_ = to;
  chat_input_.clear();
  chat_cursor_ = 0;
}

void ConsoleView::close_chat() {
  chatting_ = false;
  chat_input_.clear();
  chat_cursor_ = 0;
}

std::string_view ConsoleView::chat_prompt() const {
  switch (chat_to_) {
    case ChatTo::team:
      return "Team:";
    case ChatTo::nearby:
      return "Nearby:";
    case ChatTo::one:
      return "Whisper:";
    case ChatTo::all:
      break;
  }
  return "Say:";
}

void ConsoleView::chat_key(EditKey k) {
  switch (k) {
    case EditKey::enter: {
      const std::string line = chat_input_;
      const ChatTo to = chat_to_;
      close_chat();
      if (line.find_first_not_of(" \t") != std::string::npos) say(to, "", line);
      break;
    }
    case EditKey::escape:
      close_chat();
      break;
    case EditKey::backspace:
      if (chat_cursor_ > 0) chat_input_.erase(--chat_cursor_, 1);
      break;
    case EditKey::del:
      if (chat_cursor_ < chat_input_.size()) chat_input_.erase(chat_cursor_, 1);
      break;
    case EditKey::left:
      if (chat_cursor_ > 0) --chat_cursor_;
      break;
    case EditKey::right:
      if (chat_cursor_ < chat_input_.size()) ++chat_cursor_;
      break;
    case EditKey::home:
      chat_cursor_ = 0;
      break;
    case EditKey::end:
      chat_cursor_ = chat_input_.size();
      break;
    case EditKey::clear_line:
      chat_input_.clear();
      chat_cursor_ = 0;
      break;
    default:  // Tab, the arrows up and down, the pages: nothing on one line
      break;
  }
}

}  // namespace ge::console
