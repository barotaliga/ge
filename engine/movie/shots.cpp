// The times worth a still, and the stills on one sheet (shots.hpp).
//
// ge:summary Times spread evenly or at each cut and camera move; stills drawn, shrunk and labelled
// ge:keywords movie stills contact-sheet times_of still scene_named
// ge:skill movie
// ge:test tests/movie_shots_test.cpp
#include "movie/shots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "movie/page.hpp"
#include "movie/words.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace ge::movie {
namespace {

constexpr int kGap = 10, kStrip = 46;
constexpr double kPageIn = 1.5;   // a page's titles are in by then, most often
constexpr double kInside = 0.05;  // a cut's picture is just after it, an end's just before

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

}  // namespace

Span span_of(const Plan& plan, int scene) {
  if (scene < 0 || size_t(scene) >= plan.scenes.size()) return {0, plan.seconds};
  const size_t n = size_t(scene) + 1;
  return {plan.scenes[size_t(scene)].from_s,
          n < plan.scenes.size() ? plan.scenes[n].from_s : plan.seconds};
}

int scene_at(const Plan& plan, double t) {
  int n = 0;
  while (size_t(n) + 1 < plan.scenes.size() && plan.scenes[size_t(n) + 1].from_s <= t) n++;
  return n;
}

std::vector<ShotsSpan> by_shots(const Plan& plan, Span span) {
  constexpr size_t kBusy = 6, kEach = 5;
  std::vector<size_t> in;
  for (size_t i = 0; i < plan.shots.size(); i++) {
    const double to = i + 1 < plan.shots.size() ? plan.shots[i + 1].from_s : plan.seconds;
    if (to > span.from_s && plan.shots[i].from_s < span.to_s) in.push_back(i);
  }
  std::vector<ShotsSpan> out;
  if (in.size() <= kBusy) return out;
  // As even as they go: seven are four and three, not five and two.
  const size_t parts = (in.size() + kEach - 1) / kEach;
  for (size_t p = 0; p < parts; p++) {
    const size_t a = in.size() * p / parts, b = in.size() * (p + 1) / parts;
    out.push_back({{std::max(span.from_s, plan.shots[in[a]].from_s),
                    b < in.size() ? plan.shots[in[b]].from_s : span.to_s},
                   static_cast<int>(in[a]) + 1,
                   static_cast<int>(in[b - 1]) + 1});
  }
  return out;
}

int scene_named(const Plan& plan, const std::string& word) {
  for (size_t i = 0; i < plan.scenes.size(); i++)
    if (lower(plan.scenes[i].name) == lower(word)) return static_cast<int>(i);
  char* end = nullptr;
  const long n = std::strtol(word.c_str(), &end, 10);
  if (word.empty() || *end || n < 1 || n > static_cast<long>(plan.scenes.size())) return -1;
  return static_cast<int>(n - 1);
}

std::vector<double> times_of(const Plan& plan, Span span, const Look& look) {
  std::vector<double> t;
  const double length = span.to_s - span.from_s;
  if (look.at == Look::At::evenly) {
    const int n = std::clamp(look.count, 1, static_cast<int>(kMostStills));
    for (int i = 0; i < n; i++) t.push_back(span.from_s + length * (i + 0.5) / n);
    return t;
  }
  for (size_t i = 0; i < plan.shots.size(); i++) {
    const Shot& s = plan.shots[i];
    const double from = std::max(s.from_s, span.from_s),
                 to = std::min(i + 1 < plan.shots.size() ? plan.shots[i + 1].from_s : plan.seconds,
                               span.to_s);
    if (to - from < kInside) continue;
    // What fades in from black, and a page's words, are seen a while after.
    double at = from + std::min(s.camera < 0 && s.eyes < 0 ? kPageIn : kInside, (to - from) / 2);
    while (at + 0.1 < (from + to) / 2 && moment_at(plan, at).fade > 0.1) at += 0.1;
    t.push_back(at);
    if (s.camera < 0) continue;
    for (const LensMove& m : plan.cameras[size_t(s.camera)].moves)
      if (m.to_s > from && m.to_s < to) t.push_back(m.to_s);
  }
  t.push_back(std::max(span.from_s, span.to_s - kInside));
  std::ranges::sort(t);
  // Two moves done together are one picture.
  const auto twice = std::ranges::unique(t, [](double a, double b) { return b - a < 0.2; });
  t.erase(twice.begin(), twice.end());
  if (t.size() <= kMostStills) return t;
  std::vector<double> fewer;
  for (size_t i = 0; i < kMostStills; i++) fewer.push_back(t[i * t.size() / kMostStills]);
  return fewer;
}

