// The replays page (replays_page.hpp).
//
// ge:summary The replays page defined: rows from the index, newest first, picked, refreshed
// ge:keywords replays-page replay-browser replay_row
// ge:skill ui replay
// ge:test tests/menupages_replays_page_test.cpp
#include "menupages/replays_page.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ge::menupages {

using ge::ui::ItemKind;

namespace {

constexpr std::string_view kRow = "replay:";

std::string base_name(const std::string& path) {
  const size_t slash = path.find_last_of("/\\");
  std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  if (name.ends_with(ge::replay::kReplayExtension))
    name.resize(name.size() - ge::replay::kReplayExtension.size());
  return name;
}

std::string minutes(double seconds) {
  const long s = seconds > 0 ? std::lround(seconds) : 0;
  const long sec = s % 60;
  return std::to_string(s / 60) + (sec < 10 ? ":0" : ":") + std::to_string(sec);
}

}  // namespace

std::string replay_row(const ge::replay::IndexEntry& e) {
  std::string out = e.recorded.empty() ? base_name(e.path) : e.recorded;
  out += "  " + minutes(e.seconds);
  if (e.marks > 0) out += "  " + std::to_string(e.marks) + (e.marks == 1 ? " mark" : " marks");
  return out;
}

void ReplaysPage::fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
                       const std::string& dir) {
  dir_ = dir;
  std::vector<std::string> problems;
  std::vector<ge::replay::IndexEntry> rows = ge::replay::scan_replays(dir, &problems);
  fill(menu, id, title, std::move(rows), problems);
}

void ReplaysPage::fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
                       std::vector<ge::replay::IndexEntry> entries,
                       const std::vector<std::string>& problems) {
  page_ = std::string(id);
  title_ = std::string(title);
  entries_ = std::move(entries);
  std::sort(entries_.begin(), entries_.end(), [](const auto& a, const auto& b) {
    return a.recorded != b.recorded ? a.recorded > b.recorded : a.path > b.path;
  });
  ge::ui::Page* p = menu.page(id);
  if (p == nullptr) p = &menu.add_page(page_, title_);
  const int focus = p->focus;
  p->items.clear();
  for (size_t i = 0; i < entries_.size(); i++) {
    const ge::replay::IndexEntry& e = entries_[i];
    ge::ui::Item it{.id = std::string(kRow) + std::to_string(i),
                    .text = replay_row(e),
                    .kind = ItemKind::action};
    it.hint = e.game + ", seed " + std::to_string(static_cast<long long>(e.seed));
    if (!e.kinds.empty()) {
      it.hint += ", marked:";
      for (const std::string& k : e.kinds) it.hint += " " + k;
    }
    p->items.push_back(std::move(it));
  }
  for (size_t i = 0; i < problems.size(); i++)
    p->items.push_back(
        {.id = "problem:" + std::to_string(i), .text = problems[i], .kind = ItemKind::label});
  if (entries_.empty() && problems.empty())
    p->items.push_back({.id = "none", .text = "No replays yet", .kind = ItemKind::label});
  p->items.push_back({.id = "back", .text = "BACK", .kind = ItemKind::back});
  p->focus = focus < static_cast<int>(p->items.size()) ? focus : -1;
}

bool ReplaysPage::event(const ge::ui::MenuEvent& e) {
  if (e.page != page_ || e.kind != ge::ui::EventKind::activated || !e.item.starts_with(kRow))
    return false;
  const size_t n = static_cast<size_t>(std::stoul(e.item.substr(kRow.size())));
  if (n >= entries_.size()) return false;
  picked_ = entries_[n].path;
  return true;
}

bool ReplaysPage::refresh(ge::ui::Menu& menu) {
  if (menu.top().id != page_ || dir_.empty()) return false;
  fill(menu, page_, title_, dir_);
  return true;
}

}  // namespace ge::menupages
