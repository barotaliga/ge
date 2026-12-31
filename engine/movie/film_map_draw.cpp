// The picture of film_map.hpp: the plan, the side under it, and beside them who, which cameras and
// what happened.
//
// Places on it are (x, y, up): the engine's x, its z, its height. Up the picture is +y.
//
// ge:summary Draws movie_map's picture: map, ways, time marks, camera wedges, side view, legend
// ge:keywords movie film_map draw plan side elevation wedge legend label placement halo ruler
// ge:skill movie debug
// ge:test tests/movie_film_map_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/film_map.hpp"
#include "movie/page.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace ge::movie {
namespace {

namespace lm = core::libm;
using ui::Color;
using ui::Vec2;

constexpr double kPlanW = 1480, kPlanH = 940;       // px, at most
constexpr double kSideMost = 400, kSideLeast = 90;  // px, the side's height
constexpr double kHeightMatters = 40;               // units up and down
constexpr float kLegend = 430, kEdge = 16, kHead = 64, kRuler = 26;
constexpr float kSmall = 17, kText = 19;
constexpr int kSlab = 9;      // px, a floor from the side
constexpr double kBody = 56;  // units, a head over its feet, about
constexpr size_t kBusy = 6;   // shots; past it their views fade
constexpr size_t kMostShots = 22, kMostEvents = 14, kMostNames = 14;

constexpr Color kGround{0.075f, 0.085f, 0.105f, 1};
constexpr Color kDark{0.03f, 0.035f, 0.045f, 1};
constexpr Color kWords{0.93f, 0.94f, 0.95f, 1};
constexpr Color kDim{0.62f, 0.66f, 0.71f, 1};
constexpr Color kGold{1.0f, 0.84f, 0.32f, 1};
constexpr Color kFlying{1.0f, 0.55f, 0.35f, 0.9f};
constexpr std::array<Color, 8> kPeople{{{0.35f, 0.75f, 1.0f, 1},
                                        {1.0f, 0.42f, 0.48f, 1},
                                        {0.45f, 0.9f, 0.5f, 1},
                                        {0.85f, 0.58f, 1.0f, 1},
                                        {0.3f, 0.9f, 0.85f, 1},
                                        {1.0f, 0.65f, 0.85f, 1},
                                        {0.75f, 0.85f, 0.35f, 1},
                                        {0.6f, 0.68f, 1.0f, 1}}};

// What a colour in a skin's name or an actor's `colours` looks like.
struct Worn {
  std::string_view word;
  Color color;
};
constexpr std::array<Worn, 7> kWorn{{{"red", kPeople[1]},
                                     {"blue", kPeople[0]},
                                     {"green", kPeople[2]},
                                     {"purple", kPeople[3]},
                                     {"cyan", kPeople[4]},
                                     {"pink", kPeople[5]},
                                     {"white", {0.95f, 0.95f, 0.95f, 1}}}};

bool alike(const Color& a, const Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// Everyone in the colour they wear, the rest in those left; the cameras and shots have their own.
std::vector<Color> colors_of(const std::vector<Route>& ways) {
  std::vector<Color> out(ways.size(), Color{0, 0, 0, 0});
  const auto taken = [&](const Color& c) {
    return std::ranges::any_of(out, [&](const Color& o) { return o.a > 0 && alike(o, c); });
  };
  for (size_t i = 0; i < ways.size(); i++)
    for (const Worn& k : kWorn)
      if (out[i].a == 0 && ways[i].wears.find(k.word) != std::string::npos && !taken(k.color))
        out[i] = k.color;
  size_t next = 0;
  for (size_t i = 0; i < ways.size(); i++) {
    if (out[i].a > 0) continue;
    if (ways[i].kind == Route::Kind::camera || ways[i].kind == Route::Kind::thing) continue;
    for (size_t k = 0; k < kPeople.size() && taken(kPeople[next % 8]); k++) next++;
    out[i] = kPeople[next++ % 8];
  }
  return out;
}

Color faded(Color c, float a) {
  c.a *= a;
  return c;
}

std::string clock(double t) {
  std::array<char, 32> out{};
  const int64_t tenths = std::llround(t * 10);
  const auto minutes = static_cast<long long>(tenths / 600);
  if (tenths % 10 == 0)
    std::snprintf(out.data(), out.size(), "%lld:%02lld", minutes,
                  static_cast<long long>(tenths / 10 % 60));
  else
    std::snprintf(out.data(), out.size(), "%lld:%02lld.%lld", minutes,
                  static_cast<long long>(tenths / 10 % 60), static_cast<long long>(tenths % 10));
  return out.data();
}

struct Spot {
  double x = 0, y = 0, z = 0;
};
Spot spot(const Vec3& e) { return {e.x, e.z, e.y}; }

struct Bounds {
  double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
  void add(const Spot& p) {
    const double at[3] = {p.x, p.y, p.z};
    for (int q = 0; q < 3; q++) lo[q] = std::min(lo[q], at[q]), hi[q] = std::max(hi[q], at[q]);
  }
  double size(int q) const { return hi[q] - lo[q]; }
};

// A width or a height that is too little for the other grown, both ways alike.
void widen(Bounds& b, int q, double least) {
  const double more = (least - b.size(q)) / 2;
  if (more > 0) b.lo[q] -= more, b.hi[q] += more;
}

double round_step(double least) {
  double step = 16;
  while (step < least) step *= 2;
  return step;
}

// Labels find a free place round their point, or are left out.
class Labels {
 public:
  explicit Labels(ui::DrawList& list) : list_(list) {}
  void within(ui::Rect r) { in_ = r; }
  void keep_off(ui::Rect r) { taken_.push_back(r); }

  bool put(Vec2 at, const std::string& text, Color ink, Color ground, float size = kSmall) {
    const float w = ui::ui_font().advance(text, size) + 10, h = size + 5;
    constexpr std::array<Vec2, 8> kRound{
        {{1, -1}, {1, 1}, {-1, -1}, {-1, 1}, {0, -1}, {0, 1}, {1, 0}, {-1, 0}}};
    for (const float away : {7.0f, 18.0f, 32.0f, 50.0f})
      for (const Vec2 d : kRound) {
        const ui::Rect r{at.x + d.x * away +
                             (d.x > 0   ? 0
                              : d.x < 0 ? -w
                                        : -w / 2),
                         at.y + d.y * away +
                             (d.y > 0   ? 0
                              : d.y < 0 ? -h
                                        : -h / 2),
                         w, h};
        if (r.x < in_.x || r.y < in_.y || r.right() > in_.right() || r.bottom() > in_.bottom())
          continue;
        if (std::ranges::any_of(taken_, [&](const ui::Rect& o) {
              return r.x < o.right() + 2 && o.x < r.right() + 2 && r.y < o.bottom() + 2 &&
                     o.y < r.bottom() + 2;
            }))
          continue;
        if (away > 10)
          list_.line(at, {std::clamp(at.x, r.x, r.right()), std::clamp(at.y, r.y, r.bottom())},
                     1.4f, faded(ground.a > 0.9f ? ground : ink, 0.8f));
        list_.rect(r, ground, 4);
        list_.text(ui::ui_font(), size, r.x + 5, r.y + size * 0.98f, text, ink);
        taken_.push_back(r);
        return true;
      }
    return false;
  }

 private:
  ui::DrawList& list_;
  ui::Rect in_;
  std::vector<ui::Rect> taken_;
};

const Route::Dot* dot_at(const Route& w, double t) {
  const auto at = std::ranges::lower_bound(w.dots, t - 1e-6, {}, &Route::Dot::t);
  return at != w.dots.end() && at->t < t + 0.05 ? &*at : nullptr;
}

double strayed(const Route& w) {
  double far = 0;
  for (const Route::Dot& d : w.dots)
    far = std::max(far, core::hypot3(d.at.x - w.dots[0].at.x, d.at.y - w.dots[0].at.y,
                                     d.at.z - w.dots[0].at.z));
  return far;
}

}  // namespace

// One picture being made. The plan and the side are the same drawing through two mappings.
class FilmMap::Drawing {
 public:
  Drawing(const FilmMap& film, Level& level) : film_(film), level_(level), labels_(list_) {}

