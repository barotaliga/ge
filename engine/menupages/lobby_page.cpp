// The lobby page (lobby_page.hpp).
//
// ge:summary The lobby page defined: the seats as rows, ready, team and start asked of the host
// ge:keywords lobby-page lobby_row
// ge:skill ui net
// ge:test tests/menupages_lobby_page_test.cpp
#include "menupages/lobby_page.hpp"

namespace ge::menupages {

namespace gn = ge::net;
using ge::ui::ItemKind;

std::string lobby_row(const gn::Player& p, bool teams, bool you) {
  std::string out = p.name;
  if (teams && p.team != gn::kNoTeam) out += "  TEAM " + std::to_string(p.team + 1);
  if (p.ready) out += "  READY";
  if (p.leader) out += " (leader)";
  if (!p.present) out += " (away)";
  if (you) out += " (you)";
  return out;
}

void LobbyPage::fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
                     const gn::SessionClient& client) {
  page_ = std::string(id);
  ge::ui::Page* p = menu.page(id);
  if (p == nullptr) p = &menu.add_page(page_, std::string(title));
  const int focus = p->focus;
  p->items.clear();
  const bool teams = client.team_count > 1;
  bool leader = false;
  for (int i = 0; i < gn::kMaxPlayers; i++) {
    const gn::Player& pl = client.players[i];
    if (!pl.used) continue;
    p->items.push_back({.id = "seat:" + std::to_string(i),
                        .text = lobby_row(pl, teams, i == client.me),
                        .kind = ItemKind::label});
    if (i == client.me) leader = pl.leader;
  }
  const bool seated = client.state == gn::ClientState::seated && client.me != gn::kNoPlayer;
  const gn::Player* me = seated ? &client.players[client.me] : nullptr;
  ge::ui::Item ready{.id = "ready", .text = "READY", .kind = ItemKind::toggle};
  ready.on = me != nullptr && me->ready;
  ready.disabled = !seated;
  p->items.push_back(std::move(ready));
  if (teams) {
    ge::ui::Item team{.id = "team", .text = "TEAM", .kind = ItemKind::choice};
    for (int t = 0; t < client.team_count; t++) team.choices.push_back(std::to_string(t + 1));
    team.choice = me != nullptr && me->team >= 0 ? me->team : 0;
    team.disabled = !seated;
    p->items.push_back(std::move(team));
  }
  ge::ui::Item start{.id = "start", .text = "START", .kind = ItemKind::action};
  start.disabled = !seated || !leader || client.phase != gn::SessionPhase::lobby;
  start.hint = start.disabled ? "The leader starts the game." : "Start the game for everyone.";
  p->items.push_back(std::move(start));
  p->items.push_back({.id = "leave", .text = "LEAVE", .kind = ItemKind::back});
  p->focus = focus < static_cast<int>(p->items.size()) ? focus : -1;
}

bool LobbyPage::event(const ge::ui::MenuEvent& e, const ge::ui::Menu& menu,
                      gn::SessionClient& client) {
  if (e.page != page_) return false;
  const ge::ui::Page* p = menu.page(page_);
  const ge::ui::Item* it = p != nullptr ? p->find(e.item) : nullptr;
  if (it == nullptr) return false;
  if (e.kind == ge::ui::EventKind::changed && e.item == "ready")
    return session_client_ready(client, it->on);
  if (e.kind == ge::ui::EventKind::changed && e.item == "team")
    return session_client_team(client, it->choice);
  if (e.kind == ge::ui::EventKind::activated && e.item == "start")
    return session_client_start(client);
  return false;
}

}  // namespace ge::menupages