std::string where_text(const Plan& plan, double t) {
  const int n = scene_at(plan, t), minutes = static_cast<int>(t) / 60;
  char at[32];
  std::snprintf(at, sizeof at, "%d:%05.2f", minutes, t - 60 * minutes);
  if (plan.scenes.empty()) return at;
  return std::to_string(n + 1) + " " + plan.scenes[size_t(n)].name + "  " + at;
}

std::string camera_text(const Plan& plan, const Moment& m) {
  if (m.camera < 0 && m.eyes < 0) return "a page";
  if (m.camera < 0) return "the eyes of " + plan.actors[size_t(m.eyes)].name;
  return plan.cameras[size_t(m.camera)].name + ", " + std::to_string(std::lround(m.lens.mm)) +
         " mm";
}

bool still(const Plan& plan, double t, const FilmHooks& hooks, const Art* art, int width,
           int height, lab::Picture& out, std::string& error) {
  out = lab::create_picture(width, height, {0, 0, 0});
  if (!hooks.draw) {
    error = "the game drew no picture";
    return false;
  }
  ui::Image held;
  const Over over{true, art, &held};
  return drawn_before(plan, t, hooks, over, width, height, held, error) &&
         draw_moment(moment_at(plan, t), hooks, over, out, error);
}

Sheet::Sheet(const Plan& plan, const Art* art, std::vector<double> times, int columns, int width)
    : plan_(plan), art_(art), times_(std::move(times)), columns_(columns), width_(width) {
  const double shape = plan.script.picture > 0 ? plan.script.picture : kWindow;
  if (shape < 1) width_ = width_ * 5 / 8;  // no taller than it must be
  height_ = std::max(2, static_cast<int>(std::lround(width_ / shape)));
  columns_ = std::max(1, std::min(columns, static_cast<int>(times_.size())));
  const int rows = (static_cast<int>(times_.size()) + columns_ - 1) / columns_;
  sheet_ = lab::create_picture(columns_ * (width_ + kGap) + kGap,
                               rows * (height_ + kStrip + kGap) + kGap, {24, 25, 28});
}

bool Sheet::next(const FilmHooks& hooks, std::string& error) {
  if (finished()) return true;
  const double t = times_[next_];
  const Moment m = moment_at(plan_, t);
  lab::Picture big;
  // Drawn at twice the size: thin things stay whole when it is shrunk.
  // In a window as the film's own is, its bars cut away after: the lens is that window's.
  const int w2 = width_ * 2, h2 = height_ * 2;
  const int w = std::max(w2, static_cast<int>(std::lround(h2 * kWindow))),
            h = std::max(h2, static_cast<int>(std::lround(w2 / kWindow)));
  if (!still(plan_, t, hooks, art_, w, h, big, error)) return false;
  const Frame f = frame_of(plan_.script.picture, w, h);
  const int x0 = static_cast<int>(f.x), y0 = static_cast<int>(f.y);
  lab::Picture inside =
      lab::create_picture(static_cast<int>(f.w), static_cast<int>(f.h), {0, 0, 0});
  for (int r = 0; r < inside.height; r++)
    std::copy_n(big.rgba.begin() + std::ptrdiff_t{4} * ((y0 + r) * w + x0), 4 * inside.width,
                inside.rgba.begin() + std::ptrdiff_t{4} * r * inside.width);
  const lab::Picture small = lab::resized(inside, width_, height_);
  const int x = kGap + static_cast<int>(next_) % columns_ * (width_ + kGap);
  const int y = kGap + static_cast<int>(next_) / columns_ * (height_ + kStrip + kGap);
  for (int r = 0; r < height_; r++)
    std::copy_n(small.rgba.begin() + std::ptrdiff_t{4} * r * width_, 4 * width_,
                sheet_.rgba.begin() + std::ptrdiff_t{4} * ((y + r) * sheet_.width + x));
  ui::DrawList list;
  list.begin(width_, kStrip);
  list.rect({0, 0, float(width_), float(kStrip)}, {24 / 255.f, 25 / 255.f, 28 / 255.f, 1});
  list.text(ui::ui_font(), 19, 2, 19, where_text(plan_, t), {1, 1, 0.96f, 1}, ui::Align::left);
  list.text(ui::ui_font(), 16, 2, 38, camera_text(plan_, m), {0.7f, 0.72f, 0.76f, 1},
            ui::Align::left);
  ui::Image strip;
  strip.width = width_, strip.height = kStrip;
  strip.rgba.assign(size_t(4) * size_t(width_) * kStrip, 255);
  ui::render(list, strip);
  for (int r = 0; r < kStrip; r++)
    std::copy_n(strip.rgba.begin() + std::ptrdiff_t{4} * r * width_, 4 * width_,
                sheet_.rgba.begin() + std::ptrdiff_t{4} * ((y + height_ + r) * sheet_.width + x));
  next_++;
  return true;
}

}  // namespace ge::movie