  void run() {
    colors_ = colors_of(level_.ways);
    frame();
    lay_out();
    picture_ = ui::make_image(width_, height_, kGround);
    ground();
    list_.begin(width_, height_);
    list_.text(ui::ui_font(), 30, kEdge, 42, film_.title_, kWords);
    const std::string when = clock(film_.span_.from_s) + " to " + clock(film_.span_.to_s) +
                             (level_.map.empty() ? "" : "   map " + level_.map);
    list_.text(ui::ui_font(), kText, plan_.right(), 42, when, kDim, ui::Align::right);
    view(plan_, false);
    if (has_side_) view(side_, true);
    legend();
    ui::render(list_, picture_);
    level_.picture.width = width_, level_.picture.height = height_;
    level_.picture.rgba = std::move(picture_.rgba);
  }

 private:
  // What of the map is shown.
  void frame() {
    const bool led = std::ranges::any_of(
        level_.ways, [](const Route& w) { return w.kind == Route::Kind::cast && !w.dots.empty(); });
    for (const Route& w : level_.ways) {
      if (w.kind == Route::Kind::thing || (w.kind == Route::Kind::other && led)) continue;
      for (const Route::Dot& d : w.dots) all_.add(spot(d.at));
    }
    for (const Mark& m : level_.marks) all_.add(spot(m.at));
    if (all_.size(0) < 0) all_.add({});
    turned_ = lies_north(led);
    has_side_ = all_.size(2) > kHeightMatters;
    const double margin = std::max(96.0, 0.1 * std::max(all_.size(0), all_.size(1)));
    for (int q = 0; q < 2; q++) all_.lo[q] -= margin, all_.hi[q] += margin;
    all_.lo[2] -= 48, all_.hi[2] += kBody + 24;
    widen(all_, 0, 420), widen(all_, 1, 300);
    widen(all_, 0, all_.size(1) * 1.0);
    widen(all_, 1, all_.size(0) * 0.42);
  }

