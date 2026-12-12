// THE `map-overview` LAB'S DRAWING, its bodies: the overlay over the plate and the photo pass's
// places (gpu_map_overview.hpp says what each is; the lab is gpu_map_overview_lab.cpp).
//
// ge:summary Lab map-overview's overlay drawn: areas, pills, glows, trick arrows, photo views
// ge:keywords lab map-overview overlay wash pill glow trick-arrow found-jump photo-views
// ge:skill map-design brush labs
#include "shooters_edge/labs/gpu_map_overview.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>
#include "assets/pcx.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/overview_floors.hpp"
#include "brush/compile/compile.hpp"
#include "brush/compile/plan.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "morph/model.hpp"
#include "morph/read.hpp"
#include "overview/plate.hpp"
#include "shooter/bsp_world.hpp"
#include "shooter/intent_draft.hpp"
#include "shooterbots/jump_finder.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/livemap/icons.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace shooters_edge::labs::overview_lab {

ui::Color hue_of(const std::string& intent) {
  for (const Hue& h : kHues)
    if (intent == h.intent) return h.c;
  return ui::hex(0xcccccc);
}

const char* kind_tag(const std::string& k) {
  if (k == "jump") return "J";
  if (k == "hop") return "HOP";
  if (k == "head") return "HEAD";
  if (k == "rj") return "RJ";
  if (k == "flip") return "FLIP";
  if (k == "gj") return "GJ";
  if (k == "boost-rocket") return "B-RL";
  if (k == "boost-double") return "B-2";
  return "?";
}

bool origin_of(const br::Entity& e, double o[3]) {
  std::istringstream in(e.get("origin"));
  return bool(in >> o[0] >> o[1] >> o[2]);
}

ui::Box ringed(ui::Rect r, float radius, ui::Color fill, float border, ui::Color edge) {
  ui::Box b;
  b.rect = r;
  b.radius = radius;
  b.fill = ui::solid(fill);
  b.border = border;
  b.border_color = edge;
  return b;
}

ui::Color shade(ui::Color c, float k) { return {c.r * k, c.g * k, c.b * k, c.a}; }

bool inside(const std::vector<std::pair<double, double>>& p, double x, double y) {
  bool in = false;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
    const auto [xi, yi] = p[i];
    const auto [xj, yj] = p[j];
    if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}

void wash(ui::Image& img, const Frame& fr, const mc::PlanArea& area, ui::Color c, bool hatch) {
  // The pixels the area can reach: its corners' box, a pixel wider.
  int first[2] = {img.width, img.height}, last[2] = {-1, -1};
  for (const auto& [x, y] : area.poly) {
    const int at[2] = {int(fr.px(x)), int(fr.py(y))};
    for (int axis = 0; axis < 2; axis++) {
      first[axis] = std::min(first[axis], at[axis] - 1);
      last[axis] = std::max(last[axis], at[axis] + 1);
    }
  }
  first[0] = std::max(first[0], 0), first[1] = std::max(first[1], 0);
  last[0] = std::min(last[0], img.width - 1), last[1] = std::min(last[1], img.height - 1);
  // How many of a pixel's four quarter points lie inside the area.
  const auto covered = [&](int px, int py) {
    int quarters = 0;
    for (const double dy : {0.25, 0.75})
      for (const double dx : {0.25, 0.75}) {
        const double wx = fr.lo[0] + (px + dx - fr.pad) / fr.scale;
        const double wy = fr.hi[1] - (py + dy - fr.pad) / fr.scale;
        quarters += inside(area.poly, wx, wy) ? 1 : 0;
      }
    return quarters;
  };
  const float tint[3] = {c.r * 255, c.g * 255, c.b * 255};
  for (int py = first[1]; py <= last[1]; ++py)
    for (int px = first[0]; px <= last[0]; ++px) {
      const int quarters = covered(px, py);
      if (quarters == 0) continue;
      const bool stripe = hatch && (px + py) % 14 < 4;
      const float a = (stripe ? 0.34f : 0.16f) * float(quarters) / 4;
      uint8_t* texel = &img.rgba[(size_t(py) * size_t(img.width) + size_t(px)) * 4];
      for (int k = 0; k < 3; k++) texel[k] = uint8_t(texel[k] * (1 - a) + tint[k] * a);
    }
}

