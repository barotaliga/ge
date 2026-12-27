// A question the window asks the player (question_page.hpp).
//
// ge:summary The question's rows on the menu model and its answer
// ge:keywords question-page ask answer
// ge:skill ui
// ge:test tests/shooters_edge_data_folders_test.cpp
#include "shooters_edge/menu/question_page.hpp"

#include <cctype>

namespace shooters_edge::menu {

using ge::ui::ItemKind;

namespace {

std::string cased(std::string s, bool lower) {
  for (char& c : s)
    c = static_cast<char>(lower ? std::tolower(static_cast<unsigned char>(c))
                                : std::toupper(static_cast<unsigned char>(c)));
  return s;
}

}  // namespace

void QuestionPage::ask(ge::ui::Menu& menu, Question q, bool lower) {
  question_ = std::move(q);
  answer_.clear();
  ge::ui::Page* p = menu.page(kQuestionPage);
  if (p == nullptr) p = &menu.add_page(std::string(kQuestionPage), "");
  p->title = cased(question_.title, lower);
  p->items.clear();
  int n = 0;
  for (const std::string& line : question_.lines)  // a path keeps its letters
    p->items.push_back({.id = "line" + std::to_string(n++), .text = line, .kind = ItemKind::label});
  p->items.push_back({.id = "gap", .text = {}, .kind = ItemKind::label});
  for (const auto& [id, words] : question_.answers)
    p->items.push_back({.id = id, .text = cased(words, lower), .kind = ItemKind::action});
  p->focus = -1;
  menu.open(kQuestionPage);
  if (!question_.answers.empty()) menu.focus(question_.answers.front().first);
  asked_ = true;
}

bool QuestionPage::event(const ge::ui::MenuEvent& e) {
  if (!asked_ || (e.kind != ge::ui::EventKind::activated && e.kind != ge::ui::EventKind::closed))
    return false;
  answer_ = e.kind == ge::ui::EventKind::activated ? e.item : question_.back;
  asked_ = false;
  return true;
}

void QuestionPage::leave() {
  if (std::exchange(asked_, false)) answer_ = question_.back;
}

}  // namespace shooters_edge::menu