  // Whether the side view is seen from the east: it lies along the way people go in the air, or
  // when nobody does, along the way they go. The cameras have no say.
  bool lies_north(bool led) const {
    constexpr double kRises = 1.0;  // units a picture up or down
    Bounds air, ground;
    for (const Route& w : level_.ways) {
      if (w.kind != (led ? Route::Kind::cast : Route::Kind::other)) continue;
      for (size_t i = 0; i < w.dots.size(); i++) {
        ground.add(spot(w.dots[i].at));
        if (i > 0 && w.dots[i].joined && std::fabs(w.dots[i].at.y - w.dots[i - 1].at.y) > kRises)
          air.add(spot(w.dots[i].at));
      }
    }
    const double most = std::max(air.size(0), air.size(1));
    const Bounds& b = most > kHeightMatters ? air : ground.size(0) >= 0 ? ground : all_;
    return b.size(1) > b.size(0) * 1.15;
  }

  void lay_out() {
    scale_ = std::min(kPlanW / all_.size(0), kPlanH / all_.size(1));
    plan_ = {kEdge + kRuler, kHead + kRuler, float(all_.size(0) * scale_),
             float(all_.size(1) * scale_)};
    float bottom = plan_.bottom();
    along_ = all_;
    if (has_side_) {
      const int u = turned_ ? 1 : 0;
      side_scale_ = std::min(double(plan_.w) / all_.size(u), kSideMost / all_.size(2));
      widen(along_, u, plan_.w / side_scale_);
      widen(along_, 2, kSideLeast / side_scale_);
      side_ = {plan_.x, bottom + 40, plan_.w, float(along_.size(2) * side_scale_)};
      bottom = side_.bottom();
    }
    size_t lines = 5 +
                   std::min(kMostNames + 1, count(Route::Kind::cast) + count(Route::Kind::other)) +
                   std::min(kMostShots + 1, count(Route::Kind::camera));
    if (!level_.events.empty()) lines += 2 + std::min(kMostEvents + 1, level_.events.size());
    width_ = static_cast<int>(plan_.right() + kLegend + 2 * kEdge);
    height_ = static_cast<int>(std::max(bottom + kEdge, kHead + kRuler + float(lines) * 27 + 60));
  }

