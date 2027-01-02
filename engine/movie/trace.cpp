// The camera and the models in numbers, and what looks wrong in them (trace.hpp).
//
// ge:summary Trace: rows a picture, and shakes, leaps, slides, skips, people who never turn
// ge:keywords movie trace fault jerk shake second-difference in_wall slides flickers runs-backwards
// ge:skill movie debug
// ge:test tests/movie_trace_test.cpp
#include "movie/trace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "capture/phone.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/hits.hpp"
#include "movie/lens.hpp"

namespace ge::movie {
namespace {

// What a viewer sees, for one picture of `kTraceRate` a second.
constexpr double kDt = 1.0 / kTraceRate;
// A camera's change of step (units) and of turn (degrees), more than in the pictures round it.
constexpr double kJerk = 0.8, kJerkTurn = 0.3;
constexpr double kWhip = 400 * kDt;   // faster round, nothing is seen, degrees
constexpr double kLeap = 2500 * kDt;  // farther, nobody ran there
constexpr double kSlide = 100 * kDt;  // over the ground, units
constexpr int kStill = 18;            // pictures on one frame before it slides
constexpr double kCut = 0.1;          // the recording jumped farther than this, s: a cut
constexpr int kGone = 4;              // away for no longer: it flickered
constexpr int kSkip = 3;              // frames of an animation left out
constexpr double kApart = 0.5;        // faults nearer in time than this are one, s
constexpr double kPressed = 0.25;     // of its distance is all the walls leave a camera
constexpr double kStray = 3;          // a tail's move against its missile, units
constexpr double kSwing = 15;         // a tail's turn, degrees
constexpr double kStall = 0.35;       // of the steps round it: a missile that stood still
constexpr double kHidden = 1;         // behind a wall for so long is no passing post, s
constexpr size_t kMostTold = 40;

constexpr double degrees(double r) { return r * 180 / core::kPi; }
Vec3 less(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double half_of(const camera::Pose& p) { return core::libm::tan(p.fov_y / 2); }
double size(const Vec3& v) { return core::hypot3(v.x, v.y, v.z); }

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 300> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}
std::string clock(double t) {
  const int minutes = static_cast<int>(t) / 60;
  return words("%d:%05.2f", minutes, t - 60 * minutes);
}

// Whether the film put them somewhere else since the picture before this one.
bool put(const ActorTrack& a, double t) {
  return std::ranges::any_of(a.leaps,
                             [&](const Leap& l) { return l.at_s <= t && l.at_s > t - kDt - 1e-6; });
}

}  // namespace

Trace::Trace(const Plan& plan, double from_s, double to_s, DrawnAt drawn)
    : plan_(plan), drawn_(std::move(drawn)) {
  const double end = plan.seconds - 1e-6;  // the last picture is the film's, not the one after
  first_ = next_ = static_cast<int64_t>(std::ceil(core::clamp(from_s, 0, end) * kTraceRate));
  last_ = static_cast<int64_t>(std::floor(core::clamp(to_s, 0, end) * kTraceRate));
}

// Something the film says now that begins or ends at once: a jerk there is meant.
bool Trace::asked(const Moment& m) const {
  if (m.camera < 0) return true;  // someone's own eyes
  constexpr double kNear = 3.5 * kDt;
  return std::ranges::any_of(plan_.cameras[size_t(m.camera)].moves, [&](const LensMove& x) {
    return x.ease != Ease::gentle &&
           (std::fabs(m.t - x.from_s) < kNear || std::fabs(m.t - x.to_s) < kNear);
  });
}

bool Trace::in_wall(const Moment& m) const {
  const Vec3& eye = m.steady.eye;
  if (!plan_.stage.clear) return false;
  for (const Vec3& way : {Vec3{0, 4, 0}, Vec3{0, -4, 0}, Vec3{4, 0, 0}, Vec3{-4, 0, 0}}) {
    const Vec3 to{eye.x + way.x, eye.y + way.y, eye.z + way.z};
    if (plan_.stage.clear(eye, to, m.source.footage) > 0.01) return false;
  }
  return true;
}

void Trace::fault(const char* kind, const std::string& who, double t, double most, double turn,
                  const std::string& more) {
  for (size_t i = faults_.size(); i-- > 0;) {
    Going& g = faults_[i];
    if (std::string_view(g.kind) != kind || g.fault.who != who) continue;
    if (t - g.fault.to_s > kApart) break;
    g.fault.to_s = t;
    g.count++;
    g.most = std::max(g.most, most), g.turn = std::max(g.turn, turn);
    return;
  }
  faults_.push_back({kind, {t, t, who, more}, 1, most, turn});
}

void Trace::row(const Moment& m, const char* kind, const std::string& name, const Vec3& pos,
                double yaw, double pitch, double roll, const Vec3& step, double turn, double change,
                const std::string& rest) {
  const Axes axes = plan_.stage.axes;
  const Vec3 at = to_file(axes, pos);
  rows_ += words("%.3f\t%.3f\t%d\t%s\t", m.t, m.source.at_s, m.shot + 1, kind) + name +
           words("\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t", at.x, at.y, at.z,
                 degrees_of(axes, yaw), degrees(pitch), degrees(roll), size(step), degrees(turn),
                 change) +
           rest + "\n";
}

void Trace::camera(const Moment& m) {
  if (m.camera < 0 && m.eyes < 0) return void(lens_ = {});  // a page has none
  const std::string name = m.camera < 0 ? "eyes of " + plan_.actors[size_t(m.eyes)].name
                                        : plan_.cameras[size_t(m.camera)].name;
  const camera::Pose& p = m.steady;
  if (m.shot != shot_) lens_ = {}, shot_ = m.shot;
  Vec3 step{0, 0, 0};
  double turn = 0, nod = 0, change = 0;
  if (lens_.pictures > 0) {
    step = less(p.eye, lens_.pos);
    turn = core::angle_diff(lens_.yaw, p.yaw), nod = p.pitch - lens_.pitch;
    // It went with whom it films to where they were moved: a cut, not a jerk.
    const bool moved = size(step) > kLeap || std::fabs(turn) > 0.5;
    const bool leapt = moved && std::ranges::any_of(
                                    plan_.actors, [&](const ActorTrack& a) { return put(a, m.t); });
    if (leapt) lens_ = {}, step = {0, 0, 0}, turn = nod = 0;
  }
  if (lens_.pictures > 1) {
    const Vec3 bend = less(step, lens_.step);
    const Vec3 swing{degrees(turn - lens_.turn) * core::libm::cos(p.pitch),
                     degrees(nod - lens_.nod), 0};
    change = size(bend);
    if (lens_.pictures > 3) {
      const auto odd = [](const Vec3& was, const Vec3& is, const Vec3& next) {
        const Vec3 round{(was.x + next.x) / 2, (was.y + next.y) / 2, (was.z + next.z) / 2};
        return size(less(is, round));
      };
      const double by = odd(lens_.bend[0], lens_.bend[1], bend),
                   round = odd(lens_.swing[0], lens_.swing[1], swing);
      if ((by > kJerk || round > kJerkTurn) && !asked(m))
        fault("jerks", name, m.t - kDt, by, round);
    }
    lens_.bend = {lens_.bend[1], bend}, lens_.swing = {lens_.swing[1], swing};
  }
  if (const double fast = degrees(core::hypot(turn * core::libm::cos(p.pitch), nod));
      fast > kWhip && m.camera >= 0 && !asked(m))
    fault("whips", name, m.t, fast / kDt);
  if (m.camera >= 0) {
    if (in_wall(m)) fault("wall", name, m.t, 0);
    if (m.lens.open < kPressed) fault("pressed", name, m.t, 1 - m.lens.open);
    hidden(m, name);
  }
  row(m, "camera", name, m.pose.eye, m.pose.yaw, m.pose.pitch, m.pose.roll, step, turn, change,
      words("\t\t\t\t\t%.1f\t%.0f\t%.1f\t%.2f", m.lens.mm, m.lens.focus, m.lens.aperture,
            m.lens.open));
  lens_.pos = p.eye, lens_.step = step;
  lens_.yaw = p.yaw, lens_.pitch = p.pitch, lens_.turn = turn, lens_.nod = nod;
  lens_.pictures++;
}

// Whom the camera looks at stands behind a wall, head and middle: the film shows the wall.
void Trace::hidden(const Moment& m, const std::string& camera) {
  const CameraTrack& c = plan_.cameras[size_t(m.camera)];
  const Aim* aim = &c.aim;
  for (const LensMove& x : c.moves)
    if (x.verb == Verb::aim && x.from_s <= m.t) aim = &x.aim;
  if (!plan_.stage.clear) return;
  for (const Aim::At& at : aim->at) {
    const auto a = std::ranges::find(m.actors, at.actor, &ActorMoment::actor);
    if (at.actor < 0 || a == m.actors.end()) continue;
    const ActorTrack& t = plan_.actors[size_t(at.actor)];
    const double eyes = a->dead || !t.figure ? 8 : t.figure->eyes;
    const auto seen = [&](double up) {
      const Vec3 to{a->pos.x, a->pos.y + up, a->pos.z};
      return plan_.stage.clear(m.steady.eye, to, m.source.footage) > 0.98;
    };
    if (!seen(eyes) && !seen(eyes / 2)) fault("hidden", t.name, m.t, 0, 0, camera);
  }
}

void Trace::cut_to(const Source& now) {
  const double on = now.at_s - source_.at_s;
  const bool follows = now.footage == source_.footage && now.index == source_.index &&
                       (!now.footage || std::fabs(on) <= kDt * std::fabs(now.speed) + kCut);
  if (!follows)
    for (auto& [name, s] : seen_) s = {};
  source_ = now;
}

void Trace::thing(const Moment& m, const Drawn& d, bool recorded) {
  Seen& s = seen_[d.name];
  const bool before = s.at == next_ - 1;
  if (!before && s.at >= 0 && next_ - s.at <= kGone && !d.moved)
    fault("flickers", d.name, m.t, double(next_ - s.at - 1));
  if (!before || d.moved) s = {};
  // What it does is judged by the recording's time, slowed or hurried as that is.
  const double pace = m.source.footage ? std::fabs(m.source.speed) : m.pace;
  const double frames = kSkip * std::max(1.0, pace);
  Vec3 step{0, 0, 0};
  double turn = 0, change = 0;
  if (s.pictures > 0) {
    step = less(d.pos, s.pos);
    turn = core::angle_diff(s.yaw, d.yaw);
    change = s.pictures > 1 ? size(less(step, s.step)) : 0;
    if (size(step) > kLeap * std::max(1.0, pace)) fault("leaps", d.name, m.t, size(step));
    if (!recorded && std::fabs(turn) > core::kPi / 6) fault("whirls", d.name, m.t, degrees(turn));
  }
  if (d.tail && s.pictures > 0) missile(m, d, s, step);
  if (recorded && !d.carried && m.source.footage->player(d.name) >= 0) never_turns(m, d, s, step);
  if (!d.animation.empty()) {
    if (d.animation != s.animation || s.pictures == 0) {
      s.lowest = d.frame, s.still = 0;
    } else {
      const int on = d.frame - s.frame;
      // Who backs away runs the clip backwards.
      const double ahead = step.x * core::libm::sin(d.yaw) + step.z * core::libm::cos(d.yaw);
      const bool backs = !d.carried && ahead < -0.25 * core::hypot(step.x, step.z);
      if (backs)
        s.lowest = d.frame;
      else if (on > frames)
        fault("skips", d.name, m.t, on, 0, d.animation);
      else if (on < 0 && d.frame > s.lowest + frames)
        fault("backwards", d.name, m.t, -on, 0, d.animation);
      s.lowest = std::min(s.lowest, d.frame);
      // On its feet, by going neither up nor down.
      const bool goes = !d.carried && core::hypot(step.x, step.z) > kSlide * pace &&
                        std::fabs(step.y) < kSlide * pace / 4;
      s.still = goes && on == 0 ? s.still + pace : 0;
      if (s.still >= kStill)
        fault("slides", d.name, m.t, core::hypot(step.x, step.z) / (kDt * pace), 0, d.animation);
    }
  }
  row(m, "model", d.name, d.pos, d.yaw, d.pitch, d.roll, step, turn, change,
      d.model + "\t" + d.animation + words("\t%d\t%d\t%.2f", d.frame, d.last_frame, d.mix));
  s.step0 = s.step, s.tail = d.tail;
  s.pos = d.pos, s.step = step, s.yaw = d.yaw;
  s.animation = d.animation, s.frame = d.frame;
  s.pictures++, s.at = next_;
}

// What flies goes evenly, and its flame and smoke start from it and point back along its way:
// placed by another clock than the missile's, they run to and fro behind it.
void Trace::missile(const Moment& m, const Drawn& d, const Seen& s, const Vec3& step) {
  if (s.pictures > 2 && size(step) > 1 && size(s.step0) > 1 &&
      size(s.step) < kStall * std::min(size(step), size(s.step0)))
    fault("stalls", d.name, m.t - kDt, size(step));
  if (!s.tail || !d.tail) return;
  const double stray = size(less(less(d.tail->pos, d.pos), less(s.tail->pos, s.pos)));
  if (stray > kStray) fault("strays", d.name, m.t, stray);
  const auto nose = [](const Tail& t) {
    const double level = core::libm::cos(t.pitch);
    return Vec3{core::libm::sin(t.yaw) * level, core::libm::sin(t.pitch),
                core::libm::cos(t.yaw) * level};
  };
  const Vec3 is = nose(*d.tail), was = nose(*s.tail);
  const double by = degrees(
      2 * core::libm::atan2(size(less(is, was)), size({is.x + was.x, is.y + was.y, is.z + was.z})));
  if (by > kSwing) fault("swings", d.name, m.t, by);
}

// A player who runs here and there and looks one way through it all: the recording does not say
// where they look, and nobody made up for it.
void Trace::never_turns(const Moment& m, const Drawn& d, Seen& s, const Vec3& step) {
  constexpr double kFar = 500, kBend = core::kPi / 4, kSame = 1e-4;
  if (s.pictures == 0) s.yaw0 = d.yaw, s.pitch0 = d.pitch;
  s.turned |= std::fabs(d.yaw - s.yaw0) > kSame || std::fabs(d.pitch - s.pitch0) > kSame;
  const double far = core::hypot(step.x, step.z);
  if (s.turned || far < 1) return;
  if (s.went <= 0) s.way0 = step;
  s.went += far;
  s.bent = std::max(s.bent, std::fabs(core::angle_diff(core::libm::atan2(s.way0.x, s.way0.z),
                                                       core::libm::atan2(step.x, step.z))));
  if (s.went > kFar && s.bent > kBend) fault("fixed", d.name, m.t, degrees(s.bent));
}

void Trace::next() {
  const Moment m = moment_at(plan_, time());
  // Nobody sees who is put elsewhere as the film cuts.
  const bool cut = m.shot != filmed_;
  filmed_ = m.shot;
  cut_to(m.source);
  camera(m);
  for (const ActorMoment& a : m.actors) {
    const ActorTrack& t = plan_.actors[size_t(a.actor)];
    Drawn d;
    d.name = t.name;
    d.pos = a.pos, d.yaw = a.yaw;
    if (t.figure && a.legs.clip >= 0) {
      const Clip& c = t.figure->clips[size_t(a.legs.clip)];
      d.animation = c.name;
      // A film's animations run by their time: tens of a second stand for frames.
      d.frame = static_cast<int>(std::floor(a.legs.at_s * 10));
      d.last_frame = static_cast<int>(std::floor(a.legs.last_s * 10)), d.mix = a.legs.last_share;
    }
    d.moved = cut || put(t, m.t);
    thing(m, d, false);
    if (plan_.script.upright && a.speaking && m.camera >= 0) {
      // In the wide picture, and not in this one.
      const InLens is = seen_by(m.pose, a.pos);
      const double off = std::fabs(is.side) / std::max(1.0, is.deep), all = half_of(m.pose);
      if (is.deep > 0 && off > all * capture::kPhoneShape && off < all)
        fault("outside", t.name, m.t, off / (all * capture::kPhoneShape) - 1);
    }
  }
  if (drawn_) {
    std::vector<Drawn> all;
    drawn_(m, all);
    for (Drawn& d : all) {
      const auto ours = std::ranges::find_if(m.actors, [&](const ActorMoment& a) {
        return plan_.actors[size_t(a.actor)].name == d.name;
      });
      d.moved |= cut;
      if (ours != m.actors.end()) {
        d.moved |= put(plan_.actors[size_t(ours->actor)], m.t);
        d.name += " (drawn)";  // beside what the film says of them
      }
      thing(m, d, m.source.footage != nullptr);
    }
  }
  next_++;
}

std::vector<Fault> Trace::faults() const {
  std::vector<Fault> out;
  for (const Going& g : faults_) {
    Fault f = g.fault;
    const std::string_view kind = g.kind;
    if (kind == "hidden" && f.to_s - f.from_s < kHidden) continue;
    const std::string of = f.says.empty() ? "" : " in " + f.says;
    if (kind == "jerks" && g.count > 3)
      f.says = words("shakes: %d changes in %.2f s, up to %.1f units and %.1f degrees a picture",
                     g.count, f.to_s - f.from_s + kDt, g.most, g.turn);
    else if (kind == "jerks")
      f.says = words("jerks by %.1f units and %.1f degrees", g.most, g.turn);
    else if (kind == "whips")
      f.says = words("whips round at %.0f degrees a second", g.most);
    else if (kind == "wall")
      f.says = "stands in a wall";
    else if (kind == "pressed")
      f.says = words("is pressed by a wall to %.0f%% of its distance", 100 * (1 - g.most));
    else if (kind == "hidden")
      f.says = "is hidden from " + g.fault.says + " by a wall";
    else if (kind == "flickers")
      f.says = words("is gone for %.0f pictures", g.most);
    else if (kind == "leaps")
      f.says = words("leaps %.0f units in one picture", g.most);
    else if (kind == "whirls")
      f.says = words("turns %.0f degrees in one picture", g.most);
    else if (kind == "skips")
      f.says = words("skips %.0f frames", g.most) + of;
    else if (kind == "stalls")
      f.says =
          words("goes by fits and starts: stands still, then %.0f units in one picture", g.most);
    else if (kind == "strays")
      f.says = words("does not keep its trail: that jumps %.0f units against it", g.most);
    else if (kind == "swings")
      f.says = words("swings its flame %.0f degrees in one picture", g.most);
    else if (kind == "fixed")
      f.says = words("never turns, while its way turns %.0f degrees", g.most);
    else if (kind == "outside")
      f.says =
          words("speaks outside the upright picture, %.0f%% too far to the side", g.most * 100);
    else if (kind == "backwards")
      f.says = words("goes back %.0f frames", g.most) + of;
    else
      f.says = words("slides at %.0f units a second on one frame", g.most) + of;
    out.push_back(std::move(f));
  }
  for (const Miss& x : misses(plan_))
    if (x.at_s >= double(first_) * kDt && x.at_s < double(next_) * kDt)
      out.push_back({x.at_s, x.at_s, x.who, x.says});
  std::ranges::stable_sort(out, {}, &Fault::from_s);
  return out;
}

std::string Trace::summary() const {
  const std::vector<Fault> all = faults();
  std::string out = words("%zu pictures, %zu models: ", pictures(), seen_.size());
  if (all.empty()) return out + "nothing looks wrong.";
  out += words("%zu things look wrong.", all.size());
  for (size_t i = 0; i < std::min(all.size(), kMostTold); i++) {
    const Fault& f = all[i];
    out += "\n" + clock(f.from_s);
    if (f.to_s - f.from_s > kDt * 1.5) out += " to " + clock(f.to_s);
    out += "  " + f.who + " " + f.says;
  }
  if (all.size() > kMostTold) out += words("\nand %zu more.", all.size() - kMostTold);
  return out;
}

std::string Trace::text() const {
  std::string out = "# ";
  for (const char c : summary()) out += c == '\n' ? std::string("\n# ") : std::string(1, c);
  return out +
         "\ntime\trecording\tshot\tkind\tname\tx\ty\tz\tyaw\tpitch\troll\tstep\tturn\tchange\tmodel"
         "\t"
         "animation\tframe\tlast\tmix\tlens\tfocus\taperture\topen\n" +
         rows_;
}

}  // namespace ge::movie
