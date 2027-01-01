// engine/movie's faces: what each word sets and when it is there; that moods take each other's
// place while the rest adds up, with the speech on top; that `for` goes back unless another line
// came; eyes that find someone without the head; blinks; limbs; players of a recording; and every
// refusal naming what may stand there.
//
// ge:summary Tests: smiles, blinks, eyes at, raises, face jaw, relaxes, bends, size, and refusals
// ge:keywords test movie face expression smile blink gaze limbs bends relaxes stares
// ge:skill movie
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"

namespace {

namespace mv = ge::movie;
using Film = std::unique_ptr<mv::Plan>;  // it points into itself
using ge::ragdoll::PartKind;

Film film(const std::string& lines, std::vector<mv::Problem>* warnings = nullptr) {
  const std::string text =
      "movie \"Faces\"\ngame practice\nmap hall\n"
      "actor knox figure guard at 100 200 0 facing 0\n"
      "actor rook figure guard at 200 300 0\nprop crate model crate at 560 60 0\n"
      "camera wide at 40 40 120 looks at knox\nscene \"One\"\n  cut to wide\n" +
      lines;
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK_MSG(mv::read_script(text, s, problems), mv::problem_text(problems));
  Film plan = std::make_unique<mv::Plan>();
  CHECK_MSG(mv::make_plan(s, mv::practice_stage(), *plan, problems), mv::problem_text(problems));
  if (warnings)
    *warnings = problems;
  else
    CHECK_MSG(problems.empty(), mv::problem_text(problems));
  return plan;
}

std::string refused(const std::string& line) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(
      !mv::read_script("movie \"F\"\nmap hall\nactor knox figure guard at 0 0 0\n"
                       "camera c at 9 9 9 looks at knox\nscene \"One\"\n  cut to c\n  " +
                           line + "\n  wait 1\n",
                       s, problems));
  return mv::problem_text(problems);
}

mv::ActorMoment knox(const Film& p, double t) { return mv::moment_at(*p, t).actors[0]; }
bool near(double a, double b, double by = 1e-6) { return std::fabs(a - b) < by; }

std::vector<double> times_of(double from, double to, double step) {
  std::vector<double> out;
  for (int i = 0; from + i * step < to; i++) out.push_back(from + i * step);
  return out;
}

}  // namespace

TEST(a_smile_comes_over_its_time_and_stays) {
  const auto p = film("  wait 1\n  knox smiles 0.5 over 2\n  wait 8\n");
  CHECK(near(knox(p, 0.9).face.corner[0], 0));
  CHECK(near(knox(p, 2).face.corner[0], 0.25));
  CHECK(near(knox(p, 3).face.corner[0], 0.5) && near(knox(p, 8).face.corner[1], 0.5));
  CHECK(mv::moment_at(*p, 8).actors[1].face.corner[0] == 0);
}

TEST(a_mood_takes_the_last_ones_place_and_the_rest_adds_up) {
  const auto p = film(
      "  knox smiles over 0.2\n  knox raises left eyebrow 0.5\n  knox face jaw 0.3\n  wait 1\n"
      "  knox frowns\n  wait 1\n  knox looks sad 0.5 and surprised 0.4 over 0.1\n  wait 1\n"
      "  knox relaxes\n  wait 2\n");
  auto e = knox(p, 0.9).face;
  CHECK(near(e.corner[0], 1) && near(e.brow[0], 0.6) && near(e.brow[1], 0.1) && near(e.open, 0.3));
  e = knox(p, 1.9).face;
  CHECK(near(e.corner[0], -1) && near(e.brow[0], 0.2) && near(e.open, 0.3));
  e = knox(p, 2.9).face;
  CHECK(near(e.corner[0], -0.45) && near(e.knit, -0.82) && near(e.open, 0.64));
  e = knox(p, 4.9).face;
  CHECK(near(e.corner[0], 0) && near(e.brow[0], 0) && near(e.open, 0));
}

TEST(for_goes_back_unless_another_line_came) {
  const auto p = film(
      "  knox squints 0.5 over 0.2 for 1\n  knox stares\n  knox smiles for 1\n  wait 0.5\n"
      "  knox grins\n  wait 4\n");
  CHECK(knox(p, 1).face.lid[0] > 0.3);
  const auto e = knox(p, 4).face;
  CHECK(near(e.corner[0], 1));       // the grin stays: the smile's end was not for it
  CHECK(near(e.lid[0], 0.3, 1e-9));  // the grin's own; the squint is over
}

TEST(eyes_find_someone_without_the_head) {
  // Knox faces +x of the map, and rook stands off to his left.
  const auto p = film(
      "  knox stares\n  knox eyes at rook\n  wait 2\n  knox eyes right 0.5 up 0.2\n"
      "  wait 2\n");
  const auto a = knox(p, 1);
  CHECK(near(a.look_yaw, a.yaw) && near(a.face.look, 1));
  CHECK(near(knox(p, 3).face.look, -0.5) && near(knox(p, 3).face.lift, 0.2));
}

