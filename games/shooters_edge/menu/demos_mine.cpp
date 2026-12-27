// DEMOS' groups and the player's own record (demos_page.hpp): the matches of a series and the
// recordings of one match (G), and what the player won and lost by map and by opponent (M).
//
// ge:summary DEMOS' series and copies of a match, and the player's matches won and lost
// ge:keywords demos series copies duplicates my-matches record won lost by-map by-opponent
// ge:keywords demo_my_names match_rows mine_rows series_goes_on
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <string>
#include <utility>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace gr = ge::replay;
using ge::classic::plain_text;

const gr::RecordingGroup* DemosPage::group(int i, gr::GroupKind kind) const {
  if (i < 0 || i >= static_cast<int>(listed_.size())) return nullptr;
  const Listed& l = listed_[static_cast<size_t>(i)];
  const gr::RecordingGroups& g = list_of(l).groups;
  const int32_t at = kind == gr::GroupKind::series ? g.series_of[l.row] : g.copies_of[l.row];
  return at >= 0 ? &g.all[static_cast<size_t>(at)] : nullptr;
}

bool DemosPage::series_goes_on(int i) const {
  const gr::RecordingGroup* g = group(i, gr::GroupKind::series);
  return g != nullptr && g == group(i + 1, gr::GroupKind::series);
}

std::string DemosPage::belongs_words() const {
  if (in_folders_ || at_ < 0 || selection() == nullptr) return {};
  const Listed& l = listed_[static_cast<size_t>(at_)];
  std::string out;
  const auto add = [&](const std::string& s) { out += (out.empty() ? "" : "  ") + s; };
  if (mine_ != nullptr) {
    const gr::MatchResult r = mine_->result(*list_of(l).list[l.row]);
    if (r == gr::MatchResult::won) add("you won");
    if (r == gr::MatchResult::lost) add("you lost");
    if (r == gr::MatchResult::drew) add("you drew");
  }
  if (const gr::RecordingGroup* g = group(at_, gr::GroupKind::series); g != nullptr)
    add("series of " + std::to_string(g->rows.size()));
  if (const gr::RecordingGroup* g = group(at_, gr::GroupKind::copies); g != nullptr)
    add("recorded " + std::to_string(g->rows.size()) + " times");
  return out;
}

std::string DemosPage::my_names() const {
  std::string out;
  if (mine_ != nullptr)
    for (const std::string& n : mine_->names()) out += (out.empty() ? "" : ", ") + n;
  return out;
}

void DemosPage::match_rows() {
  panel_match_.clear();
  const gr::RecordingGroup* series = group(at_, gr::GroupKind::series);
  const gr::RecordingGroup* copies = group(at_, gr::GroupKind::copies);
  if (selection() == nullptr) return;
  const gr::RecordingRows& all = list_of(listed_[static_cast<size_t>(at_)]);
  if (series != nullptr)
    for (size_t i = 0; i < series->rows.size(); i++) {
      const gr::RecordingFacts& f = all[series->rows[i]];
      const EndedWords ended = ended_words(f);  // "SR vs TST", the winner first
      panel_rows_.push_back({std::to_string(i + 1), plain_text(f.map) + "  " + ended.score,
                             ended.who.substr(0, ended.who.find(" vs "))});
      panel_match_.push_back(series->rows[i]);
    }
  if (copies != nullptr)
    for (const uint32_t row : copies->rows) {
      const gr::RecordingFacts& f = all[row];
      panel_rows_.push_back(
          {series != nullptr ? "also" : "",
           f.recorder.empty() ? "everyone's view" : plain_text(f.recorder) + "'s view", f.name});
      panel_match_.push_back(row);
    }
}

DemosAction DemosPage::accept_match() {
  if (selection() == nullptr) return DemosAction::none;
  const Listed& l = listed_[static_cast<size_t>(at_)];
  const gr::RecordingFacts& f = list_of(l)[panel_match_[static_cast<size_t>(panel_at_)]];
  if (l.from != From::net) return play(f, l.from);
  panel_ = DemosPanel::none;  // a site's: fetched from its own row
  for (size_t i = 0; i < listed_.size(); i++)
    if (listed_[i].facts == &f) at_ = static_cast<int>(i);
  return play();
}

void DemosPage::mine_rows() {
  panel_go_.clear();
  if (record_.total.matches == 0) return;
  const auto add = [&](const gr::RecordLine& r, const std::string& name, std::string find) {
    std::string ended = std::to_string(r.won) + "-" + std::to_string(r.lost);
    if (r.drawn > 0) ended += "-" + std::to_string(r.drawn);
    panel_rows_.push_back({std::to_string(r.matches), name, std::move(ended)});
    panel_go_.push_back(std::move(find));
  };
  add(record_.total, "all, won-lost", "is:mine");
  for (const gr::RecordLine& r : by_opponent_ ? record_.opponents : record_.maps)
    add(r, plain_text(r.name),
        by_opponent_ ? "is:mine " + against_words(plain_text(r.name)) : "is:mine map:" + r.name);
}

// The search for the matches against one: a team by its name; a player in his duels alone, so
// that a team game he was in is not counted as one against him.
std::string DemosPage::against_words(const std::string& name) const {
  const gr::RecordingRows* own = own_rows();
  for (size_t i = 0; own != nullptr && i < own->size(); i++) {
    const gr::RecordingFacts& f = (*own)[i];
    if (f.teamplay || f.mode.empty() || f.players.size() != 2) continue;
    for (const gr::RecordedPlayer& p : f.players)
      if (plain_text(p.name) == name) return "\"" + name + "\" " + plain_text(f.mode);
  }
  return "team:\"" + name + "\"";
}

DemosAction DemosPage::accept_mine() {
  search_ = panel_go_[static_cast<size_t>(panel_at_)];
  panel_ = DemosPanel::none;
  note_.clear();
  place_ = 0;
  at_ = first_ = 0;
  gather();
  return DemosAction::out;
}

}  // namespace shooters_edge::menu
