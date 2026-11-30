// The servers page (servers_page.hpp).
//
// ge:summary The servers page defined: the directory's view as rows, the sort and find rows, picks
// ge:keywords servers-page server-browser server_row
// ge:skill ui net
// ge:test tests/menupages_servers_page_test.cpp
#include "menupages/servers_page.hpp"

#include <utility>

namespace ge::menupages {

namespace gn = ge::net;
using ge::ui::ItemKind;

namespace {

constexpr std::string_view kRow = "server:";
constexpr gn::DirectorySort kSorts[] = {gn::DirectorySort::ping, gn::DirectorySort::players,
                                        gn::DirectorySort::name};

}  // namespace

std::string server_row(const gn::DirectoryEntry& e) {
  std::string out = e.advert.name[0] != 0 ? std::string(e.advert.name) : std::string("(no name)");
  out += "  " + std::to_string(e.advert.seated) + "/" + std::to_string(e.advert.max_players);
  out += "  " + (e.ping_ms >= 0 ? std::to_string(e.ping_ms) + " ms" : std::string("--"));
  if ((e.advert.flags & gn::kAdvertLocked) != 0) out += " (password)";
  return out;
}

void ServersPage::fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
                       const gn::Directory& d, int64_t now_us) {
  page_ = std::string(id);
  ge::ui::Page* p = menu.page(id);
  if (p == nullptr) p = &menu.add_page(page_, std::string(title));
  const int focus = p->focus;
  // FIND keeps what is being typed: the row is made again with the words it has.
  p->items.clear();
  ge::ui::Item sort{.id = "sort", .text = "SORT", .kind = ItemKind::choice};
  sort.choices = {"PING", "PLAYERS", "NAME"};
  for (int i = 0; i < 3; i++)
    if (kSorts[i] == sort_) sort.choice = i;
  p->items.push_back(std::move(sort));
  ge::ui::Item find{.id = "find", .text = "FIND", .kind = ItemKind::text};
  find.entry = find_;
  find.most = 31;
  find.hint = "Type a part of a game's name.";
  p->items.push_back(std::move(find));
  gn::DirectoryFilter filter;
  filter.name_has = find_.empty() ? nullptr : find_.c_str();
  std::vector<int> rows;
  gn::directory_view(d, filter, sort_, rows);
  shown_.clear();
  for (const int r : rows) {
    const gn::DirectoryEntry& e = d.entries[static_cast<size_t>(r)];
    ge::ui::Item it{.id = std::string(kRow) + std::to_string(shown_.size()),
                    .text = server_row(e),
                    .kind = ItemKind::action};
    it.disabled = e.advert.max_players > 0 && e.advert.seated >= e.advert.max_players;
    it.hint = std::string((e.from & gn::kFoundLan) != 0 ? "On your network" : "Listed online") +
              (e.advert.phase == gn::SessionPhase::playing ? ", playing" : ", in its lobby") +
              (it.disabled ? ", full" : "");
    p->items.push_back(std::move(it));
    shown_.push_back(e);
  }
  if (shown_.empty())
    p->items.push_back(
        {.id = "none",
         .text = gn::directory_done(d, now_us) ? "No games found" : "Looking for games...",
         .kind = ItemKind::label});
  p->items.push_back({.id = "back", .text = "BACK", .kind = ItemKind::back});
  p->focus = focus < static_cast<int>(p->items.size()) ? focus : -1;
}

bool ServersPage::event(const ge::ui::MenuEvent& e, const ge::ui::Menu& menu) {
  if (e.page != page_) return false;
  const ge::ui::Page* p = menu.page(page_);
  const ge::ui::Item* it = p != nullptr ? p->find(e.item) : nullptr;
  if (it == nullptr) return false;
  if (e.kind == ge::ui::EventKind::changed && e.item == "sort") {
    sort_ = kSorts[static_cast<size_t>(it->choice) % 3];
    return true;
  }
  if (e.kind == ge::ui::EventKind::changed && e.item == "find") {
    find_ = it->entry;
    return true;
  }
  if (e.kind == ge::ui::EventKind::activated && e.item.starts_with(kRow)) {
    const size_t n = static_cast<size_t>(std::stoul(e.item.substr(kRow.size())));
    if (n >= shown_.size()) return false;
    picked_ = gn::directory_route(shown_[n]);
    return true;
  }
  return false;
}

bool ServersPage::refresh(const ge::ui::Menu& menu, gn::Directory& d, int64_t now_us) {
  if (menu.top().id != page_) return false;
  gn::directory_refresh(d, now_us);
  return true;
}

std::optional<gn::JoinRoute> ServersPage::take_picked() { return std::exchange(picked_, {}); }

}  // namespace ge::menupages
