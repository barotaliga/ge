// DEMOS' moments and players (demos_page.hpp): the list beside the recordings that H and P open,
// from what the window read off the selected one (demos_story.hpp); and its map behind the scores.
//
// ge:summary DEMOS' highlights and players beside the list, picked to watch from there
// ge:keywords demos panel moments highlights players eyes watch-from input_panel panel_rows
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <string>
#include <utility>

#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

const DemosStory* DemosPage::story() const {
  if (!stories_ || selection() == nullptr) return nullptr;
  return &stories_(selection()->path, selection_packed());
}

DemosAction DemosPage::open_panel(DemosPanel panel) {
  if (!stories_ || selection() == nullptr) return DemosAction::none;
  const bool was = in_panel();
  panel_ = panel;
  panel_at_ = panel_first_ = 0;
  panel_who_ = -1;
  note_.clear();
  return was ? DemosAction::none : DemosAction::into;
}

std::string DemosPage::panel_title() const {
  if (panel_ == DemosPanel::players) return "watch through";
  const DemosStory* s = story();
  if (s == nullptr || panel_who_ < 0 || panel_who_ >= static_cast<int>(s->players.size()))
    return "highlights";
  return "highlights of " + s->players[static_cast<size_t>(panel_who_)].name;
}

std::string DemosPage::panel_note() const {
  const DemosStory* s = story();
  if (s == nullptr || s->state == DemosStory::State::failed) return "This demo could not be read.";
  if (s->state == DemosStory::State::reading) return "Reading the demo ...";
  if (panel_ == DemosPanel::players) return s->players.empty() ? "One player's view." : "";
  return panel_rows_.empty() ? "No highlights in this one." : "";
}

const std::vector<DemosPanelRow>& DemosPage::panel_rows() {
  panel_rows_.clear();
  panel_from_.clear();
  const DemosStory* s = story();
  if (s == nullptr || s->state != DemosStory::State::ready) return panel_rows_;
  if (panel_ == DemosPanel::players) {
    for (const DemosEyes& p : s->players) {
      panel_rows_.push_back({std::to_string(p.score), p.name, p.team});
      panel_from_.push_back({0, p.slot});
    }
  } else {
    const bool one = panel_who_ >= 0 && panel_who_ < static_cast<int>(s->players.size());
    const int slot = one ? s->players[static_cast<size_t>(panel_who_)].slot : -1;
    // One player's recording shows his view alone, whoever's moment it is.
    const bool every = !s->players.empty();
    for (const DemosMoment& m : s->moments) {
      if (one && m.slot != slot) continue;
      panel_rows_.push_back({length_words(static_cast<int64_t>(m.at_s * 1000)), m.what, m.who});
      panel_from_.push_back({m.from_s, every ? m.slot : -1});
    }
  }
  panel_at_ = std::clamp(panel_at_, 0, std::max(0, static_cast<int>(panel_rows_.size()) - 1));
  return panel_rows_;
}

int DemosPage::panel_row(int fits) {
  fits = std::max(1, fits);
  const int n = static_cast<int>(panel_rows_.size());
  if (panel_at_ < panel_first_) panel_first_ = panel_at_;
  if (panel_at_ >= panel_first_ + fits) panel_first_ = panel_at_ - fits + 1;
  return panel_first_ = std::clamp(panel_first_, 0, std::max(0, n - fits));
}

DemosAction DemosPage::input_panel(const ge::ui::MenuInput& in) {
  const char own = panel_ == DemosPanel::moments ? 'h' : 'p';
  if (in.back || in.letter == own) {
    panel_ = DemosPanel::none;
    note_.clear();
    return DemosAction::out;
  }
  if (in.letter == 'h') return open_panel(DemosPanel::moments);
  if (in.letter == 'p') return open_panel(DemosPanel::players);
  if (in.left != in.right && panel_ == DemosPanel::moments) {
    const DemosStory* s = story();
    const int n = s != nullptr ? static_cast<int>(s->players.size()) : 0;
    if (n == 0) return DemosAction::none;
    panel_who_ += in.right ? 1 : -1;
    if (panel_who_ < -1) panel_who_ = n - 1;
    if (panel_who_ >= n) panel_who_ = -1;
    panel_at_ = panel_first_ = 0;
  }
  panel_rows();
  bool go = in.accept;
  if (in.click) {  // a first click picks a row, the second watches from it
    const auto at = std::ranges::find_if(
        cells_, [&](const ge::ui::Rect& r) { return r.contains(in.pointer_x, in.pointer_y); });
    if (at != cells_.end()) {
      const int pointed = panel_first_ + static_cast<int>(at - cells_.begin());
      go = go || pointed == panel_at_;
      panel_at_ = pointed;
    }
  }
  if (in.up || in.down) note_.clear();
  panel_at_ = std::clamp(panel_at_ + (in.down ? 1 : 0) - (in.up ? 1 : 0), 0,
                         std::max(0, static_cast<int>(panel_rows_.size()) - 1));
  if (!go || panel_rows_.empty()) return DemosAction::none;
  const DemosStart from = panel_from_[static_cast<size_t>(panel_at_)];
  const DemosAction did = play();
  if (did == DemosAction::play) start_ = from;
  return did;
}

void DemosPage::draw_map(ge::ui::DrawList& list, const ge::ui::Rect& box, float dark,
                         float radius) const {
  const ge::replay::RecordingFacts* f = selection();
  if (!pictures_ || f == nullptr || f->map.empty() || box.w <= 0 || box.h <= 0) return;
  const ge::ui::Image* image = pictures_(f->map);
  if (image == nullptr || image->empty()) return;
  const float iw = static_cast<float>(image->width), ih = static_cast<float>(image->height);
  const float scale = std::max(box.w / iw, box.h / ih);  // it covers the box, its middle kept
  const float w = box.w / scale, h = box.h / scale, light = 1 - dark;
  ge::ui::Box b;
  b.rect = box;
  b.radius = radius;
  b.fill = ge::ui::solid({light, light, light, 1});
  b.image = image;
  b.uv = {(iw - w) / 2, (ih - h) / 2, w, h};
  list.box(b);
}

}  // namespace shooters_edge::menu
