// A QUESTION THE WINDOW ASKS THE PLAYER, on the menu model, so every game's look draws it as it
// draws its other pages: a title, a few lines, and an answer a row. The window opens it
// (`GameMenu::ask`) and takes the answer once (`GameMenu::take_answer`): the row's id, or `back`
// when the player leaves the page (ESCAPE, the menu closed another way).
//
// A BOX (`Question::box`): the same question in the small box the game's quit question stands in,
// over what is on the screen (classic_view.hpp), as large as its lines need. Y and N answer it as
// its rows do (an answer `yes`, and leaving).
//
// ge:summary A question from the window as a menu page: lines, an answer a row, taken once
// ge:keywords question-box popup
// ge:keywords question-page ask confirm yes-no take_answer prompt move-data dialog
// ge:skill ui
// ge:test tests/shooters_edge_data_folders_test.cpp
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ui/menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kQuestionPage = "question";
inline constexpr std::string_view kQuestionBox = "questionbox";

struct Question {
  std::string title;
  std::vector<std::string> lines;
  std::vector<std::pair<std::string, std::string>>
      answers;       // id and words; the first has the focus
  std::string back;  // the id of leaving without one
  bool box = false;  // in the small box of the quit question, which shows no title
  // The answer the window follows with another question at once: the menu is left up for it.
  std::string more = {};
};

class QuestionPage {
 public:
  static bool owns(std::string_view page) { return page == kQuestionPage || page == kQuestionBox; }
  // The page put on `menu` and opened; `lower`: a game whose pages write in small letters.
  void ask(ge::ui::Menu& menu, Question q, bool lower);
  // True when the event answered and nothing follows: the menu is to close.
  bool event(const ge::ui::MenuEvent& e);
  // The lines of the question up told anew (a download's progress), as many as it was asked with.
  void tell(ge::ui::Menu& menu, std::vector<std::string> lines);
  // The menu went away: unanswered is `back`.
  void leave();
  bool asked() const { return asked_; }
  std::string take_answer() { return std::exchange(answer_, std::string()); }

 private:
  Question question_;
  std::string answer_;
  bool asked_ = false;
};

}  // namespace shooters_edge::menu
