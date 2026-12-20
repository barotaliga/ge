// Sebot companions in the window's own game (company.hpp).
//
// ge:summary Sebot companions joining the window's single-player game: the port, the frame
// ge:keywords company companion sebot beside coop single-player
// ge:skill bots net
// ge:test tests/shooters_edge_coop_sebot_q2_test.cpp
#include "bot/squad/company.hpp"

#include <span>

#include "core/num.hpp"
#include "server/server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

int64_t game_now_us(const client::Listen& l) {
  if (l.match) return l.match->now_us;
  return static_cast<int64_t>(ge::core::num::round(l.net_s * 1e6));
}

}  // namespace

void company_open(Company& c, const SquadGame& game, const ge::classic::content::SearchPath& files,
                  client::ListenOptions& opt) {
  c.game = &game;
  c.files = &files;
  gn::open_sim_transport(c.port, c.net, gn::sim_address(0, game.port));
  opt.transport = &c.port;
}

bool company_add(Company& c, client::Listen& l, const std::string& skill, const std::string& coop,
                 std::string& error) {
  if (c.game == nullptr || c.files == nullptr) {
    error = "the company was never opened (company_open)";
    return false;
  }
  const int port = l.campaign_host != nullptr ? client::listen_coop_port(l, error)
                                              : client::listen_company_port(l, error);
  if (port <= 0) return false;
  BesideConfig bc;
  bc.game = c.game;
  bc.net = &c.net;
  bc.server = gn::sim_address(0, static_cast<uint16_t>(port));
  bc.sides = {{"", 4, 1}};
  bc.skills = {skill};
  bc.seed = c.seed + 7u * c.added;
  bc.first_node = 1 + c.added;  // a new address: the server may still hold the last one's
  bc.coop = coop;
  const ge::classic::content::SearchPath* files = c.files;
  bc.read_file = [files](const std::string&, const std::string& path) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = ge::classic::content::find_file(*files, path, store);
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
  };
  auto b = std::make_unique<Beside>();
  if (!beside_start(*b, bc, error)) return false;
  c.joined.push_back(std::move(b));
  c.added++;
  return true;
}

bool company_remove(Company& c) {
  if (c.joined.empty()) return false;
  beside_stop(*c.joined.back());
  c.joined.pop_back();
  return true;
}

int company_on_map(const Company& c) {
  int n = 0;  // set up, and in the game now (not signing on to the next map)
  for (const auto& b : c.joined)
    for (const auto& t : b->sides)
      for (const auto& s : t->seats) n += s->set_up && s->c && s->c->in_game() ? 1 : 0;
  return n;
}

void company_frame(Company& c, client::Listen& l, const ge::shooter::MoveCmd& cmd) {
  gn::sim_advance(c.net, l.match ? ge::server::server_next_us(*l.match) : game_now_us(l));
  client::listen_frame(l, cmd);
  if (l.server == nullptr) return;
  const int64_t now = game_now_us(l);
  for (auto& b : c.joined) beside_tick(*b, now);
}

bool company_wait(Company& c, client::Listen& l, int frames) {
  const int wanted = static_cast<int>(c.joined.size());
  for (int f = 0; f < frames && company_on_map(c) < wanted; f++) company_frame(c, l, {});
  return company_on_map(c) >= wanted;
}

const BotSeat* company_seat(const Company& c, size_t k) {
  if (k >= c.joined.size() || c.joined[k]->sides.empty()) return nullptr;
  const BotTeam& t = *c.joined[k]->sides[0];
  return t.seats.empty() ? nullptr : t.seats[0].get();
}

}  // namespace shooters_edge::net
