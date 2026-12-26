// THE MATCH IN PICTURES (se-team, team_report.hpp): the map from above with the nav, the players'
// tracks, the places, the items and the buttons; each player's role through the match; the teams'
// frags against the time.
//
// ge:summary se-team's pictures: the map from above, the roles through the match, the frags' chart
// ge:keywords map-from-above roles-strip frags-chart nav-picture se-team
// ge:skill shooter bots labs
// ge:test tests/shooters_edge_team_test.cpp
#include "shooters_edge/labs/team_report.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/raster.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/bots/command_pace.hpp"

namespace shooters_edge::labs::se_team {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

namespace {

const gl::Rgba kTeam[2] = {{200, 50, 40, 255}, {40, 90, 210, 255}};
const gl::Rgba kRole[6] = {{150, 160, 170, 255},  // free
                           {40, 150, 70, 255},    // hold
                           {240, 160, 20, 255},   // rush
                           {150, 60, 200, 255},   // carry
                           {220, 60, 90, 255},    // push
                           {40, 40, 40, 255}};    // dead
const gl::Rgba kInk{30, 30, 30, 255};

// The map scaled to fit `size` pixels across its longer side.
struct View {
  sh::Vec3f lo, hi;
  double scale = 1;
  int margin = 28;
  double px(double x) const { return margin + (x - lo.x) * scale; }
  double py(double y) const { return margin + (hi.y - y) * scale; }
};

}  // namespace

void report_pictures(gl::Lab& lab, const cn::TeamMatchReport& r, const cn::TeamMatchOptions& o,
                     const std::string& name, const In& in) {
  // The map from above.
  View v{r.lo, r.hi};
  const double span = std::max(r.hi.x - r.lo.x, r.hi.y - r.lo.y);
  v.scale = span > 0 ? 1400.0 / span : 1;
  const int w = static_cast<int>((r.hi.x - r.lo.x) * v.scale) + 2 * v.margin;
  const int h = static_cast<int>((r.hi.y - r.lo.y) * v.scale) + 2 * v.margin;
  gl::Picture p = gl::create_picture(w, h, {236, 236, 230, 255});
  // The floor: every nav node, shaded by height; red where the first spawn cannot reach it.
  {
    const float zspan = std::max(1.f, r.hi.z - r.lo.z);
    for (size_t i = 0; i < r.nav_points.size(); i++) {
      const sh::Vec3f a = r.nav_points[i];
      const auto g = static_cast<uint8_t>(205 - 80 * std::clamp((a.z - r.lo.z) / zspan, 0.f, 1.f));
      const bool reached = i < r.nav_reached.size() && r.nav_reached[i];
      const gl::Rgba c = reached ? gl::Rgba{g, g, static_cast<uint8_t>(g - 10), 255}
                                 : gl::Rgba{240, 170, 160, 255};
      const int sz = std::max(2, static_cast<int>(32 * v.scale) - 1);
      gl::fill_rect(p, static_cast<int>(v.px(a.x - 16)), static_cast<int>(v.py(a.y + 16)), sz, sz,
                    c);
    }
  }
  for (const cn::TeamPlayer& pl : r.players) {
    gl::Rgba c = kTeam[pl.team];
    c.a = 110;
    for (size_t i = 0; i + 1 < pl.path.size(); i++) {
      const sh::Vec3f a = pl.path[i], b = pl.path[i + 1];
      if (pl.roles[i] == 255 || pl.roles[i + 1] == 255) continue;
      const sh::Vec3f d = a - b;
      if (d.x * d.x + d.y * d.y > 160 * 160) continue;  // a respawn or a teleport
      gl::draw_line(p, v.px(a.x), v.py(a.y), v.px(b.x), v.py(b.y), c, 2);
    }
  }
  // The map's places by name (the team's callouts), each at its points' middle.
  for (const ge::classic::Loc& l : r.places) {
    const int lw = gl::text_width(l.name, 2), lx = static_cast<int>(v.px(l.at.x)) - lw / 2,
              ly = static_cast<int>(v.py(l.at.y)) - 30;
    gl::fill_rect(p, lx - 3, ly - 3, lw + 6, 20, gl::Rgba{255, 255, 255, 220});
    gl::draw_text(p, lx, ly, l.name, gl::Rgba{40, 70, 150, 255}, 2);
  }
  for (size_t i = 0; i < r.item_at.size(); i++) {
    const sh::Vec3f a = r.item_at[i];
    const bool key = static_cast<int>(i) == r.hold_item || static_cast<int>(i) == r.quad_item;
    const int s = key ? 7 : 3;
    gl::fill_rect(p, static_cast<int>(v.px(a.x)) - s, static_cast<int>(v.py(a.y)) - s, 2 * s, 2 * s,
                  key ? gl::Rgba{250, 210, 40, 255} : gl::Rgba{250, 250, 240, 255});
    gl::draw_ring(p, v.px(a.x), v.py(a.y), s + 2, kInk);
    std::string n = r.item_name[i];
    for (const char* pre : {"weapon_", "item_"})
      if (n.rfind(pre, 0) == 0) n = n.substr(std::string(pre).size());
    if (key || n.find("armor") != std::string::npos || n.find("launcher") != std::string::npos ||
        n.find("super") != std::string::npos || n == "mega health")
      gl::draw_text(p, static_cast<int>(v.px(a.x)) + s + 4, static_cast<int>(v.py(a.y)) - 4, n,
                    kInk);
  }
  // The buttons: a square (red for a shot, blue for a touch), a line to each door it opens (a
  // ring) and on to every item behind it, and a dot where a player uses it from.
  for (const cn::TeamButton& b : r.buttons) {
    const gl::Rgba c = b.shoot ? gl::Rgba{220, 40, 40, 255} : gl::Rgba{40, 90, 220, 255};
    for (const sh::Vec3f& d : b.doors) {
      gl::draw_line(p, v.px(b.at.x), v.py(b.at.y), v.px(d.x), v.py(d.y), c, 2);
      gl::draw_ring(p, v.px(d.x), v.py(d.y), 9, c);
      for (size_t i = 0; i < r.item_at.size(); i++)
        for (const std::string& n : b.opens)
          if (n == r.item_name[i]) {
            const sh::Vec3f a = r.item_at[i];
            const sh::Vec3f e = a - d;
            if (e.x * e.x + e.y * e.y < 400 * 400)
              gl::draw_line(p, v.px(d.x), v.py(d.y), v.px(a.x), v.py(a.y), c, 1);
          }
    }
    gl::fill_rect(p, static_cast<int>(v.px(b.at.x)) - 6, static_cast<int>(v.py(b.at.y)) - 6, 12, 12,
                  c);
    gl::fill_rect(p, static_cast<int>(v.px(b.from.x)) - 2, static_cast<int>(v.py(b.from.y)) - 2, 4,
                  4, c);
  }
  int x = v.margin;
  for (int k = 0; k < 2; k++) {
    const std::string label = o.teams[k].name + " team";
    gl::fill_rect(p, x, 8, 14, 6, kTeam[k]);
    gl::draw_text(p, x + 18, 7, label, kInk);
    x += 18 + gl::text_width(label) + 16;
  }
  gl::fill_rect(p, x, 6, 10, 10, {250, 210, 40, 255});
  gl::draw_text(p, x + 14, 7, "THE KEY AREAS (THE HELD ARMOUR, THE QUAD)", kInk);
  lab.shot(
      {"map", "THE TEAM GAME FROM ABOVE",
       "From above, " + name + " on the baseline mod with teamplay for " + to_fixed(r.seconds, 0) +
           " s: every player's trail in his team's colour, the items as the fighters know "
           "them, the two key areas in yellow.",
       "both teams' trails thick round the held armour and the quad; the rest of the map "
       "crossed on the way to weapons, not ignored",
       in},
      p);

  // Each player's role through the match.
  const int strip_w = 900, row_h = 20, pad = 120;
  gl::Picture m = gl::create_picture(
      strip_w + pad + 16, row_h * static_cast<int>(r.players.size()) + 52, {246, 246, 242, 255});
  for (size_t k = 0; k < r.players.size(); k++) {
    const std::vector<uint8_t>& rl = r.players[k].roles;
    const int y = 32 + static_cast<int>(k) * row_h;
    gl::fill_rect(m, 6, y + 2, 8, 12, kTeam[r.players[k].team]);
    gl::draw_text(m, 18, y + 5, r.players[k].name + " " + sb::aim_skill_name(r.players[k].skill),
                  kInk);
    for (int px = 0; px < strip_w; px++) {
      const size_t i = rl.size() * static_cast<size_t>(px) / static_cast<size_t>(strip_w);
      if (i >= rl.size()) break;
      gl::fill_rect(m, pad + px, y, 1, row_h - 4,
                    kRole[rl[i] == 255 ? 5 : std::min<int>(rl[i], 4)]);
    }
  }
  int lx = pad;
  static const char* kRoleName[6] = {"FREE", "HOLD", "RUSH", "CARRY THE QUAD", "PUSH", "DEAD"};
  for (int i = 0; i < 6; i++) {
    gl::fill_rect(m, lx, 10, 14, 8, kRole[i]);
    gl::draw_text(m, lx + 18, 9, kRoleName[i], kInk);
    lx += 18 + gl::text_width(kRoleName[i]) + 16;
  }
  lab.shot({"roles", "EACH PLAYER'S ROLE THROUGH THE MATCH",
            "A strip a player, left to right over the " + to_fixed(r.seconds, 0) +
                " s: holding the armour's area, rushing the quad as it comes due, carrying it to "
                "the enemy, gathering what he lacks, or dead.",
            "one holder a team at a time; a rush of two before each quad; the carry after a rush "
            "won; no team without a holder for long",
            in},
           m);

  // The teams' frags through the match.
  gl::LineChart ch;
  ch.spikes = false;
  ch.frame = {"TEAM FRAGS THROUGH THE MATCH", name + ", seed " + lab.arg("seed"), "t (s)", "frags"};
  for (int k = 1; k >= 0; k--) {  // blue first: the chart's palette opens blue, then red
    gl::Trace tr{o.teams[k].name, {}, {}};
    for (size_t i = 0; i < r.team_frags[k].size(); i++) {
      tr.x.push_back(static_cast<double>(i * static_cast<size_t>(o.path_every)) *
                     shooters_edge::bots::kPilotMsec * 0.001);
      tr.y.push_back(r.team_frags[k][i]);
    }
    ch.traces.push_back(tr);
  }
  lab.shot(
      {"frags", ch.frame.title, "Each team's frags (kills less suicides) against the match's time.",
       "both lines climbing; steps where a quad was carried", in},
      gl::to_picture(gl::line_chart(ch).plot));
}

}  // namespace shooters_edge::labs::se_team
