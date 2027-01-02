// Pages, titles and transitions at a time (page.hpp).
//
// ge:summary Where a page's figures stand, titles slide, fade and roll, scenes dissolve and wipe
// ge:keywords movie page_place flat_at join_at page_pose title transition
// ge:skill movie
// ge:test tests/movie_page_test.cpp
#include "movie/page.hpp"

#include <algorithm>

#include "capture/phone.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

constexpr double kPageTan = 0.2;  // of half the page's height: a long lens, so nobody bulges
constexpr double kEyesToTop = 1.1;
constexpr double kPropTall = 32;

double eased(double from, double to, double t) {
  const double u = to > from ? core::clamp((t - from) / (to - from), 0, 1) : (t >= from ? 1 : 0);
  return u * u * (3 - 2 * u);
}

double tall(const Plan& plan, const ActorTrack& a) {
  double h = 0;
  if (plan.stage.tall) h = plan.stage.tall(a.who->figure, a.who->model);
  if (!(h > 0)) h = a.figure && a.figure->eyes > 0 ? a.figure->eyes * kEyesToTop : kPropTall;
  return h * a.who->scale;
}

// How far in it is: 1 is there, 0 not yet or gone.
void go(Flat& f, Way way, double in) {
  const auto is = [way](Way w) { return way == w ? 1.0 : 0.0; };
  const double off = 1 - in;
  f.dx += off * (is(Way::sliding_left) - is(Way::sliding_right));
  f.dy += off * (is(Way::sliding_up) - is(Way::sliding_down));
  if (way == Way::fading || way == Way::growing) f.alpha *= in;
  if (way == Way::growing) f.scale *= 0.6 + 0.4 * in;
  if (way == Way::typing) f.letters = std::min(f.letters, in);
}

}  // namespace

camera::Pose page_pose() {
  camera::Pose p;
  p.eye = {0, 0, 0};
  p.yaw = p.pitch = p.roll = 0;
  p.fov_y = 2 * core::libm::atan(kPageTan);
  return p;
}

Vec3 page_place(const Plan& plan, const ActorTrack& a, const Posed& p) {
  // The bars take from the picture's height, so a share of the picture is less of the lens.
  const double shape = plan.script.picture > 0 ? plan.script.picture : kWindow;
  const double half = kPageTan * std::min(1.0, kWindow / shape);
  // Upright, a share of the height is of what was the height: now the width (words.hpp).
  const bool up = plan.script.upright;
  const double size = up ? p.size * capture::kPhoneShape : p.size;
  const double y = up ? capture::clear_y(p.y) : p.y;
  const double height = tall(plan, a), off = height / (2 * half * size);
  return {(p.x - 0.5) * 2 * half * shape * off, (0.5 - y) * 2 * half * off - height / 2, off};
}

Flat flat_at(const Block& b, double t) {
  Flat f;
  f.block = &b;
  if (b.what->rolls) {
    // From under the picture to over it: words.hpp knows how tall it all is.
    f.dy = (t - b.from_s) / (b.to_s - b.from_s);
    return f;
  }
  if (b.in_s > 0) {
    // Typed letters come at one pace.
    const double in = b.what->comes == Way::typing ? core::clamp((t - b.from_s) / b.in_s, 0, 1)
                                                   : eased(b.from_s, b.from_s + b.in_s, t);
    go(f, b.what->comes, in);
  }
  if (b.out_s > 0 && t > b.to_s - b.out_s) {
    // It goes on the way its word says: `goes sliding left` leaves to the left.
    Flat gone;
    go(gone, b.what->goes, 1 - eased(b.to_s - b.out_s, b.to_s, t));
    f.alpha *= gone.alpha, f.scale *= gone.scale;
    f.dx -= gone.dx, f.dy -= gone.dy;
    f.letters = std::min(f.letters, gone.letters);
  }
  return f;
}

void join_at(const Plan& plan, double t, Moment& m) {
  for (const Join& j : plan.joins) {
    if (j.at_s - j.seconds > t) break;
    const double after = t - j.at_s;
    switch (j.turn) {
      case Turn::cut:
        break;
      case Turn::black:
      case Turn::white: {
        // Half of it before the scene begins, half after.
        const double off = (after < 0 ? -after : after) / (j.seconds / 2);
        double& veil = j.turn == Turn::black ? m.fade : m.white;
        if (off < 1) veil = std::max(veil, 1 - off), m.join.turn = j.turn;
        break;
      }
      case Turn::flash:
        if (after >= 0 && after < j.seconds) {
          const double left = 1 - after / j.seconds;
          m.white = std::max(m.white, left * left);
          m.join.turn = j.turn;
        }
        break;
      default:
        if (after >= 0 && after < j.seconds) {
          const double u = after / j.seconds;
          const bool even = j.turn == Turn::dissolve || j.turn == Turn::melt;
          m.join = {j.turn, even ? u : u * u * (3 - 2 * u)};
        }
        break;
    }
  }
}

}  // namespace ge::movie