float pill(ui::DrawList& dl, float x, float y, const std::string& text, float size, ui::Color fill,
           ui::Color ink, const ui::Font& font) {
  const float tw = dl.text(font, size, -10000, -10000, text, {0, 0, 0, 0});
  const float h = size + 8, w = tw + 14;
  ui::Box b;
  b.rect = {x, y, w, h};
  b.radius = h / 2;
  b.fill = ui::solid(fill);
  dl.box(b);
  dl.text(font, size, x + 7, y + h - 5.5f, text, ink);
  return w;
}

void glow(ui::DrawList& dl, float x, float y, float r, ui::Color c, float strength) {
  const ui::Stop stops[3] = {{0, ui::with_alpha(c, strength)},
                             {0.45f, ui::with_alpha(c, strength * 0.4f)},
                             {1, ui::with_alpha(c, 0)}};
  ui::Box b;
  b.rect = {x - r, y - r, 2 * r, 2 * r};
  b.radius = r;
  b.fill = ui::radial(r, r, r, stops, 3);
  dl.box(b);
}

std::vector<ui::Vec2> curve(ui::Vec2 a, ui::Vec2 b, int n) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  const ui::Vec2 m{(a.x + b.x) / 2 - dy * 0.22f, (a.y + b.y) / 2 + dx * 0.22f};
  std::vector<ui::Vec2> pts;
  for (int i = 0; i <= n; ++i) {
    const float t = float(i) / float(n), s = 1 - t;
    pts.push_back(
        {s * s * a.x + 2 * s * t * m.x + t * t * b.x, s * s * a.y + 2 * s * t * m.y + t * t * b.y});
  }
  return pts;
}

void arrow(ui::DrawList& dl, const mc::PlanTrick& tr, const Frame& fr, const ui::Font& bold) {
  const ui::Vec2 a{fr.px(tr.from[0]), fr.py(tr.from[1])}, b{fr.px(tr.to[0]), fr.py(tr.to[1])};
  const ui::Color c = kLevel[std::clamp(tr.level, 0, 2)];
  std::vector<ui::Vec2> pts = curve(a, b);
  // Stop short of the head.
  const ui::Vec2 end = pts.back(), before = pts[pts.size() - 3];
  const float hx = end.x - before.x, hy = end.y - before.y,
              hl = std::max(1e-3f, float(ge::core::hypot(hx, hy)));
  const ui::Vec2 dir{hx / hl, hy / hl};
  pts.back() = {end.x - dir.x * 9, end.y - dir.y * 9};
  const bool air = tr.kind != "jump" && tr.kind != "hop";
  dl.polyline(pts, 7, ui::with_alpha({0, 0, 0, 1}, 0.55f), false, 3);
  if (air) {
    for (size_t i = 0; i + 1 < pts.size(); i += 2) dl.line(pts[i], pts[i + 1], 3, c);
  } else {
    dl.polyline(pts, 3, c);
  }
  const ui::Vec2 tip = end, l{end.x - dir.x * 14 - dir.y * 7, end.y - dir.y * 14 + dir.x * 7},
                 r{end.x - dir.x * 14 + dir.y * 7, end.y - dir.y * 14 - dir.x * 7};
  const ui::Vec2 head[3] = {tip, l, r};
  dl.polygon(head, ui::solid(c));
  dl.box(ringed({a.x - 5, a.y - 5, 10, 10}, 5, c, 2, {0, 0, 0, 0.7f}));
  // The badge at the middle: the kind, the height it gains.
  const ui::Vec2 mid = pts[pts.size() / 2];
  std::string tag = kind_tag(tr.kind);
  const int rise = int(std::lround(tr.to[2] - tr.from[2]));
  if (std::abs(rise) >= 16) tag += (rise > 0 ? " +" : " ") + std::to_string(rise);
  const float tw = dl.text(bold, 13, -10000, -10000, tag, {0, 0, 0, 0});
  ui::Box bx;
  bx.rect = {mid.x - tw / 2 - 7, mid.y - 10, tw + 14, 20};
  bx.radius = 10;
  bx.fill = ui::solid(ui::hex(0x0d1117, 0.92f));
  bx.border = 1.5f;
  bx.border_color = c;
  dl.box(bx);
  dl.text(bold, 13, mid.x, mid.y + 5, tag, c, ui::Align::center);
}

