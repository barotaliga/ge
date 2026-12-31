// QuakeWorld's coaches, defined: the rules in qw_coach.hpp's header.
//
// ge:summary QuakeWorld's coaches: the sides by team name, the words, the team chat, the tracking
// ge:keywords qw-coach qw_coach_line qw_coach_frame coach-chat coach-track
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_coach_test.cpp
#include "shooters_edge/games/q1/net/qw_coach.hpp"

#include <array>
#include <string>

#include "server/chat.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

namespace gs = ge::server;
constexpr int kSeats =
    ge::shooter::kMaxClients < gs::kLobbySeats ? ge::shooter::kMaxClients : gs::kLobbySeats;

void tell(QwServer& s, int to, const std::string& line) {
  if (to == -1)
    qw_print_all(s, line + "\n");
  else if (to >= 0 && to < ge::shooter::kMaxClients)
    client_print(s, to, 2, line + "\n");
}

void say_book(QwCoach& c, QwServer& s) {
  for (size_t i = 0; i < c.book.said.size(); i++) tell(s, c.book.to[i], c.book.said[i]);
  c.book.said.clear();
  c.book.to.clear();
}

bool seated(const QwClient& c) { return c.state != ConnState::free && !c.spectator; }

std::string team_of(const QwClient& c) { return info_get(c.userinfo, "team"); }

// The sides kept: a name no player carries and no coach (or candidate) holds is let go; then the
// names the seated players carry, in slot order, fill the empty sides.
void name_sides(QwCoach& c, const QwServer& s) {
  for (int k = 0; k < 2; k++) {
    std::string& side = c.team[static_cast<size_t>(k)];
    if (side.empty() || c.book.coach[static_cast<size_t>(k)] >= 0) continue;
    if (c.book.candidate >= 0 && static_cast<int>(c.book.candidate_team) == k + 1) continue;
    bool carried = false;
    for (int i = 0; i < kSeats && !carried; i++)
      carried = seated(s.clients[i]) && team_of(s.clients[i]) == side;
    if (!carried) side.clear();
  }
  for (int i = 0; i < kSeats; i++) {
    if (!seated(s.clients[i])) continue;
    const std::string t = team_of(s.clients[i]);
    if (t.empty() || t == c.team[0] || t == c.team[1]) continue;
    if (c.team[0].empty())
      c.team[0] = t;
    else if (c.team[1].empty())
      c.team[1] = t;
  }
}

gs::Team side_of(const QwCoach& c, const std::string& team) {
  if (team.empty()) return gs::Team::none;
  if (team == c.team[0]) return gs::Team::red;
  if (team == c.team[1]) return gs::Team::blue;
  return gs::Team::none;
}

// The engine's view of the server: a seat a player in the game, on the side his team name is.
struct View {
  gs::Lobby lobby;
  gs::Teams teams;
  std::array<std::string, gs::kLobbySeats> names{};
};

View view_of(const QwCoach& c, const QwCoachGame& g) {
  View v;
  v.lobby.phase = g.lobby != nullptr ? g.lobby->phase : gs::LobbyPhase::match;
  for (int k = 0; k < 2; k++)
    if (!c.team[static_cast<size_t>(k)].empty())
      v.teams.settings.names[static_cast<size_t>(k)] = c.team[static_cast<size_t>(k)];
  for (int i = 0; i < kSeats; i++) {
    const QwClient& cl = g.qw->clients[i];
    if (cl.state == ConnState::free) continue;
    v.names[static_cast<size_t>(i)] = cl.name;
    if (cl.spectator) continue;
    gs::LobbySeat& seat = v.lobby.seats[static_cast<size_t>(i)];
    seat.used = true;
    seat.bot = !info_get(cl.userinfo, "*bot").empty();
    seat.warm = true;
    seat.team = side_of(c, team_of(cl));
    seat.name = cl.name;
  }
  return v;
}