  size_t count(Route::Kind k) const {
    return size_t(std::ranges::count_if(level_.ways, [&](const Route& w) { return w.kind == k; }));
  }

  Vec2 at(const Spot& p, bool side) const {
    if (!side)
      return {plan_.x + float((p.x - all_.lo[0]) * scale_),
              plan_.y + float((all_.hi[1] - p.y) * scale_)};
    const double u = turned_ ? p.y - along_.lo[1] : p.x - along_.lo[0];
    return {side_.x + float(u * side_scale_), side_.y + float((along_.hi[2] - p.z) * side_scale_)};
  }

  // The map itself, pixel by pixel.
  void ground() {
    overview::Picture level;
    MapAsk ask;
    ask.footage = level_.footage;
    for (int q = 0; q < 3; q++) ask.lo[q] = all_.lo[q], ask.hi[q] = all_.hi[q];
    ask.hi[2] = std::max(ask.hi[2], heads() + 40);
    ask.px = static_cast<int>(std::max(plan_.w, plan_.h));
    const bool drawn = film_.above_ && film_.above_(ask, level) && !level.image.empty();
    const auto put = [&](int x, int y, const Color& c) {
      if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
      uint8_t* o = &picture_.rgba[(size_t(y) * size_t(width_) + size_t(x)) * 4];
      const float rgb[3] = {c.r, c.g, c.b};
      for (int q = 0; q < 3; q++)
        o[q] = static_cast<uint8_t>(std::lround(std::clamp(rgb[q], 0.0f, 1.0f) * 255));
    };
    const auto fill = [&](const ui::Rect& r) {
      for (int y = int(r.y); y < int(r.bottom()); y++)
        for (int x = int(r.x); x < int(r.right()); x++) put(x, y, {0.055f, 0.07f, 0.1f, 1});
    };
    fill(plan_);
    if (has_side_) fill(side_);
    if (!drawn) return;
    const overview::Frame& fr = level.frame;
    for (int y = int(plan_.y); y < int(plan_.bottom()); y++)
      for (int x = int(plan_.x); x < int(plan_.right()); x++) {
        const float px = fr.px(all_.lo[0] + (x + 0.5 - plan_.x) / scale_),
                    py = fr.py(all_.hi[1] - (y + 0.5 - plan_.y) / scale_);
        if (px < 0 || py < 0 || px >= float(fr.width) || py >= float(fr.height)) continue;
        Color c = ui::sample(level.image, px, py);
        if (!level.liquid.image.empty()) {
          const Color l = ui::sample(level.liquid.image, px, py);
          c = {c.r + (l.r - c.r) * l.a, c.g + (l.g - c.g) * l.a, c.b + (l.b - c.b) * l.a, 1};
        }
        // Greyer and darker, for the lines over it.
        const float grey = (c.r + c.g + c.b) / 3;
        const auto calm = [&](float v) { return (v + (grey - v) * 0.45f) * 0.72f + 0.02f; };
        put(x, y, {calm(c.r), calm(c.g), calm(c.b), 1});
      }
    if (has_side_) floors_aside(level, put);
  }

