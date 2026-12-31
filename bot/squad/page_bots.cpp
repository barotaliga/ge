// Bots in a match a browser's page hosts (page_bots.hpp).
//
// ge:summary A page's bots defined: the port in memory, one more bot, the frames run beside them
// ge:keywords page_bots play-in-browser addbot simulated-network
// ge:skill bots net
// ge:test tests/shooters_edge_page_bots_test.cpp
#include "bot/squad/page_bots.hpp"

#include <algorithm>
#include <span>
#include <vector>

#include "server/server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

constexpr uint16_t kMatchPort = 27500, kBotPort = 27001;

}  // namespace

void page_bots_open(PageBots& b, const SquadGame* game, const client::SearchPath& files,
                    client::ListenOptions& opt) {
  b.game = game;
  b.files = &files;
  b.lobby = opt.lobby;
  gn::open_sim_transport(b.port, b.net, gn::sim_address(0, kMatchPort));
  opt.transport = &b.port;
}

bool page_bots_add(PageBots& b, client::Listen& l, const std::string& skill, std::string& error) {
  if (b.game == nullptr) {
    error = "This game has no bots on this page.";
    return false;
  }
  if (!l.match) {
    error = "Bots play in a match.";
    return false;
  }
  if (const server::Lobby* seats = client::listen_seats(l);
      seats != nullptr && b.lobby && seats->phase == server::LobbyPhase::match) {
    error = "The match has started. Add bots during the warmup.";
    return false;
  }
  ge::shooterbots::AimSkill read;
  if (!skill.empty() && !aim_skill_named(skill, read)) {
    error = "A bot is a novice, average, expert or perfect.";
    return false;
  }
  if (b.team != nullptr) {
    if (!skill.empty()) b.team->cfg.skills = {skill};
    if (bot_team_add(*b.team, error)) return true;
    error = "The match is full.";
    return false;
  }
  BotTeamConfig c;
  c.game = b.game;
  c.bots = 1;
  c.team.clear();
  c.strangers = true;
  c.name_prefix = "bot";
  c.skills = {skill.empty() ? "average" : skill};
  c.ready = b.lobby;
  c.voice = false;
  c.address = gn::sim_address(0, kMatchPort);
  gn::SimNetwork* net = &b.net;
  c.open = [net](gn::Transport& t, int k, std::string&) {
    gn::open_sim_transport(t, *net, gn::sim_address(static_cast<uint32_t>(k) + 1, kBotPort));
    return true;
  };
  const client::SearchPath* files = b.files;
  c.read_file = [files](const std::string&, const std::string& path) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> got = client::find_file(*files, path, store);
    return std::vector<uint8_t>(got.begin(), got.end());
  };
  auto team = std::make_unique<BotTeam>();
  if (!bot_team_start(*team, c, error)) return false;
  b.team = std::move(team);
  return true;
}

int page_bots_count(const PageBots& b) {
  return b.team != nullptr ? static_cast<int>(b.team->seats.size()) : 0;
}

bool page_bots_learning(const PageBots& b) {
  if (b.team == nullptr) return false;
  if (b.team->maps == 0) return true;  // the first map: one frame may join the bots and learn it
  return std::ranges::any_of(b.team->seats, [&](const auto& s) {
    return s->c->in_game() && s->c->map_file() != b.team->map;
  });
}

int page_bots_advance(PageBots& b, client::Listen& l, double wall_s,
                      const ge::shooter::MoveCmd& cmd) {
  if (b.team == nullptr) {
    if (l.match) gn::sim_advance(b.net, ge::server::server_next_us(*l.match));
    return client::listen_advance(l, wall_s, cmd);
  }
  // A frame of the match at a time, the bots ticked after each: a slow paint runs several.
  const double tic = client::listen_tic(l);
  ge::shooter::MoveCmd c = cmd;
  int n = 0;
  double left = wall_s;
  while (left > 0) {
    if (l.match) gn::sim_advance(b.net, ge::server::server_next_us(*l.match));
    const int ran = client::listen_advance(l, std::min(left, tic), c);
    left -= tic;
    n += ran;
    if (ran > 0) {
      c.impulse = 0;
      if (l.match) bot_team_tick(*b.team, l.match->now_us);
    }
  }
  return n;
}

}  // namespace shooters_edge::net
