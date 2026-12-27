// DEMOS' recordings on the net and those shared (demos_page.hpp): one fetched and then played, a
// site's address typed, and X: a copy under a proper name, or a video of the best moment.
//
// ge:summary DEMOS: a recording fetched from the net, a site added, one shared as a copy or clip
// ge:keywords demos share export copy clip best-moment proper-name fetch net site address
// ge:keywords share_name accept_share input_site play_fetched
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <string>
#include <utility>

#include "console/console.hpp"
#include "replay/demo_name.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace gr = ge::replay;
using ge::classic::plain_text;

namespace {

constexpr double kAfterS = 4, kShortestS = 8;  // a clip goes on past its moment, and is no blink

}  // namespace

std::string DemosPage::local_path() const {
  const gr::RecordingFacts* f = selection();
  if (f == nullptr) return {};
  const bool net = listed_[static_cast<size_t>(at_)].from == From::net;
  return !net ? f->path : net_.file ? net_.file(f->path) : std::string();
}

DemosAction DemosPage::fetch(DemosAction then, DemosPanel panel) {
  if (!net_.fetch) return DemosAction::none;
  note_.clear();
  awaited_ = selection()->path;
  awaited_for_ = then;
  awaited_panel_ = panel;
  net_.fetch(awaited_);
  return DemosAction::into;
}

// It is here: what was asked of it before it was.
DemosAction DemosPage::go_on_fetched() {
  if (awaited_for_ == DemosAction::play) return play_fetched();
  awaited_.clear();
  return awaited_for_ == DemosAction::video ? video() : open_panel(awaited_panel_);
}

DemosAction DemosPage::play_fetched() {
  awaited_.clear();
  gr::RecordingFacts f;
  f.path = local_path();
  if (library_ != nullptr) library_->refresh();
  return play(f, From::files);
}

DemosAction DemosPage::input_site(const ge::ui::MenuInput& in) {
  if (in.back) {
    adding_ = false;
    note_.clear();
    return DemosAction::out;
  }
  if (in.accept) {
    const std::string why = net_.add(edit_);
    if (!why.empty()) {
      note_ = why;
      return DemosAction::none;
    }
    adding_ = false;
    read_folders();
    folder_at_ = std::max(0, folder_places() - 1);
    note_ = "Its demos are listed with yours.";
    return DemosAction::none;
  }
  if (type_in(edit_, in, 200)) note_ = "Its address: " + edit_ + "_";
  return DemosAction::none;
}

// By the player's own templates for the recordings he makes: who played, where and when.
std::string DemosPage::share_name() const {
  const gr::RecordingFacts* f = selection();
  if (f == nullptr) return {};
  gr::DemoNameFacts n;
  n.unix_s = f->when_s();
  n.utc_offset_s = gr::local_utc_offset(n.unix_s);
  n.map = plain_text(f->map);
  n.mode = plain_text(f->mode);
  n.server = plain_text(f->server);
  n.pov = plain_text(f->recorder);
  n.teams = f->teamplay && f->teams.size() > 1;
  if (n.teams)
    for (const gr::RecordedTeam& t : f->teams) n.sides.push_back({plain_text(t.name), {}});
  for (const gr::RecordedPlayer& p : f->players) {
    if (p.spectator) continue;
    if (!n.teams) {
      n.sides.push_back({plain_text(p.name), {plain_text(p.name)}});
      continue;
    }
    for (size_t i = 0; i < f->teams.size(); i++)
      if (f->teams[i].name == p.team) n.sides[i].players.push_back(plain_text(p.name));
  }
  std::string shape(n.pov.empty() ? gr::kDemoNameMultiview : gr::kDemoNamePov);
  if (con_ != nullptr)
    if (const ge::console::Cvar* v =
            con_->cvars().find(n.pov.empty() ? "demo_name_multiview" : "demo_name_pov");
        v != nullptr && !v->value.empty())
      shape = v->value;
  return gr::fill_demo_name(shape, n);
}

const ge::shooter::StoryMoment* DemosPage::best_moment() const {
  const ge::shooter::MatchStory* s = story();
  if (s == nullptr || s->moments.empty()) return nullptr;
  return &*std::ranges::max_element(s->moments, {}, &ge::shooter::StoryMoment::worth);
}

void DemosPage::share_rows() {
  panel_rows_.push_back({"copy", share_name(), {}});
  if (!videos_.words) return;
  if (const ge::shooter::StoryMoment* m = best_moment(); m != nullptr) {
    panel_rows_.push_back({"clip", (m->who.empty() ? "" : m->who + ": ") + m->what,
                           length_words(static_cast<int64_t>(m->at_s * 1000))});
  } else if (const ge::shooter::MatchStory* s = story();
             s != nullptr && s->state == ge::shooter::MatchStory::State::reading) {
    panel_rows_.push_back({"clip", "looking for the best moment ...", {}});
  }
}

DemosAction DemosPage::accept_share() {
  const bool clip = panel_at_ > 0;
  const ge::shooter::StoryMoment* m = best_moment();
  if (clip && m == nullptr) return DemosAction::none;  // not known yet
  share_ = {.what = clip ? DemosShare::What::moment : DemosShare::What::copy,
            .path = local_path(),
            .packed = selection_packed(),
            .name = share_name()};
  if (clip) {
    share_.from_s = m->from_s;
    share_.to_s = std::max(m->at_s + kAfterS, m->from_s + kShortestS);
    share_.slot = m->slot;
    std::string what = m->what;  // "quad, 5 kills"
    std::erase_if(what, [](char c) { return c == ',' || c == '.' || c == ':'; });
    share_.name += "_" + gr::fill_demo_name(m->who.empty() ? what : m->who + "_" + what, {});
  }
  panel_ = DemosPanel::none;
  note_.clear();
  return DemosAction::share;
}

}  // namespace shooters_edge::menu
