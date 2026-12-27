// DEMOS' moments and players (demos_page.hpp): the list beside the recordings that H and P open,
// from what the window read off the selected one (shooter/match_story.hpp); and its map behind the
// scores.
//
// ge:summary DEMOS' highlights and players beside the list, picked to watch from there
// ge:keywords demos panel moments highlights players eyes watch-from input_panel panel_rows
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "shooter/match_timeline.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace gr = ge::replay;

const ge::shooter::MatchStory* DemosPage::story() const {
  if (!stories_ || selection() == nullptr) return nullptr;
  const std::string path = local_path();
  return path.empty() ? nullptr : &stories_(path, selection_packed());
}

// His own files; the game's where he has none.
const gr::RecordingRows* DemosPage::own_rows() const {
  return rows_ != nullptr && rows_->size() > 0 ? rows_.get() : packed_.get();
}

DemosAction DemosPage::open_panel(DemosPanel panel) {
  const bool of_story = panel == DemosPanel::moments || panel == DemosPanel::players;
  if (of_story && (!stories_ || selection() == nullptr)) return DemosAction::none;
  if ((of_story || panel == DemosPanel::share) && selection_on_net())
    return fetch(DemosAction::into, panel);
  if (panel == DemosPanel::share && selection() == nullptr) return DemosAction::none;
  if (panel == DemosPanel::match && group(at_, gr::GroupKind::series) == nullptr &&
      group(at_, gr::GroupKind::copies) == nullptr) {
    note_ = selection() != nullptr ? "This demo stands alone: no series, no other recording." : "";
    return DemosAction::none;
  }
  const gr::RecordingRows* own = own_rows();
  if (panel == DemosPanel::mine && (mine_ == nullptr || own == nullptr)) return DemosAction::none;
  const bool was = in_panel();
  panel_ = panel;
  panel_at_ = panel_first_ = 0;
  panel_who_ = -1;
  time_box_ = {};
  note_.clear();
  if (panel == DemosPanel::mine) {
    record_ = gr::my_record(*own, *mine_);
    note_ = "You go by " + my_names() + "; demo_my_names in the console adds other names.";
  }
  if (panel == DemosPanel::match) {  // on the match itself
    panel_rows();
    const Listed& l = listed_[static_cast<size_t>(at_)];
    const std::vector<int32_t>& copies = list_of(l).groups.copies_of;
    const auto at = std::ranges::find_if(panel_match_, [&](uint32_t row) {  // or a copy of it
      return row == l.row || (copies[l.row] >= 0 && copies[row] == copies[l.row]);
    });
    if (at != panel_match_.end()) panel_at_ = static_cast<int>(at - panel_match_.begin());
  }
  return was ? DemosAction::none : DemosAction::into;
}

std::string DemosPage::panel_title() const {
  if (panel_ == DemosPanel::players) return "watch through";
  if (panel_ == DemosPanel::mine) return by_opponent_ ? "you against" : "your matches";
  if (panel_ == DemosPanel::share) return "share";
  if (panel_ == DemosPanel::match) {
    const gr::RecordingGroup* g = group(at_, gr::GroupKind::series);
    return g == nullptr
               ? "one match, recorded by"
               : ge::classic::plain_text(g->sides[0]) + " " + std::to_string(g->won[0]) + "-" +
                     std::to_string(g->won[1]) + " " + ge::classic::plain_text(g->sides[1]);
  }
  const ge::shooter::MatchStory* s = story();
  if (s == nullptr || panel_who_ < 0 || panel_who_ >= static_cast<int>(s->players.size()))
    return "highlights";
  return "highlights of " + s->players[static_cast<size_t>(panel_who_)].name;
}

std::string DemosPage::panel_note() const {
  if (panel_ == DemosPanel::match || panel_ == DemosPanel::share) return {};
  if (panel_ == DemosPanel::mine)
    return record_.total.matches == 0 ? "No match of yours here." : "";
  const ge::shooter::MatchStory* s = story();
  if (s == nullptr || s->state == ge::shooter::MatchStory::State::failed)
    return "This demo could not be read.";
  if (s->state == ge::shooter::MatchStory::State::reading) return "Reading the demo ...";
  if (panel_ == DemosPanel::players) return s->players.empty() ? "One player's view." : "";
  return panel_rows_.empty() ? "No highlights in this one." : "";
}