std::string found_tag(const sb::FoundJump& j) {
  std::string t = j.back ? "FLIP" : "RJ";
  if (j.by == sb::JumpLift::ramp) t += " RAMP";
  if (j.by == sb::JumpLift::lift) t += " LIFT";
  t += " +" + std::to_string(int(std::lround(j.rise)));
  return t;
}

void draw_found(ui::DrawList& dl, const sb::FoundJump& j, const Frame& fr, const ui::Font& bold) {
  const ui::Color c = j.lifted ? kLifted : kFound;
  const ui::Vec2 l{fr.px(j.launch.x), fr.py(j.launch.y)}, b{fr.px(j.to.x), fr.py(j.to.y)};
  std::vector<ui::Vec2> pts;
  pts.reserve(j.arc.size());
  for (const sh::Vec3f& q : j.arc) pts.push_back({fr.px(q.x), fr.py(q.y)});
  if (pts.size() < 4) pts = curve(l, b, 24);
  // A dot every 10 pixels along it.
  float since = 10;
  for (size_t i = 1; i < pts.size(); ++i) {
    since += float(ge::core::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y));
    if (since < 10) continue;
    since = 0;
    ui::Box d;
    d.rect = {pts[i].x - 2.2f, pts[i].y - 2.2f, 4.4f, 4.4f};
    d.radius = 2.2f;
    d.fill = ui::solid(c);
    dl.box(d);
  }
  const ui::Vec2 end = pts.back(), before = pts[pts.size() >= 4 ? pts.size() - 4 : 0];
  const float hx = end.x - before.x, hy = end.y - before.y,
              hl = std::max(1e-3f, float(ge::core::hypot(hx, hy)));
  const ui::Vec2 dir{hx / hl, hy / hl};
  const ui::Vec2 head[3] = {end,
                            {end.x - dir.x * 12 - dir.y * 6, end.y - dir.y * 12 + dir.x * 6},
                            {end.x - dir.x * 12 + dir.y * 6, end.y - dir.y * 12 - dir.x * 6}};
  dl.polygon(head, ui::solid(c));
  dl.arc(l, 7, 2.5f, 0, 6.3f, ui::solid(c));
  const ui::Vec2 mid = pts[pts.size() / 2];
  const std::string tag = found_tag(j);
  const float tw = dl.text(bold, 12, -10000, -10000, tag, {0, 0, 0, 0});
  dl.box(ringed({mid.x - tw / 2 - 6, mid.y - 9, tw + 12, 18}, 9, ui::hex(0x0d1117, 0.9f), 1.5f, c));
  dl.text(bold, 12, mid.x, mid.y + 4.5f, tag, c, ui::Align::center);
}

void draw_spawn(ui::DrawList& dl, float x, float y, double angle_deg) {
  const double a = angle_deg * 3.14159265358979 / 180;
  const float dx = float(ge::core::libm::cos(a)), dy = float(-ge::core::libm::sin(a));
  dl.box(ringed({x - 9, y - 9, 18, 18}, 9, ui::hex(0x0d1117, 0.75f), 2.5f, ui::hex(0x63e68a)));
  const ui::Vec2 tri[3] = {{x + dx * 17, y + dy * 17},
                           {x + dx * 8 - dy * 6, y + dy * 8 + dx * 6},
                           {x + dx * 8 + dy * 6, y + dy * 8 - dx * 6}};
  dl.polygon(tri, ui::solid(ui::hex(0x63e68a)));
}

