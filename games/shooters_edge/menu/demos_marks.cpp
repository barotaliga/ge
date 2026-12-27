// DEMOS' marks (demos_page.hpp): the player's favourites, tags and notes on recordings and how far
// each was watched (the engine's replay/library_marks.hpp), changed from the list and shown on it;
// and the keys at the page's foot, which say what they do to the selected one.
//
// ge:summary DEMOS' favourites, tags, notes and going on where a demo was stopped; the foot's keys
// ge:keywords demos marks favourite tags note edit_marks resume watched started keys foot
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace gr = ge::replay;

namespace {

constexpr int64_t kStartedMs = 10000;  // less than this watched: not begun
constexpr double kBeforeS = 3;         // going on begins this much before the stop

}  // namespace

const gr::RecordingMark* DemosPage::mark(int i) const {
  const gr::RecordingFacts* f = row(i);
  return f != nullptr && marks_ != nullptr ? marks_->find(*f) : nullptr;
}

double DemosPage::stopped_at_s() const {
  const gr::RecordingMark* m = in_folders_ ? nullptr : mark(at_);
  if (m == nullptr || m->watched_ms < kStartedMs) return 0;
  return static_cast<double>(m->watched_ms) / 1000;
}

DemosAction DemosPage::go_on() {
  const double stopped = stopped_at_s();
  const DemosAction did = play();
  if (did == DemosAction::play && stopped > 0) start_.at_s = std::max(0.0, stopped - kBeforeS);
  return did;
}

void DemosPage::change_mark(const std::function<void(gr::RecordingMark&)>& how) {
  const gr::RecordingFacts* f = selection();
  if (f == nullptr || marks_ == nullptr) return;
  note_ = marks_->change(*f, how) ? std::string() : marks_->trouble();
}

void DemosPage::begin_marks_edit() {
  if (selection() == nullptr || marks_ == nullptr) return;
  edit_.clear();
  if (const gr::RecordingMark* m = mark(at_); m != nullptr) {
    for (const std::string& tag : m->tags) edit_ += "#" + tag + " ";
    edit_ += m->note;
  }
  editing_ = true;
  note_.clear();
}

DemosAction DemosPage::input_marks_edit(const ge::ui::MenuInput& in) {
  if (in.back) {
    editing_ = false;
    return DemosAction::none;
  }
  if (type_in(edit_, in, 200)) return DemosAction::none;
  if (!in.accept) return DemosAction::none;
  editing_ = false;
  // `#word` is a tag wherever it stands; the rest is the note.
  std::vector<std::string> tags;
  std::string note;
  std::istringstream words(edit_);
  for (std::string w; words >> w;) {
    if (w.size() > 1 && w[0] == '#') {
      tags.push_back(w.substr(1));
    } else {
      note += (note.empty() ? "" : " ") + w;
    }
  }
  change_mark([&](gr::RecordingMark& m) {
    m.tags.clear();
    gr::change_tags(m.tags, tags);
    m.note = note;
  });
  return DemosAction::none;
}

std::string DemosPage::mark_words() const {
  const gr::RecordingMark* m = in_folders_ ? nullptr : mark(at_);
  if (m == nullptr) return {};
  std::string out;
  const auto add = [&](const std::string& s) {
    if (!s.empty()) out += (out.empty() ? "" : "  ") + s;
  };
  if (m->finished) add("watched");
  if (stopped_at_s() > 0) add("stopped at " + length_words(m->watched_ms));
  for (const std::string& tag : m->tags) add("#" + tag);
  add(m->note);
  return out;
}

std::vector<std::string> DemosPage::keys(bool few) const {
  if (in_folders_) {
    const DemoFolder& at = folders_[static_cast<size_t>(folder_at_)];
    if (adding_) return {"enter adds it", "esc leaves it"};
    if (at.site) return {at.path.empty() ? "enter types an address" : "del removes", "esc back"};
    if (at.path.empty()) return {"enter adds a folder", "esc back"};
    if (at.own) return {"the game's own folder", "esc back"};
    return {"enter changes", "del removes", "esc back"};
  }
  if (columns_.up()) return {"left/right moves it", "enter hides or shows it", "esc done"};
  if (editing_) return {"#word is a tag, the rest a note", "enter keeps it", "esc leaves it"};
  if (panel_ == DemosPanel::moments) {
    const ge::shooter::MatchStory* s = story();
    std::vector<std::string> out = {"enter watches from there"};
    if (s != nullptr && !s->players.empty()) {
      out.emplace_back("left/right one player's");
      out.emplace_back("p players");
    }
    out.emplace_back("esc back");
    return out;
  }
  if (panel_ == DemosPanel::match) return {"enter plays it", "esc back"};
  if (panel_ == DemosPanel::share) return {"enter makes it", "esc back"};
  if (panel_ == DemosPanel::mine)
    return {"enter lists them", by_opponent_ ? "left/right by map" : "left/right by opponent",
            "esc back"};
  if (panel_ == DemosPanel::players)
    return {"enter watches through these eyes", "h highlights", "esc back"};
  if (at_ == kSearch) return {"enter to the list", "esc clears"};
  std::vector<std::string> out;
  if (selection_on_net()) {
    out.emplace_back("enter fetches and plays");
  } else if (stopped_at_s() > 0) {
    out.emplace_back("enter goes on");
    out.emplace_back("b from the start");
  } else {
    out.emplace_back("enter plays");
  }
  out.emplace_back("space scores");
  if (stories_) {
    out.emplace_back("h highlights");
    out.emplace_back("p players");
  }
  if (marks_ != nullptr) {
    out.emplace_back("l favourite");
    out.emplace_back("t tags");
  }
  if (group(at_, gr::GroupKind::series) != nullptr) {
    out.emplace_back("g series");
  } else if (group(at_, gr::GroupKind::copies) != nullptr) {
    out.emplace_back("g copies");
  }
  out.emplace_back("f search");
  if (!few) {
    if (mine_ != nullptr) out.emplace_back("m my matches");
    out.emplace_back("o order");
    out.emplace_back("c columns");
    out.emplace_back("v video");
    out.emplace_back("x share");
    if (video_saved()) out.emplace_back("e show video");
  }
  out.emplace_back("esc back");
  return out;
}

}  // namespace shooters_edge::menu