const std::vector<DemosPanelRow>& DemosPage::panel_rows() {
  panel_rows_.clear();
  panel_from_.clear();
  if (panel_ == DemosPanel::match || panel_ == DemosPanel::mine || panel_ == DemosPanel::share) {
    if (panel_ == DemosPanel::match) match_rows();
    if (panel_ == DemosPanel::mine) mine_rows();
    if (panel_ == DemosPanel::share) share_rows();
    panel_at_ = std::clamp(panel_at_, 0, std::max(0, static_cast<int>(panel_rows_.size()) - 1));
    return panel_rows_;
  }
  const ge::shooter::MatchStory* s = story();
  if (s == nullptr || s->state != ge::shooter::MatchStory::State::ready) return panel_rows_;
  if (panel_ == DemosPanel::players) {
    for (const ge::shooter::StoryPlayer& p : s->players) {
      panel_rows_.push_back({std::to_string(p.score), p.name, p.team});
      panel_from_.push_back({0, p.slot});
    }
  } else {
    const bool one = panel_who_ >= 0 && panel_who_ < static_cast<int>(s->players.size());
    const int slot = one ? s->players[static_cast<size_t>(panel_who_)].slot : -1;
    // One player's recording shows his view alone, whoever's moment it is.
    const bool every = !s->players.empty();
    for (const ge::shooter::StoryMoment& m : s->moments) {
      if (one && m.slot != slot) continue;
      panel_rows_.push_back({length_words(static_cast<int64_t>(m.at_s * 1000)), m.what, m.who});
      panel_from_.push_back({m.from_s, every ? m.slot : -1});
    }
  }
  panel_at_ = std::clamp(panel_at_, 0, std::max(0, static_cast<int>(panel_rows_.size()) - 1));
  return panel_rows_;
}

const ge::shooter::MatchStory* DemosPage::timeline() const {
  const ge::shooter::MatchStory* s = panel_ == DemosPanel::moments ? story() : nullptr;
  return s != nullptr && s->state == ge::shooter::MatchStory::State::ready &&
                 ge::shooter::has_timeline(*s)
             ? s
             : nullptr;
}

void DemosPage::draw_match(ge::ui::DrawList& list, const ge::ui::Rect& box, float unit) {
  const ge::shooter::MatchStory* s = timeline();
  if (s == nullptr) return;
  const auto at = static_cast<size_t>(panel_at_);
  double lit = -1;
  if (at < panel_from_.size()) {  // the picked row's moment
    const auto m = std::ranges::find_if(s->moments, [&](const ge::shooter::StoryMoment& x) {
      return x.from_s == panel_from_[at].at_s &&
             length_words(static_cast<int64_t>(x.at_s * 1000)) == panel_rows_[at].at;
    });
    if (m != s->moments.end()) lit = m->at_s;
  }
  ge::shooter::draw_timeline(list, box, *s, lit, unit);
  time_box_ = box;
}

int DemosPage::panel_row(int fits) {
  fits = std::max(1, fits);
  const int n = static_cast<int>(panel_rows_.size());
  if (panel_at_ < panel_first_) panel_first_ = panel_at_;
  if (panel_at_ >= panel_first_ + fits) panel_first_ = panel_at_ - fits + 1;
  return panel_first_ = std::clamp(panel_first_, 0, std::max(0, n - fits));
}

DemosAction DemosPage::input_panel(const ge::ui::MenuInput& in) {
  constexpr std::string_view kKeys = " hpgmx";  // each panel's own, in their order
  const char own = kKeys[static_cast<size_t>(panel_)];
  if (in.back || in.letter == own) {
    panel_ = DemosPanel::none;
    note_.clear();
    return DemosAction::out;
  }
  if (in.letter == 'h') return open_panel(DemosPanel::moments);
  if (in.letter == 'p') return open_panel(DemosPanel::players);
  if (in.letter == 'g') return open_panel(DemosPanel::match);
  if (in.letter == 'm') return open_panel(DemosPanel::mine);
  if (in.letter == 'x') return open_panel(DemosPanel::share);
  if (in.left != in.right && panel_ == DemosPanel::mine) {
    by_opponent_ = !by_opponent_;
    panel_at_ = panel_first_ = 0;
  }
  if (in.left != in.right && panel_ == DemosPanel::moments) {
    const ge::shooter::MatchStory* s = story();
    const int n = s != nullptr ? static_cast<int>(s->players.size()) : 0;
    if (n == 0) return DemosAction::none;
    panel_who_ += in.right ? 1 : -1;
    if (panel_who_ < -1) panel_who_ = n - 1;
    if (panel_who_ >= n) panel_who_ = -1;
    panel_at_ = panel_first_ = 0;
  }
  panel_rows();
  if (const ge::shooter::MatchStory* s = timeline();
      s != nullptr && in.click && time_box_.contains(in.pointer_x, in.pointer_y)) {
    const double at = (in.pointer_x - time_box_.x) / time_box_.w * s->length_s;
    const int slot = panel_who_ >= 0 && panel_who_ < static_cast<int>(s->players.size())
                         ? s->players[static_cast<size_t>(panel_who_)].slot
                         : -1;
    const DemosAction did = play();
    if (did == DemosAction::play) start_ = {at, slot};
    return did;
  }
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
  if (panel_ == DemosPanel::match) return accept_match();
  if (panel_ == DemosPanel::mine) return accept_mine();
  if (panel_ == DemosPanel::share) return accept_share();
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