  // The floors from the side: every one of the part as a slab under its height, the far ones first
  // and the darkest.
  template <class Put>
  void floors_aside(const overview::Picture& level, const Put& put) {
    const overview::Frame& fr = level.frame;
    if (level.roof.size() < size_t(fr.width) * size_t(fr.height)) return;
    const double step = 0.6 / side_scale_;
    const int v = turned_ ? 0 : 1, u = 1 - v;
    // From the south the far ones are north; from the east, west.
    const double from = turned_ ? all_.lo[0] : all_.hi[1], way = turned_ ? 1 : -1;
    const double deep = all_.size(v), rows = std::min(700.0, deep * fr.scale);
    const int steps = static_cast<int>(std::ceil((along_.hi[u] - along_.lo[u]) / step));
    for (int r = 0; r < rows; r++) {
      const double depth = from + way * deep * (r + 0.5) / rows, near = (r + 0.5) / rows;
      for (int i = 0; i < steps; i++) {
        const double a = along_.lo[u] + i * step;
        const double x = turned_ ? depth : a, y = turned_ ? a : depth;
        const int px = int(std::floor(fr.px(x))), py = int(std::floor(fr.py(y)));
        if (px < 0 || py < 0 || px >= fr.width || py >= fr.height) continue;
        const float h = level.roof[size_t(py) * size_t(fr.width) + size_t(px)];
        if (h <= overview::kNone || h < along_.lo[2] || h > along_.hi[2]) continue;
        const Vec2 p = at({x, y, h}, true);
        const auto c = static_cast<float>(0.2 + 0.2 * near);
        const int bottom = static_cast<int>(side_.bottom()) - 1;
        for (int k = 0; k < kSlab && int(p.y) + k <= bottom; k++) {
          const float d = k < 2 ? c : c * 0.62f * (1 - 0.5f * float(k) / kSlab);
          put(int(p.x), int(p.y) + k, {d, d * 1.04f, d * 1.12f, 1});
        }
      }
    }
  }

  double heads() const { return all_.hi[2]; }

  // Lines at round places with their numbers, along two edges.
  void ruler(const ui::Rect& r, bool side) {
    const Bounds& b = side ? along_ : all_;
    const double k = side ? side_scale_ : scale_;
    const int across = side && turned_ ? 1 : 0, up = side ? 2 : 1;
    const auto lines = [&](int q, bool upright) {
      const double step = round_step((upright ? 90 : 46) / k);
      const int first = static_cast<int>(std::ceil(b.lo[q] / step));
      for (int i = first; i * step <= b.hi[q]; i++) {
        const double v = i * step;
        const std::string number = std::to_string(std::lround(v));
        if (upright) {
          const float x = r.x + float((v - b.lo[q]) * k);
          list_.line({x, r.y}, {x, r.bottom()}, 1, faded(kWords, 0.07f));
          if (!side || turned_ || scale_ != side_scale_)
            list_.text(ui::ui_font(), 14, x, r.y - 7, number, kDim, ui::Align::center);
        } else {
          const float y = r.y + float((b.hi[q] - v) * k);
          list_.line({r.x, y}, {r.right(), y}, 1, faded(kWords, 0.07f));
          list_.text(ui::ui_font(), 14, r.x - 5, y + 5, number, kDim, ui::Align::right);
        }
      }
    };
    lines(across, true);
    lines(up, false);
    const bool z_up = film_.plan_.stage.axes == Axes::z_up;
    const char* depth = z_up ? "y" : "z";
    std::string says =
        side ? std::string("From the side, ") + (turned_ ? depth : "x") + " to the right, height up"
             : std::string("From above, x to the right, ") + depth + " up";
    list_.text(ui::ui_font(), 14, r.x + 8, r.bottom() - 8, says, kDim);
    labels_.keep_off({r.x, r.bottom() - 24, 300, 24});
  }