std::vector<View> photo_views(const mc::PlanIntent& intent, const Floors& f, const Frame& fr) {
  std::vector<View> out;
  const double mx = (fr.lo[0] + fr.hi[0]) / 2, my = (fr.lo[1] + fr.hi[1]) / 2;
  const auto floor_at = [&](double x, double y, double z0, double z1) -> double {
    const int X = int(double(fr.px(x)) * f.ss), Y = int(double(fr.py(y)) * f.ss);
    if (X < 0 || Y < 0 || X >= f.w || Y >= f.h) return z0;
    const float h = f.top[size_t(Y) * size_t(f.w) + size_t(X)];
    return h != kNone && h >= z0 - 8 && h <= z1 ? h : z0;
  };
  // How far the floor runs open from (x, y) at height z along `yaw`, units: until the void or a
  // floor more than a step and a half off z.
  const auto open_run = [&](double x, double y, double z, double yaw_deg) {
    const double c = ge::core::libm::cos(yaw_deg * 3.14159265358979 / 180),
                 sn = ge::core::libm::sin(yaw_deg * 3.14159265358979 / 180);
    double run = 0;
    for (int step = 1; step <= 128; ++step) {
      const double r = 16.0 * step;
      const int X = int(double(fr.px(x + c * r)) * f.ss), Y = int(double(fr.py(y + sn * r)) * f.ss);
      if (X < 0 || Y < 0 || X >= f.w || Y >= f.h) break;
      const float h = f.top[size_t(Y) * size_t(f.w) + size_t(X)];
      if (h == kNone || std::fabs(h - (z - 25)) > 28) break;
      run = r;
    }
    return run;
  };
  // The look with the longest open run within `spread` degrees of `yaw`.
  const auto best_yaw = [&](double x, double y, double z, double yaw, double spread) {
    double best = yaw, far = -1;
    const int n = int(spread / 15 + 1e-9);
    for (int i = -n; i <= n; ++i) {
      const double d = 15.0 * i;
      const double r = open_run(x, y, z, yaw + d);
      if (r > far + 1e-9) far = r, best = yaw + d;
    }
    return best;
  };
  for (const mc::PlanArea& a : intent.areas) {
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (const auto& [x, y] : a.poly) {
      lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x);
      lo[1] = std::min(lo[1], y), hi[1] = std::max(hi[1], y);
    }
    const double cx = (lo[0] + hi[0]) / 2, cy = (lo[1] + hi[1]) / 2;
    double sx = cx, sy = cy;
    if (hi[0] - lo[0] >= hi[1] - lo[1])
      sx = cx > mx ? hi[0] - (hi[0] - lo[0]) / 4 : lo[0] + (hi[0] - lo[0]) / 4;
    else
      sy = cy > my ? hi[1] - (hi[1] - lo[1]) / 4 : lo[1] + (hi[1] - lo[1]) / 4;
    if (!inside(a.poly, sx, sy)) sx = cx, sy = cy;
    View v;
    v.name = a.name + (a.copy ? "-2" : "");
    v.at[0] = sx;
    v.at[1] = sy;
    v.at[2] = floor_at(sx, sy, a.z0, a.z1) + 25;
    v.yaw = ge::core::libm::atan2(cy - sy, cx - sx) * 180 / 3.14159265358979;
    if (sx == cx && sy == cy)
      v.yaw = ge::core::libm::atan2(my - cy, mx - cx) * 180 / 3.14159265358979 + 180;
    v.yaw = best_yaw(sx, sy, v.at[2], v.yaw, 60);
    v.pitch = 2;
    out.push_back(v);
  }
  if (!out.empty()) return out;
  // No intent: the floor's samples farthest from every chosen one, 384 units apart at least.
  std::vector<std::array<double, 3>> pts;
  const int step = std::max(1, int(48 * fr.scale * f.ss));
  for (int Y = 0; Y < f.h; Y += step)
    for (int X = 0; X < f.w; X += step) {
      const float h = f.top[size_t(Y) * size_t(f.w) + size_t(X)];
      if (h == kNone) continue;
      pts.push_back({fr.lo[0] + (X / double(f.ss) - fr.pad) / fr.scale,
                     fr.hi[1] - (Y / double(f.ss) - fr.pad) / fr.scale, double(h)});
    }
  std::vector<double> best(pts.size(), 1e30);
  for (int n = 0; n < 12 && !pts.empty(); ++n) {
    size_t pick = 0;
    double far = -1;
    for (size_t i = 0; i < pts.size(); ++i)
      if (best[i] > far) far = best[i], pick = i;
    if (n > 0 && far < 384) break;
    const auto p = pts[pick];
    View v;
    v.name = "spot-" + std::to_string(n + 1);
    v.at[0] = p[0];
    v.at[1] = p[1];
    v.at[2] = p[2] + 25;
    v.yaw = best_yaw(p[0], p[1], v.at[2],
                     ge::core::libm::atan2(my - p[1], mx - p[0]) * 180 / 3.14159265358979, 180);
    v.pitch = 2;
    out.push_back(v);
    for (size_t i = 0; i < pts.size(); ++i)
      best[i] = std::min(best[i], ge::core::hypot(pts[i][0] - p[0], pts[i][1] - p[1]));
  }
  return out;
}

}  // namespace shooters_edge::labs::overview_lab