TEST(blinks_shut_the_eyes_and_come_of_themselves) {
  const auto p = film(
      "  knox stares\n  wait 1\n  knox winks right\n  wait 1\n  knox blinks\n"
      "  knox stares\n  wait 9\n");
  double left = 0, right = 0, after = 0, own = 0;
  for (const double t : times_of(1, 1.6, 0.01)) {
    left = std::max(left, knox(p, t).face.lid[0]);
    right = std::max(right, knox(p, t).face.lid[1]);
  }
  CHECK(near(left, 0) && near(right, 1));
  for (const double t : times_of(2, 2.3, 0.01)) own = std::max(own, knox(p, t).face.lid[0]);
  CHECK(near(own, 1));
  for (const double t : times_of(2.3, 11, 0.02)) after = std::max(after, knox(p, t).face.lid[0]);
  CHECK_MSG(near(after, 0), "one who stares blinked");
  const auto q = film("  knox smiles 0.1\n  wait 20\n");
  int times = 0;
  double was = 0;
  for (const double t : times_of(0, 20, 0.01)) {
    const double lid = knox(q, t).face.lid[1];
    times += lid > 0.9 && was <= 0.9;
    was = lid;
  }
  CHECK_MSG(times == 5, std::to_string(times) + " blinks in 20 seconds");
  for (const double t : times_of(0, 20, 0.1))
    CHECK(mv::moment_at(*q, t).actors[1].face.lid[0] == 0);  // nobody directed rook's
}

TEST(a_smile_speaks) {
  const auto p = film("  knox smiles\n  knox says \"Well, well. Who is this?\"\n  wait 1\n");
  double open = 0;
  for (const double t : times_of(0.3, 2, 0.02)) {
    const auto a = knox(p, t);
    CHECK(near(a.face.open, 0.75 * a.mouth));
    CHECK(near(a.face.corner[0], a.face.corner[1]));
    open = std::max(open, a.face.open);
  }
  CHECK(open > 0.4);
}

TEST(limbs_bend_and_grow) {
  const auto p = film(
      "  knox bends left elbow 60 over 1\n  knox bends neck 20 sideways 10\n"
      "  knox head size 2 over 1\n  knox hands size 1.5 for 1\n  wait 3\n  knox relaxes\n  wait "
      "2\n");
  CHECK(knox(p, 0).limbs.empty());
  const auto limbs = knox(p, 1.2).limbs;
  double elbow = 0, neck = 0, side = 0, head = 0, hands = 0;
  constexpr double kDegree = 3.14159265358979323846 / 180;
  for (const auto& b : limbs) {
    if (b.part == PartKind::forearm) elbow += b.flex / kDegree, CHECK(b.side == 1);
    if (b.part == PartKind::neck || b.part == PartKind::head)
      neck += b.flex / kDegree, side += b.away / kDegree;
    if (b.part == PartKind::head) head = b.size;
    if (b.part == PartKind::hand) hands += b.size, CHECK(b.side != 0);
  }
  CHECK(near(elbow, 60) && near(neck, 20) && near(side, 10) && near(head, 2) && near(hands, 3));
  for (const auto& b : knox(p, 2.9).limbs) CHECK(b.part != PartKind::hand);
  CHECK(knox(p, 4.9).limbs.empty());
}

TEST(a_player_in_a_recording_has_a_face_too) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(
      mv::read_script("movie \"R\"\ndemo first round.demo\nplayer ada \"Ada\"\nplayer bo \"Bo\"\n"
                      "camera c at 40 40 90 looks at ada\nscene \"One\" from first 0:02 to 0:06\n"
                      "  cut to c\n  ada smiles\n  ada eyes at bo\n  ada head size 1.5\n",
                      s, problems));
  mv::Plan p;
  CHECK_MSG(mv::make_plan(s, mv::practice_stage(), p, problems), mv::problem_text(problems));
  const auto m = mv::moment_at(p, 2);
  CHECK(m.made.size() == 1 && m.made[0].player == 0);
  CHECK(near(m.made[0].face.corner[0], 1) && m.made[0].limbs.size() == 1);
}

TEST(what_cannot_be_is_said) {
  std::vector<mv::Problem> warnings;
  film("  crate smiles\n  wait 1\n", &warnings);
  CHECK(warnings.size() == 1 && warnings[0].what.find("no face that moves") != std::string::npos);
  CHECK(refused("knox smiles 2").find("0 (not at all) to 1") != std::string::npos);
  CHECK(refused("knox raises a leg").find("an eyebrow") != std::string::npos);
  CHECK(refused("knox face nose 1").find("corner, lid, brow") != std::string::npos);
  CHECK(refused("knox face jaw -1").find("0 to 1") != std::string::npos);
  CHECK(refused("knox bends elbow 60").find("bends left elbow") != std::string::npos);
  CHECK(refused("knox bends left tail 60").find("shoulder") != std::string::npos);
  CHECK(refused("knox bends left elbow").find("degrees") != std::string::npos);
  CHECK(refused("knox nose size 2").find("no size of its own") != std::string::npos);
  CHECK(refused("knox eyes shut").find("ahead, left") != std::string::npos);
  CHECK(refused("knox smiles and runs").find("another look of the face") != std::string::npos);
}