  void view(const ui::Rect& r, bool side) {
    ruler(r, side);
    labels_.within(r);
    list_.push_clip(r);
    const std::vector<double> marks = mark_times(film_.span_);
    for (const Route& w : level_.ways)
      if (w.kind == Route::Kind::camera) looks(w, marks, side);
    // Every rim first, and the later the thinner: where two go the same way, both are seen.
    int person = 0;
    for (const bool rim : {true, false}) {
      person = 0;
      for (size_t i = 0; i < level_.ways.size(); i++) {
        const Route& w = level_.ways[i];
        if (w.kind == Route::Kind::thing) line(w, side, kFlying, 1.6f, rim);
        if (w.kind == Route::Kind::other) line(w, side, faded(colors_[i], 0.55f), 2, rim);
        if (w.kind == Route::Kind::cast) {
          const float width = person == 0 ? 7 : person == 1 ? 3.5f : 2.5f;
          line(w, side, colors_[i], width, rim);
          person++;
        }
      }
    }
    for (const bool rim : {true, false})
      for (const Route& w : level_.ways)
        if (w.kind == Route::Kind::camera)
          line(w, side, kGold, w.name.starts_with("eyes") ? 1.4f : 3, rim);
    for (const Mark& m : level_.marks) burst(at(spot(m.at), side));

    // The words last, the ones that matter most first.
    for (size_t i = 0; i < level_.ways.size(); i++) {
      const Route& w = level_.ways[i];
      if (w.kind != Route::Kind::cast && w.kind != Route::Kind::other) continue;
      const Color c = colors_[i];
      if (w.dots.empty() ||
          !r.contains(at(spot(w.dots[0].at), side).x, at(spot(w.dots[0].at), side).y))
        continue;
      const bool cast = w.kind == Route::Kind::cast;
      const Vec2 from = at(spot(w.dots[0].at), side);
      list_.arc(from, cast ? 8.0f : 5.0f, 2.5f, 0, float(core::kTau),
                ui::solid(cast ? c : faded(c, 0.7f)));
      labels_.put(from, w.name, cast ? kDark : c, cast ? c : faded(kDark, 0.75f));
    }
    for (const Route& w : level_.ways)
      if (w.kind == Route::Kind::camera && !w.dots.empty())
        labels_.put(at(spot(w.dots[0].at), side), std::to_string(w.shot + 1), kDark, kGold);
    for (const Mark& m : level_.marks)
      labels_.put(at(spot(m.at), side), m.name + " " + clock(m.t), kFlying, faded(kDark, 0.75f),
                  15);
    for (size_t i = 0; i < level_.ways.size(); i++) {
      const Route& w = level_.ways[i];
      const Color c = w.kind == Route::Kind::camera ? kGold : colors_[i];
      if ((w.kind != Route::Kind::cast && w.kind != Route::Kind::camera) || strayed(w) < 24)
        continue;
      if (w.kind == Route::Kind::camera && w.name.starts_with("eyes")) continue;
      for (const double t : marks) times(w, t, side, c);
      arrow(w, side, c);
    }
    list_.pop_clip();
  }

  void line(const Route& w, bool side, Color c, float width, bool rim) {
    if (rim && width < 2) return;
    Vec2 last;
    for (size_t i = 0; i < w.dots.size(); i++) {
      const Vec2 p = at(spot(w.dots[i].at), side);
      const bool end = i + 1 == w.dots.size() || !w.dots[i + 1].joined;
      if (i == 0 || !w.dots[i].joined) {
        last = p;
        continue;
      }
      if (!end && core::hypot(p.x - last.x, p.y - last.y) < 2.5) continue;
      list_.line(last, p, rim ? width + 3 : width, rim ? faded(kDark, 0.8f * c.a) : c);
      last = p;
    }
  }

