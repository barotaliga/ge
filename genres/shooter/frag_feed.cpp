// The feed's clock and its lines cut into cells: a name's cell, a picture's or a word's.
//
// ge:summary FragFeed's lines over time, a name's side, and frag_cells' rows of strip cells
// ge:keywords frag-feed kill-feed frag_cells side_of strength expire cells
// ge:skill shooter ui
// ge:test tests/shooter_frag_feed_test.cpp
#include "shooter/frag_feed.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace ge::shooter {

FragSide side_of(const Roster& r, std::string_view name) {
  if (name.empty()) return FragSide::unknown;
  const auto it = std::find(r.names.begin(), r.names.end(), name);
  if (it == r.names.end()) return FragSide::unknown;
  const auto slot = static_cast<size_t>(it - r.names.begin());
  if (r.me < 0 || static_cast<size_t>(r.me) >= r.names.size()) return FragSide::unknown;
  const auto me = static_cast<size_t>(r.me);
  if (slot == me) return FragSide::mine;
  if (!r.teamplay || me >= r.teams.size() || slot >= r.teams.size()) return FragSide::theirs;
  return !r.teams[me].empty() && r.teams[slot] == r.teams[me] ? FragSide::mine : FragSide::theirs;
}

FragFeed::FragFeed(size_t capacity, double hold_s, double fade_s)
    : capacity_(std::max<size_t>(capacity, 1)), hold_s_(hold_s), fade_s_(fade_s) {
  lines_.reserve(capacity_ + 1);
}

void FragFeed::push(Obituary what, FragSide killer, FragSide victim, double t) {
  if (lines_.size() >= capacity_) lines_.erase(lines_.begin());
  lines_.push_back({std::move(what), killer, victim, t});
}

void FragFeed::push(Obituary what, const Roster& r, double t) {
  const FragSide k = side_of(r, what.killer), v = side_of(r, what.victim);
  push(std::move(what), k, v, t);
}

void FragFeed::expire(double t) {
  std::erase_if(lines_, [&](const FragLine& l) { return strength(l.born, t) <= 0; });
}

void FragFeed::configure(size_t capacity, double hold_s) {
  capacity_ = std::max<size_t>(capacity, 1);
  hold_s_ = hold_s;
  if (lines_.size() > capacity_)
    lines_.erase(lines_.begin(), lines_.begin() + static_cast<long>(lines_.size() - capacity_));
}

double FragFeed::strength(double born, double t) const {
  if (hold_s_ < 0) return 1;
  const double age = t - born;
  if (age <= hold_s_) return 1;
  if (fade_s_ <= 0) return 0;
  return std::clamp(1 - (age - hold_s_) / fade_s_, 0.0, 1.0);
}

namespace {

hud::Cell text_cell(const hud::Face& face, const FragLook& look, std::string text, ui::Color color,
                    float alpha) {
  hud::Cell c;
  c.w = hud::text_width(face, look.text_size, text);
  c.h = look.text_size;
  c.text = std::move(text);
  c.text_color = color;
  c.text_at = static_cast<int>(hud::Anchor::center);
  c.alpha = alpha;
  c.plate = c.plate_low = look.backing;
  return c;
}

ui::Color side_color(const FragLook& look, FragSide s) {
  return s == FragSide::mine ? look.mine : s == FragSide::theirs ? look.theirs : look.plain;
}

std::string capitals(std::string_view w) {
  std::string out(w);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

}  // namespace

void frag_cells(const FragFeed& feed, double t, const hud::Face& face, const FragLook& look,
                std::vector<hud::Cell>& out) {
  out.clear();
  const std::vector<FragLine>& lines = feed.lines();
  const auto shown = [&](std::string_view name) {
    return std::string(look.shown != nullptr ? look.shown(look.ctx, name) : name);
  };
  for (size_t n = 0; n < lines.size(); ++n) {
    const FragLine& l = lines[look.newest_first ? lines.size() - 1 - n : n];
    const auto alpha = static_cast<float>(feed.strength(l.born, t));
    if (alpha <= 0) continue;
    const size_t first = out.size();
    const Obituary& o = l.what;
    // What stands between the names: the weapon's picture, its word, or the kind's mark.
    const auto middle = [&] {
      const auto it = std::find_if(look.icons.begin(), look.icons.end(),
                                   [&](const FragIcon& i) { return i.weapon == o.weapon; });
      if (!o.weapon.empty() && it != look.icons.end() && it->image != nullptr) {
        hud::Cell c;
        c.image = it->image;
        c.alpha = alpha;
        c.plate = c.plate_low = look.backing;
        out.push_back(c);
        return;
      }
      const bool tk = o.kind == FragKind::teamkill;
      std::string word = !o.weapon.empty()          ? capitals(o.weapon)
                         : tk                       ? "TK"
                         : o.kind == FragKind::frag ? "X"
                                                    : "DIED";
      out.push_back(text_cell(face, look, std::move(word), tk ? look.teamkill : look.cause, alpha));
    };
    if (!o.killer.empty())
      out.push_back(text_cell(face, look, shown(o.killer), side_color(look, l.killer_side), alpha));
    // A death with no killer reads victim first, then what took him.
    if (o.killer.empty() && !o.victim.empty())
      out.push_back(text_cell(face, look, shown(o.victim), side_color(look, l.victim_side), alpha));
    middle();
    if (!o.killer.empty() && !o.victim.empty())
      out.push_back(text_cell(face, look, shown(o.victim), side_color(look, l.victim_side), alpha));
    out[first].breaks = first != 0;
  }
}

}  // namespace ge::shooter