// A `say_team` the coaches are in: routed with the coach on his team and printed; false for one
// that is no business of theirs.
bool coach_chat(QwCoach& c, const QwCoachGame& g, int slot, const std::string& line) {
  if (!g.team_mode || !line.starts_with("say_team ")) return false;
  QwServer& s = *g.qw;
  const gs::Team coached = c.book.coach[0] == slot   ? gs::Team::red
                           : c.book.coach[1] == slot ? gs::Team::blue
                                                     : gs::Team::none;
  const gs::Team own =
      s.clients[slot].spectator ? gs::Team::none : side_of(c, team_of(s.clients[slot]));
  if (coached == gs::Team::none &&
      (own == gs::Team::none || c.book.coach[static_cast<size_t>(own) - 1] < 0))
    return false;
  std::string said = line.substr(9);
  if (said.size() >= 2 && said.front() == '"' && said.back() == '"')
    said = said.substr(1, said.size() - 2);
  if (said.empty()) return true;
  std::array<gs::ChatSeat, kSeats> seats;
  for (int i = 0; i < kSeats; i++) {
    const QwClient& cl = s.clients[i];
    gs::ChatSeat& d = seats[static_cast<size_t>(i)];
    d.active = cl.state == ConnState::spawned;
    if (!d.active) continue;
    d.name = cl.name;
    d.spectator = cl.spectator;
    d.follows = cl.spectator ? cl.track : -1;
    const int k = c.book.coach[0] == i ? 0 : c.book.coach[1] == i ? 1 : -1;
    d.coach = k >= 0;
    d.team = d.coach        ? c.team[static_cast<size_t>(k)]
             : cl.spectator ? std::to_string(i) + "\x01"  // a spectator's own (nobody's) team
                            : team_of(cl);
    if (d.team.empty()) d.team = std::to_string(i) + "\x01";
  }
  gs::ChatSettings settings;
  if (g.cvars != nullptr) settings = gs::chat_settings(*g.cvars);
  const gs::ChatLine out = gs::chat_route(seats, slot, true, false, g.in_match, settings, said);
  for (int i = 0; i < kSeats; i++)
    if (((out.to >> i) & 1u) != 0 && s.clients[i].state == ConnState::spawned)
      client_print(s, i, 3, out.text);
  return true;
}

}  // namespace

std::string qw_coach_team(const QwCoach& c, int slot) {
  for (int k = 0; k < 2; k++)
    if (slot >= 0 && c.book.coach[static_cast<size_t>(k)] == slot)
      return c.team[static_cast<size_t>(k)];
  return {};
}

bool qw_coach_line(QwCoach& c, const QwCoachGame& g, int slot, const std::string& line) {
  if (g.qw == nullptr || slot < 0 || slot >= kSeats) return false;
  QwServer& s = *g.qw;
  if (s.clients[slot].state == ConnState::free) return false;
  if (coach_chat(c, g, slot, line)) return true;
  if (c.book.candidate >= 0 && line.starts_with("vote ") && line != "vote yes" &&
      line != "vote no") {
    tell(s, slot, "A coach election is under way. Call your vote when it ends.");
    return true;
  }
  name_sides(c, s);
  const View v = view_of(c, g);
  gs::CoachCaller who;
  who.slot = slot;
  who.admin = g.admin != nullptr && g.admin(g.admin_ctx, slot);
  who.spectator = s.clients[slot].spectator;
  who.vote_open = g.vote_open;
  who.names = &v.names;
  const bool taken = gs::coach_command(c.book, v.lobby, v.teams, who, line,
                                       g.team_mode && g.lobby != nullptr, g.now);
  say_book(c, s);
  return taken;
}

void qw_coach_frame(QwCoach& c, const QwCoachGame& g) {
  if (g.qw == nullptr) return;
  QwServer& s = *g.qw;
  name_sides(c, s);
  const View v = view_of(c, g);
  gs::coach_tick(c.book, v.lobby, v.teams, v.names, g.team_mode && g.lobby != nullptr, g.now);
  const bool warmup = g.lobby != nullptr && g.lobby->phase == gs::LobbyPhase::warmup;
  if (c.was_warmup && !warmup) gs::coach_match_began(c.book, v.teams);
  c.was_warmup = warmup;
  say_book(c, s);
  for (const int coach : c.book.coach) {
    if (coach < 0 || coach >= kSeats) continue;
    QwClient& cl = s.clients[coach];
    if (cl.track < 0 || gs::coach_may_follow(c.book, v.lobby, coach, cl.track)) continue;
    const int next = gs::coach_next_follow(c.book, v.lobby, coach, cl.track);
    cl.track = next;
    tell(s, coach,
         next >= 0
             ? "You coach " + qw_coach_team(c, coach) + ": tracking " + s.clients[next].name + "."
             : "You coach " + qw_coach_team(c, coach) + ": none of its players is here.");
  }
}

}  // namespace shooters_edge::net