  // Where a camera looks and how much it sees, at its first and last picture and at each mark.
  void looks(const Route& w, const std::vector<double>& marks, bool side) {
    if (w.dots.empty()) return;
    std::vector<const Route::Dot*> at_{&w.dots.front()};
    // Many shots in one picture: each is seen by where it begins, fainter and shorter.
    const bool busy = count(Route::Kind::camera) > kBusy;
    const float faint = busy ? 0.55f : 1;
    if (!busy && (strayed(w) > 24 || turned_round(w)))
      for (const double t : marks)
        if (const Route::Dot* d = dot_at(w, t); d && d != at_.back()) at_.push_back(d);
    if (!busy && at_.back() != &w.dots.back()) at_.push_back(&w.dots.back());
    const double reach = (busy ? 0.11 : 0.2) * std::max(all_.size(0), all_.size(1));
    for (const Route::Dot* d : at_) {
      const Vec3 f = camera::look_forward(d->yaw, d->pitch);
      double far = reach;
      if (film_.plan_.stage.clear) {
        const Vec3 to{d->at.x + f.x * reach, d->at.y + f.y * reach, d->at.z + f.z * reach};
        far = std::max(24.0, reach * film_.plan_.stage.clear(d->at, to, level_.footage));
      }
      const double half_v = d->fov_y / 2, half_h = lm::atan(lm::tan(half_v) * kWindow);
      std::array<Vec2, 3> fan{at(spot(d->at), side)};
      for (int k = 0; k < 2; k++) {
        const double off = k == 0 ? -1 : 1;
        const Vec3 e = side ? camera::look_forward(d->yaw, d->pitch + off * half_v)
                            : camera::look_forward(d->yaw + off * half_h, d->pitch);
        fan[size_t(k) + 1] =
            at(spot({d->at.x + e.x * far, d->at.y + e.y * far, d->at.z + e.z * far}), side);
      }
      const bool first = d == at_.front();
      list_.polygon(fan, ui::solid(faded(kGold, (first ? 0.2f : 0.1f) * faint)));
      for (int k = 1; k < 3; k++)
        list_.line(fan[0], fan[size_t(k)], 1.2f, faded(kGold, first ? 0.75f : 0.4f));
    }
  }
  static bool turned_round(const Route& w) {
    return std::ranges::any_of(w.dots, [&](const Route::Dot& d) {
      return std::fabs(core::angle_diff(w.dots[0].yaw, d.yaw)) > 0.1;
    });
  }

  void burst(Vec2 p) {
    for (int k = 0; k < 8; k++) {
      const double a = k * core::kTau / 8, r = k % 2 ? 6 : 11;
      list_.line(p, {p.x + float(r * lm::sin(a)), p.y + float(r * lm::cos(a))}, 2, kFlying);
    }
  }

  void times(const Route& w, double t, bool side, Color c) {
    const Route::Dot* d = dot_at(w, t);
    if (!d || d == &w.dots.front()) return;
    const Vec2 p = at(spot(d->at), side);
    if (!labels_.put(p, clock(t), c, faded(kDark, 0.78f), 15)) return;
    list_.arc(p, 2.5f, 5, 0, float(core::kTau), ui::solid(kDark));
    list_.arc(p, 1.75f, 3.5f, 0, float(core::kTau), ui::solid(c));
  }

  void arrow(const Route& w, bool side, Color c) {
    const Vec2 tip = at(spot(w.dots.back().at), side);
    for (size_t i = w.dots.size(); i-- > 0;) {
      const Vec2 p = at(spot(w.dots[i].at), side);
      const float dx = tip.x - p.x, dy = tip.y - p.y, far = static_cast<float>(core::hypot(dx, dy));
      if (far > 8) {
        const float ux = dx / far, uy = dy / far;
        const std::array<Vec2, 3> head{{{tip.x + ux * 9, tip.y + uy * 9},
                                        {tip.x - ux * 5 - uy * 8, tip.y - uy * 5 + ux * 8},
                                        {tip.x - ux * 5 + uy * 8, tip.y - uy * 5 - ux * 8}}};
        list_.polygon(head, ui::solid(c));
        return;
      }
      if (!w.dots[i].joined) return;
    }
  }

