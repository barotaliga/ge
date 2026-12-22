// A bot's last seconds before a death (bot/squad/last_steps.hpp).
//
// ge:summary The rows of a bot's last seconds, kept in a ring and told at its death
// ge:keywords last-steps deaths own-deaths lava slime falls death-log way_of
// ge:skill bots shooterbots
#include "bot/squad/last_steps.hpp"

#include <cmath>

#include "bot/brain/knowledge.hpp"
#include "bot/squad/team.hpp"
#include "core/num_text.hpp"
#include "shooter/hull.hpp"
#include "shooter/pmove.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace shooters_edge::net {
namespace {

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

std::string place(sh::Vec3f v) {
  return "(" + fixed(v.x, 0) + " " + fixed(v.y, 0) + " " + fixed(v.z, 0) + ")";
}

const char* liquid_name(int contents) {
  if (contents == sh::kContentsLava) return "lava";
  if (contents == sh::kContentsSlime) return "slime";
  return contents <= sh::kContentsWater ? "water" : "dry";
}

}  // namespace

std::string way_of(const sb::Fighter* f) {
  if (f == nullptr || f->bot.pilot.pilot.g == nullptr) return "-";
  const sb::Pilot& p = f->bot.pilot.pilot;
  std::string way = sb::pilot_mode_name(p.mode);
  const auto node = [&p](int32_t n) {
    return std::to_string(n) + place(p.g->nodes[static_cast<size_t>(n)].origin);
  };
  if (p.k + 1 < p.route.size()) {
    const sb::NavNode& from = p.g->nodes[static_cast<size_t>(p.route[p.k])];
    for (int32_t i = 0; i < from.links; i++) {
      const sb::NavLink& l =
          p.g->links[static_cast<size_t>(from.first_link) + static_cast<size_t>(i)];
      if (l.to != p.route[p.k + 1]) continue;
      way += std::string(" ") + sb::nav_kind_name(l.kind);
      break;
    }
    way += " " + node(p.route[p.k]) + ">" + node(p.route[p.k + 1]);
  }
  way += " k" + std::to_string(p.k) + "/" + std::to_string(p.route.size());
  if (f->goal_node >= 0) way += " goal " + node(f->goal_node);
  if (f->brink_note >= 0) way += " brink " + std::to_string(f->brink_note);
  if (f->swimming) way += " swimming out";
  if (f->bot.aiming) way += " aiming";
  if (p.because != nullptr && p.because[0] != '\0') way += " [" + std::string(p.because) + "]";
  return way;
}

std::string last_steps(LastSteps& l, const BotSeat& seat, double t) {
  if (!seat.c || !seat.mirror || !seat.fighter || seat.c->slot() < 0) return {};
  const sb::Fighter& f = *seat.fighter;
  const sh::Edict& me = seat.mirror->s.sv.edicts[static_cast<size_t>(seat.c->slot()) + 1];
  const int health = seat.c->health();
  int contents = sh::kContentsEmpty;
  const int wet =
      f.bot.pilot.world != nullptr ? sh::water_level(*f.bot.pilot.world, me.origin, &contents) : 0;
  const float across = std::sqrt(me.velocity.x * me.velocity.x + me.velocity.y * me.velocity.y);
  std::string row = fixed(t, 2) + " h" + std::to_string(health) + " at " + place(me.origin);
  row += " " + fixed(across, 0) + (me.velocity.z < 0 ? " down " : " up ");
  row += fixed(std::fabs(me.velocity.z), 0);
  row += (me.flags & sh::kFlagOnGround) != 0 ? " ground " : " air ";
  row += std::string(liquid_name(contents)) + std::to_string(wet) + " ";
  row += std::string(sb::fight_mode_name(f.mode)) + " " + seat.c->weapon() + " " + way_of(&f);
  l.rows.push_back(std::move(row));
  l.at.push_back(t);
  while (!l.at.empty() && t - l.at.front() > l.keep_s) {
    l.at.pop_front();
    l.rows.pop_front();
  }
  const bool died = l.health > 0 && health <= 0;
  l.health = health;
  if (!died) return {};
  std::string told = "== " + seat.name + " died at " + fixed(t, 1) + " s\n";
  for (const std::string& r : l.rows) told += r + "\n";
  l.rows.clear();
  l.at.clear();
  return told;
}

}  // namespace shooters_edge::net
