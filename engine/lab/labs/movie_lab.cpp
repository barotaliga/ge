// LAB `movie`: a film's text file (.ges) turned into moving pictures (engine/movie) with no game:
// the practice hall's film, or `--file` of your own on the same stage. It asks the two things a
// film stands on. That a moment is the same whichever way it is come to (every one is asked for in
// a jumbled order and backwards too), and that what moves, moves as people and cameras do: no
// jump in a place, a turn or a shot between cuts, feet that keep to the ground they cover, the
// subject of a dolly zoom at one size, the one aimed at kept in the middle.
//
// ge:summary Lab: a .ges film played in the practice hall: shots drawn, jumps, feet, dolly zoom
// ge:keywords lab movie film ges storyboard shots contact-sheet jitter foot-slide dolly-zoom
// ge:keywords seek-order any-moment
// ge:skill movie labs
// ge:test tests/movie_moment_test.cpp
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "audio/wav.hpp"
#include "camera_sketch.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "movie/film.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"
#include "movie/shots.hpp"
#include "movie/trace.hpp"

namespace {

namespace gl = ge::lab;
namespace mv = ge::movie;
namespace sk = ge::lab::camera_sketch;
using ge::core::Vec3;

constexpr gl::Rgba kFloor{66, 72, 84}, kLine{92, 100, 116}, kWallLine{150, 158, 172};
constexpr gl::Rgba kRook{232, 150, 60}, kKnox{110, 190, 240}, kProp{150, 130, 90};
constexpr gl::Rgba kWords{250, 240, 200};

struct Stroke {
  gl::Picture& pic;
  sk::Lens lens;
  void line(const Vec3& a, const Vec3& b, gl::Rgba c, double thick = 1) {
    sk::segment(pic, lens, a, b, c, thick);
  }
};

void figure(Stroke& s, const mv::Plan& plan, const mv::ActorMoment& a) {
  const Vec3 f = a.pos;
  const double hx = sk::libm::sin(a.yaw), hz = sk::libm::cos(a.yaw), rx = hz, rz = -hx;
  if (!plan.actors[size_t(a.actor)].figure) {
    for (int k = 0; k < 4; k++) {
      const double x0 = k & 1 ? 14 : -14, z0 = k & 2 ? 14 : -14;
      const double x1 = z0, z1 = -x0;
      for (const double h : {0.0, 28.0})
        s.line({f.x + x0, f.y + h, f.z + z0}, {f.x + x1, f.y + h, f.z + z1}, kProp);
      s.line({f.x + x0, f.y, f.z + z0}, {f.x + x0, f.y + 28, f.z + z0}, kProp);
    }
    return;
  }
  const mv::Figure& fig = *plan.actors[size_t(a.actor)].figure;
  const std::string& clip = fig.clips[size_t(std::max(0, a.legs.clip))].name;
  const double seconds = fig.clips[size_t(std::max(0, a.legs.clip))].seconds;
  const double round = a.legs.at_s / seconds;
  const bool walks = clip == "walk" || clip == "run";
  const double swing =
      walks ? sk::libm::sin(round * ge::core::kTau) * (clip == "run" ? 20 : 13) : 0;
  const double tall = clip == "fall" ? 56 * (1 - 0.8 * std::min(1.0, round)) : 56;
  const gl::Rgba c = a.actor == 0 ? kRook : kKnox;
  const auto at = [&](double ahead, double side, double up) {
    return Vec3{f.x + hx * ahead + rx * side, f.y + up, f.z + hz * ahead + rz * side};
  };
  s.line(at(swing, 5, 0), at(0, 4, tall * 0.5), c, 3);
  s.line(at(-swing, -5, 0), at(0, -4, tall * 0.5), c, 3);
  s.line(at(0, 0, tall * 0.5), at(0, 0, tall * 0.84), c, 5);
  const double raised = clip == "wave" ? 34 + 8 * sk::libm::sin(round * 25) : 0;
  s.line(at(0, 0, tall * 0.8), at(6 - swing * 0.6, 12, tall * 0.45 + raised), c, 2);
  s.line(at(0, 0, tall * 0.8), at(6 + swing * 0.6, -12, tall * 0.45), c, 2);
  const Vec3 head = sk::to_cam(s.lens, at(0, 0, tall * 0.94));
  if (head.z < 4) return;
  double x = 0, y = 0;
  sk::screen(s.lens, head, x, y);
  const double r = 5.5 / (head.z * s.lens.b.ty) * s.lens.h * 0.5;
  gl::fill_disc(s.pic, x, y, r + 1, c);
  // The nose says where he looks, the bar over his head how far his mouth is open.
  const double lx = sk::libm::sin(a.look_yaw), lz = sk::libm::cos(a.look_yaw);
  const Vec3 h = at(0, 0, tall * 0.94);
  s.line(h, {h.x + lx * 14, h.y, h.z + lz * 14}, kWords, 2);
  if (a.speaking)
    gl::fill_rect(s.pic, x - 1, y - r - 4 - 14 * a.mouth, 3, 2 + 14 * a.mouth, kWords);
}

gl::Picture frame(const mv::Plan& plan, const mv::Moment& m, int w, int h) {
  gl::Picture pic = gl::create_picture(w, h, {28, 32, 40});
  Stroke s{pic, {m.pose, sk::basis(m.pose, double(w) / h), w, h}};
  if (m.page) {
    const mv::Tint& t = m.page->over->tint;
    const auto part = [](float v) { return static_cast<uint8_t>(std::lround(v * 255)); };
    gl::fill_rect(pic, 0, 0, w, h, {part(t.r), part(t.g), part(t.b)});
    for (const mv::ActorMoment& a : m.actors) figure(s, plan, a);
    return pic;
  }
  for (int i = 0; i <= 640; i += 40)
    for (int j = 0; j < 400; j += 40) {
      const auto g = [](double x, double z) { return Vec3{x, mv::practice_floor(x, z), z}; };
      s.line(g(i, j), g(i, j + 40), kFloor);
      if (j + 40 <= 400 && i < 640) s.line(g(i, j), g(i + 40, j), kFloor);
    }
  const auto wall = [&](double x0, double z0, double x1, double z1) {
    s.line({x0, 128, z0}, {x1, 128, z1}, kWallLine);
    s.line({x0, 0, z0}, {x1, 0, z1}, kWallLine);
    s.line({x0, 0, z0}, {x0, 128, z0}, kWallLine);
    s.line({x1, 0, z1}, {x1, 128, z1}, kWallLine);
  };
  wall(0, 0, 640, 0), wall(0, 400, 640, 400), wall(0, 0, 0, 400), wall(640, 0, 640, 400);
  wall(320, 0, 320, 160), wall(320, 240, 320, 400);
  for (int k = 0; k < 4; k++)
    s.line({540 + k * 16.0, 8.0 * k, 260}, {540 + k * 16.0, 8.0 * k, 400}, kLine);
  for (const mv::ActorMoment& a : m.actors) figure(s, plan, a);
  // The recording's players, as a game would draw its demo: a post, a nose.
  if (m.source.footage)
    for (size_t i = 0; i < m.source.footage->players.size(); i++) {
      if (plan.actors.size() > i && m.eyes == int(i)) continue;
      const mv::FootagePlayer& who = m.source.footage->players[i];
      const mv::Taken k = mv::taken_at(who, m.source.at_s);
      const gl::Rgba c = i == 0 ? kRook : kKnox;
      const double sx = sk::libm::sin(k.yaw), cx = sk::libm::cos(k.yaw);
      const Vec3 e{k.pos.x, k.pos.y + who.eyes, k.pos.z};
      s.line({e.x - 6 * cx, k.pos.y - 24, e.z + 6 * sx}, k.pos, c, 3);
      s.line({e.x + 6 * cx, k.pos.y - 24, e.z - 6 * sx}, k.pos, c, 3);
      s.line(k.pos, e, c, 5);
      s.line(e, {e.x + 14 * sx, e.y, e.z + 14 * cx}, kWords, 2);
    }
  for (const mv::Under& u : m.under) {
    if (u.what->kind != mv::Happening::Kind::effect) continue;
    for (int k = 0; k < 12; k++) {
      const double a = k * ge::core::kTau / 12, r = 12 + 60 * u.age_s;
      s.line({u.pos.x, u.pos.y + 20, u.pos.z},
             {u.pos.x + r * sk::libm::sin(a), u.pos.y + 20 + r * 0.6 * sk::libm::cos(a), u.pos.z},
             {255, 190, 70}, 2);
    }
  }
  return pic;
}

// A storyboard's picture: the world, what lies over it, and the time, camera and lens.
gl::Picture cell(const mv::Plan& plan, const mv::Art& art, double t, int w, int h,
                 bool label = true) {
  const mv::Moment m = mv::moment_at(plan, t);
  gl::Picture pic = frame(plan, m, w, h);
  ge::ui::Image held;
  if (m.join.turn >= mv::Turn::dissolve) {
    double from = 0;
    for (const mv::Join& j : plan.joins)
      if (j.at_s <= t) from = j.at_s;
    held.width = w, held.height = h;
    held.rgba = cell(plan, art, from - 1e-3, w, h, false).rgba;
  }
  mv::draw_over(m, pic, {true, &art, &held});
  if (label)
    gl::draw_text(pic, 4, 3,
                  sk::num(m.t, 2) + " " + mv::camera_text(plan, m) + " BLUR " + sk::num(m.blur, 1),
                  {150, 158, 172});
  return pic;
}

// The film saved as a video at `file`: a .mov for an editor, else an .mp4.
void save(gl::Lab& lab, const mv::Plan& plan, const std::string& file) {
  mv::FilmOptions o;
  o.kind = file.ends_with(".mov") ? mv::FilmKind::editor : mv::FilmKind::upload;
  o.file = file;
  if (const std::string& as = lab.arg("as"); !as.empty() && !mv::read_film_kind(as, o))
    return lab.fail("no such kind: " + as,
                    "next: say upload, editor, prores, prores422 or prores4444");
  if (!mv::read_film_size(lab.arg("size"), o))
    return lab.fail("no such size: " + lab.arg("size"), "next: say it as 720p30 or 1280x720@30");
  mv::FilmHooks hooks;
  hooks.draw = [&](const mv::Moment& m, gl::Picture& p, std::string&) {
    p = frame(plan, m, o.width, o.height);
    return true;
  };
  hooks.read = [](const std::string&, std::vector<uint8_t>& bytes) {
    // A hum for every sound, so each track has something on it.
    std::vector<float> hum(size_t{48000} * 2);
    for (size_t i = 0; i < hum.size(); i++)
      hum[i] = 0.2f * static_cast<float>(sk::libm::sin(double(i) * ge::core::kTau * 220 / 48000));
    bytes = ge::audio::wav_bytes(hum, 1, 48000);
    return true;
  };
  mv::SaveFilm film;
  std::string error;
  bool ok = film.open(plan, o, std::move(hooks), error);
  while (ok && !film.finished()) ok = film.next(error);
  if (!(ok && film.close(error)))
    lab.fail("the film was not saved: " + error, "next: read --save's help");
  lab.note("saved " + file);
}

double distance(const Vec3& a, const Vec3& b) {
  return ge::core::hypot3(a.x - b.x, a.y - b.y, a.z - b.z);
}

// Everything a picture is drawn from, as one number to tell two moments apart by.
double fingerprint(const mv::Moment& m) {
  double sum = m.pose.eye.x + 3 * m.pose.eye.y + 7 * m.pose.eye.z + 11 * m.pose.yaw +
               13 * m.pose.pitch + 17 * m.pose.fov_y + 19 * m.blur + 23 * m.fade;
  for (const mv::ActorMoment& a : m.actors)
    sum += a.pos.x + 3 * a.pos.z + 5 * a.yaw + 7 * a.look_yaw + 11 * a.legs.at_s +
           13 * a.legs.clip + 17 * a.legs.last_share + 19 * a.mouth;
  sum += 29 * m.source.at_s + 31 * m.white + 37 * m.join.share;
  for (const mv::Flat& f : m.flats)
    sum += 41 * f.alpha + 43 * f.dx + 47 * f.dy + 53 * f.scale + 59 * f.letters;
  return sum + double(m.words.size()) * 101 + double(m.under.size()) * 211;
}

void run(gl::Lab& lab) {
  const std::string& film = lab.arg("film");
  std::string text(film == "cuts"    ? mv::practice_cuts()
                   : film == "pages" ? mv::practice_pages()
                                     : mv::practice_film());
  if (const std::string& file = lab.arg("file"); !file.empty()) {
    std::ifstream in(file, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), {});
  }
  mv::Script script;
  std::vector<mv::Problem> problems;
  mv::Plan plan;
  const bool ok = mv::read_script(text, script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  if (!problems.empty()) lab.note(mv::problem_text(problems));
  if (!ok) {
    lab.fail("the film does not play", "Mend the lines named in the notes (docs/movies.md).");
    return;
  }
  const double rate = lab.arg_num("rate");
  const int n = static_cast<int>(plan.seconds * rate) + 1;
  std::vector<mv::Moment> all;
  all.reserve(size_t(n));
  for (int i = 0; i < n; i++) all.push_back(mv::moment_at(plan, i / rate));

  int differ = 0;
  for (int i = 0; i < n; i++) {
    const int j = static_cast<int>((int64_t{i} * 7919) % n), k = n - 1 - i;
    differ += fingerprint(mv::moment_at(plan, j / rate)) != fingerprint(all[size_t(j)]);
    differ += fingerprint(mv::moment_at(plan, k / rate)) != fingerprint(all[size_t(k)]);
  }
  double worst_t = 0;
  double jump = 0, turn = 0, slide = 0, eye = 0, eye_turn = 0, eye_jolt = 0;
  for (size_t i = 1; i < all.size(); i++) {
    const mv::Moment &a = all[i - 1], &b = all[i];
    for (size_t k = 0; k < std::min(a.actors.size(), b.actors.size()); k++) {
      const mv::ActorMoment &p = a.actors[k], &q = b.actors[k];
      const double went = distance(p.pos, q.pos);
      jump = std::max(jump, went * rate);
      turn = std::max(turn, std::fabs(ge::core::angle_diff(p.yaw, q.yaw)) * rate);
      if (!q.moving || p.legs.clip != q.legs.clip || q.legs.clip < 0) continue;
      const mv::Figure& f = *plan.actors[size_t(q.actor)].figure;
      const mv::Clip& c = f.clips[size_t(q.legs.clip)];
      const mv::Gait& g = c.name == f.run.clip ? f.run : f.walk;
      double feet = (q.legs.at_s - p.legs.at_s) / c.seconds;
      feet -= std::floor(feet);
      const double flat = ge::core::hypot(p.pos.x - q.pos.x, p.pos.z - q.pos.z);
      slide = std::max(slide, std::fabs(feet * g.stride - flat));
    }
    if (a.shot != b.shot || a.source.index != b.source.index) continue;
    eye = std::max(eye, distance(a.pose.eye, b.pose.eye) * rate);
    const double swung = std::fabs(ge::core::angle_diff(a.pose.yaw, b.pose.yaw)) * rate;
    if (swung > eye_turn) eye_turn = swung, worst_t = b.t;
    if (i > 1 && all[i - 2].shot == b.shot) {
      const Vec3 &x = all[i - 2].pose.eye, &y = a.pose.eye, &z = b.pose.eye;
      eye_jolt = std::max(
          eye_jolt, distance({z.x - y.x, z.y - y.y, z.z - y.z}, {y.x - x.x, y.y - x.y, y.z - x.z}));
    }
  }
  lab.metric("film.seconds", plan.seconds, "s");
  lab.metric("moments.differ", differ, "count");
  lab.metric("actors.fastest", jump, "units/s");
  lab.metric("actors.turn", turn * 180 / ge::core::kPi, "deg/s");
  lab.metric("actors.foot-slide", slide, "units");
  lab.metric("camera.fastest", eye, "units/s");
  lab.metric("camera.turn", eye_turn * 180 / ge::core::kPi, "deg/s");
  lab.metric("camera.turn-at", worst_t, "s");
  lab.metric("camera.jolt", eye_jolt, "units");
  mv::Trace trace(plan, 0, plan.seconds);
  while (!trace.finished()) trace.next();
  lab.metric("trace.faults", double(trace.faults().size()), "count");
  for (const mv::Fault& f : trace.faults())
    lab.note("LOOKS WRONG at " + sk::num(f.from_s, 2) + ": " + f.who + " " + f.says);
  if (differ > 0)
    lab.fail(std::to_string(differ) + " moments differ by the way they were come to",
             "next: find what keeps state in engine/movie/moment.cpp; skill: movie");
  if (slide > 1)
    lab.fail("feet slide by " + sk::num(slide) + " units in a picture",
             "Read Figured::gait in engine/movie/moment.cpp (skill: movie).");

  if (const std::string& file = lab.arg("save"); !file.empty()) save(lab, plan, file);

  // Three pictures a shot: as it begins, half way, and as it ends.
  const int w = 400, h = 225;
  mv::Art art;
  art.load(plan.script, {}, {});
  std::vector<gl::Picture> cells;
  std::vector<std::vector<std::string>> rows;
  for (size_t i = 0; i < plan.shots.size(); i++) {
    const double from = plan.shots[i].from_s,
                 to = i + 1 < plan.shots.size() ? plan.shots[i + 1].from_s : plan.seconds;
    if (to - from < 0.05) continue;
    const int c = plan.shots[i].camera;
    rows.push_back({c < 0 && plan.shots[i].eyes < 0 ? "a page"
                    : c < 0 ? "eyes of " + plan.actors[size_t(plan.shots[i].eyes)].name
                            : plan.cameras[size_t(c)].name,
                    sk::num(from), sk::num(to)});
    for (const double k : {0.02, 0.5, 0.96})
      cells.push_back(cell(plan, art, from + (to - from) * k, w, h));
  }
  lab.table({"THE SHOTS", {"camera", "from (s)", "to (s)"}, rows});
  rows.clear();
  for (const mv::Subtitle& s : plan.subtitles)
    rows.push_back({sk::num(s.from_s), sk::num(s.to_s), s.who, s.text});
  lab.table({"THE WORDS", {"from (s)", "to (s)", "who", "words"}, rows});
  gl::Shot shot;
  shot.id = "storyboard";
  shot.title = "A FILM FROM ITS TEXT FILE: EVERY SHOT AS IT BEGINS, HALF WAY AND AS IT ENDS";
  shot.caption =
      "The practice hall's film. Orange: rook. Blue: knox. The nose shows where each looks, the "
      "bar "
      "over a head how far the mouth is open; each picture's corner its time, camera and lens.";
  shot.look_for =
      "Rook walks through the door, not the wall; the two look at each other as they speak; in the "
      "dolly zoom knox stays as large while the room opens behind.";
  lab.shot(shot, sk::sheet(cells, 3, w, h));

  mv::FilmMap map(plan, mv::span_of(plan, -1), "The whole film", {}, mv::practice_above);
  while (!map.finished()) map.next();
  for (size_t i = 0; i < map.pictures(); i++) {
    shot.id = "from-above" + (i == 0 ? "" : "-" + std::to_string(i + 1));
    shot.title = "THE FILM FROM ABOVE AND FROM THE SIDE";
    shot.caption =
        "Everyone's way, the camera's in gold with what it sees, and the time along each. The "
        "numbers along the edges are the map's own.";
    shot.look_for =
        "The ways go through the door; every shot's number stands where its camera begins; no "
        "label hides another.";
    lab.shot(shot, map.picture(i));
  }
}

const gl::LabSpec kSpec = {
    "movie",
    gl::LabKind::scenario,
    "engine",
    "engine/movie: script, plan, moment",
    "movie",
    "Does a film written as text play as people and cameras move, the same from any moment?",
    {{"film", "scene",
      "scene: the hall's staged film; cuts: its frag movie, from a recording; pages: titles, "
      "transitions and credits"},
     {"file", "", "a .ges file to play in the practice hall instead of its own film"},
     {"rate", "60", "moments a second"},
     {"save", "", "also save the film here: a .mov for an editor, an .mp4 to upload"},
     {"size", "720p30", "the saved film's size and rate"},
     {"as", "", "its kind, over the ending's: upload, editor, prores, prores422, prores4444"}},
    "--rate=30",
    run,
};
GE_LAB(kSpec);

}  // namespace