  void legend() {
    const float x = plan_.right() + kEdge + 8;
    float y = kHead + kRuler + 14;
    const auto head = [&](const char* says) {
      list_.text(ui::ui_font(), kText, x, y, says, kDim);
      y += 28;
    };
    const auto row = [&](Color c, const std::string& key, const std::string& says) {
      const float w = key.empty() ? 22 : std::max(22.0f, ui::ui_font().advance(key, kSmall) + 10);
      if (key.empty())
        list_.line({x + 3, y - 6}, {x + 18, y - 6}, 4, c);
      else
        list_.rect({x, y - 17, w, 22}, c, 4),
            list_.text(ui::ui_font(), kSmall, x + 5, y, key, kDark);
      const float room = kLegend - w - 24;
      const size_t fits = ui::ui_font().fit(says, kText, room);
      list_.text(ui::ui_font(), kText, x + w + 8, y,
                 fits < says.size()
                     ? says.substr(0, ui::ui_font().fit(says, kText, room - 14)) + "..."
                     : says,
                 kWords);
      y += 27;
    };
    const auto more = [&](size_t n) {
      list_.text(ui::ui_font(), kSmall, x + 30, y, "and " + std::to_string(n) + " more", kDim);
      y += 27;
    };

    size_t n = 0;
    head("Who goes where");
    for (size_t i = 0; i < level_.ways.size(); i++) {
      const Route& w = level_.ways[i];
      if (w.kind != Route::Kind::cast && w.kind != Route::Kind::other) continue;
      const Color c = colors_[i];
      if (++n > kMostNames) continue;
      const Spot a = spot(w.dots.front().at);
      row(w.kind == Route::Kind::cast ? c : faded(c, 0.55f), "",
          w.name + (strayed(w) < 24 ? ", stays at " : ", from ") +
              std::to_string(std::lround(a.x)) + " " + place(a));
    }
    if (n > kMostNames) more(n - kMostNames);
    if (count(Route::Kind::thing) > 0) row(kFlying, "", "shots and what else moves");
    y += 12;
    head("The camera, shot by shot");
    n = 0;
    for (const Route& w : level_.ways) {
      if (w.kind != Route::Kind::camera || w.dots.empty() || ++n > kMostShots) continue;
      const auto [least, most] = std::ranges::minmax(w.dots, {}, &Route::Dot::mm);
      std::string mm = std::to_string(std::lround(w.dots.front().mm));
      if (most.mm - least.mm > 1) mm += " to " + std::to_string(std::lround(w.dots.back().mm));
      row(kGold, std::to_string(w.shot + 1),
          w.name + "  " + clock(w.dots.front().t) + " to " + clock(w.dots.back().t) + "  " + mm +
              " mm");
    }
    if (n > kMostShots) more(n - kMostShots);
    if (level_.events.empty()) return;
    y += 12;
    head("In the recording");
    n = 0;
    for (const Told& e : level_.events)
      if (++n <= kMostEvents) row(kDim, clock(e.t), e.what);
    if (n > kMostEvents) more(n - kMostEvents);
  }
  // The rest of a place as the film's file writes it.
  std::string place(const Spot& p) const {
    const std::string y = std::to_string(std::lround(p.y)), z = std::to_string(std::lround(p.z));
    return film_.plan_.stage.axes == Axes::z_up ? y + " " + z : z + " " + y;
  }

  const FilmMap& film_;
  Level& level_;
  std::vector<Color> colors_;  // of each way
  Bounds all_, along_;         // the plan's, and the side's as wide as its picture
  bool turned_ = false, has_side_ = false;
  double scale_ = 1, side_scale_ = 1;
  ui::Rect plan_, side_;
  int width_ = 0, height_ = 0;
  ui::Image picture_;
  ui::DrawList list_;
  Labels labels_;
};

void FilmMap::draw(Level& level) const { Drawing(*this, level).run(); }

}  // namespace ge::movie
