// engine/ragdoll's marks file: what it says is what the skeleton gets, writing it and reading it
// back changes nothing, every mistake is told with its line and what to do, and the marks fit the
// creature at any size. And the draft: a human nobody marked, found from how its frames move it,
// has its joints where they are.
//
// ge:summary Test: marks read, written and refused with a next step; the drafted human's joints
// ge:keywords test ragdoll marks file parse write error skeleton draft human joints
// ge:skill assets testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "ragdoll/draft.hpp"
#include "ragdoll/mannequin.hpp"
#include "ragdoll/marks.hpp"
#include "ragdoll/physique.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gd = ge::detail;
using gr::Vec3;

constexpr const char* kHead = "ragdoll-marks 1\nname thing\nheight 50\n";

std::string error_of(const std::string& lines) { return gr::read_marks(kHead + lines).error; }

double apart(const Vec3& a, const Vec3& b) { return gd::length(gd::sub(a, b)); }

}  // namespace

TEST(what_the_file_says_is_what_the_skeleton_gets) {
  const gr::MarksRead r = gr::read_marks(
      "ragdoll-marks 1   # its first line\n\nname brute\npose stand3\nheight 64\nforward 0 0 1\n"
      "stands no\n"
      "part trunk - pelvis - machine 0 20 0 0 40 0 thick 9\n"
      "part tail1 trunk tail - flesh -9 24 0 -20 25 0 flex -20 40 strong 2 piece -15 24 1 piece 1 "
      "2 3\n"
      "part claw trunk gear r gear 4 30 5 12 30 5 marked\n");
  CHECK_MSG(r.ok, r.error);
  const gr::Skeleton& s = r.skeleton;
  CHECK(s.name == "brute" && s.pose == "stand3" && s.height == 64 && !s.stands);
  CHECK(s.forward.z == 1 && s.forward.x == 0);
  CHECK(s.parts == 3 && s.find("claw") == 2 && s.find("paw") == -1);
  CHECK(s.part[0].parent == -1 && s.part[0].thick == 9 && s.part[0].tissue == gr::Tissue::machine);
  const gr::Part& tail = s.part[1];
  CHECK(tail.parent == 0 && tail.kind == gr::PartKind::tail && tail.strength == 2);
  CHECK(tail.flex.lo == -20 && tail.flex.hi == 40);
  CHECK_MSG(tail.side_way.lo == gr::kind_def(gr::PartKind::tail).side.lo,
            "what the line leaves out is its kind's");
  CHECK(tail.pieces.size() == 2 && tail.pieces[1].z == 3);
  CHECK(tail.to.x == -20 && tail.from.y == 24);
  CHECK(s.part[2].side == -1 && s.part[2].as_marked && s.part[2].tissue == gr::Tissue::gear);
}

TEST(marks_written_and_read_back_are_the_same) {
  const gr::MarksRead man = gr::read_marks(gr::mannequin_marks());
  CHECK_MSG(man.ok, man.error);
  const std::string text = gr::write_marks(man.skeleton);
  const gr::MarksRead again = gr::read_marks(text);
  CHECK_MSG(again.ok, again.error);
  CHECK(gr::write_marks(again.skeleton) == text);
  CHECK(again.skeleton.parts == man.skeleton.parts);
  for (size_t i = 0; i < static_cast<size_t>(man.skeleton.parts); ++i) {
    const gr::Part &a = man.skeleton.part[i], &b = again.skeleton.part[i];
    CHECK_MSG(a.name == b.name && a.parent == b.parent && a.kind == b.kind && a.side == b.side &&
                  a.tissue == b.tissue && apart(a.from, b.from) < 0.02 &&
                  apart(a.to, b.to) < 0.02 && a.flex.lo == b.flex.lo && a.twist.hi == b.twist.hi,
              "part " + a.name + " changed on the way");
  }
}

TEST(a_mistake_is_told_with_its_line_and_what_to_do) {
  const std::string trunk = "part trunk - pelvis - flesh 0 0 0 0 9 0\n";
  const struct {
    std::string lines, says;
  } cases[] = {
      {"", "no parts"},
      {"part trunk - pelvis - flesh 0 0 0\n", "marks:4: "},
      {"part trunk - pelvis - flesh 0 0 0 0 9 x\n", "six numbers"},
      {"part trunk - torso - flesh 0 0 0 0 9 0\n", "no kind torso"},
      {"part trunk - pelvis - wood 0 0 0 0 9 0\n", "no tissue wood"},
      {"part trunk - pelvis left flesh 0 0 0 0 9 0\n", "side left"},
      {trunk + "part arm chest upper_arm l flesh 0 0 0 0 9 0\n", "marks:5: no part chest"},
      {trunk + "part arm - upper_arm l flesh 0 0 0 0 9 0\n", "only the first part"},
      {trunk + trunk, "there twice"},
      {trunk + "part arm trunk upper_arm l flesh 0 0 0 0 9 0 flex 90 -20\n", "lower first"},
      {trunk + "part arm trunk upper_arm l flesh 0 0 0 0 9 0 heavy 2\n", "no setting heavy"},
      {trunk + "stands no\n", "stands comes after"},
      {"height -3\n", "above 0"},
      {"forward 0 1 0\n", "level direction"},
      {"bones 3\n", "no line starts with bones"},
  };
  for (const auto& c : cases) {
    const std::string e = error_of(c.lines);
    CHECK_MSG(e.find(c.says) != std::string::npos, "wanted '" + c.says + "' in '" + e + "'");
    CHECK_MSG(e.rfind("marks:", 0) == 0 && e.find("; next: ") != std::string::npos,
              "no line or no next step in '" + e + "'");
  }
  CHECK(gr::read_marks("name x\n").error.find("marks:1: ") == 0);
  std::string many = trunk;
  for (int i = 0; i < gr::kMostParts; ++i)
    many += "part t" + std::to_string(i) + " trunk tail - flesh 0 0 0 0 9 0\n";
  CHECK(error_of(many).find("more than") != std::string::npos);
}

TEST(marks_fit_the_creature_at_any_size) {
  const gr::MarksRead man = gr::read_marks(gr::mannequin_marks());
  const gr::Skeleton big = gr::scaled_to(man.skeleton, 3 * man.skeleton.height);
  const gr::Physique a = gr::make_physique(man.skeleton, {}, {}),
                     b = gr::make_physique(big, {}, {});
  CHECK(b.parts == a.parts);
  CHECK(std::fabs(b.height - 3 * a.height) < 1e-6);
  double whole = 0;
  for (size_t i = 0; i < static_cast<size_t>(a.parts); ++i) {
    whole += b.part[i].mass;
    CHECK(std::fabs(b.part[i].mass - a.part[i].mass) < 1e-6);
    CHECK(std::fabs(b.part[i].half.y - 3 * a.part[i].half.y) < 1e-6);
  }
  CHECK(std::fabs(whole - 1.0) < 1e-9);
}

TEST(a_human_nobody_marked_is_found_by_how_it_moves) {
  const gr::Mannequin man = gr::make_mannequin(48, 1.5, false);
  gr::Skeleton s;
  CHECK(gr::draft_human(man.mesh(), {1, 0, 0}, s));
  const gr::Skeleton& truth = man.skeleton;
  for (const char* name :
       {"thigh.l", "shin.l", "thigh.r", "shin.r", "arm.l", "fore.l", "arm.r", "fore.r", "head"}) {
    const int32_t i = s.find(name), t = truth.find(name);
    CHECK_MSG(i >= 0 && t >= 0, std::string("no ") + name);
    if (i < 0 || t < 0) continue;
    const double off =
        apart(s.part[static_cast<size_t>(i)].from, truth.part[static_cast<size_t>(t)].from);
    CHECK_MSG(off < 0.06 * truth.height,
              std::string(name) + "'s joint is " + std::to_string(off) + " off");
  }
}

TEST(what_is_not_built_like_a_human_is_not_drafted) {
  // The same body with nothing below its hips.
  const gr::Mannequin man = gr::make_mannequin(12, 2.0, false);
  std::vector<int32_t> now(static_cast<size_t>(man.verts), -1);
  gr::Mannequin half;
  half.frames = man.frames;
  for (size_t v = 0; v < now.size(); ++v) {
    const gr::PartKind k = man.skeleton.part[man.limb[v]].kind;
    if (k != gr::PartKind::thigh && k != gr::PartKind::shin && k != gr::PartKind::foot)
      now[v] = half.verts++;
  }
  for (size_t i = 0; i < man.at.size(); ++i)
    if (now[i % now.size()] >= 0) half.at.push_back(man.at[i]);
  for (size_t t = 0; t + 2 < man.tris.size(); t += 3) {
    const int32_t a = now[man.tris[t]], b = now[man.tris[t + 1]], c = now[man.tris[t + 2]];
    if (a < 0 || b < 0 || c < 0) continue;
    for (const int32_t x : {a, b, c}) half.tris.push_back(static_cast<uint32_t>(x));
  }
  gr::Skeleton s;
  s.name = "untouched";
  CHECK(!gr::draft_human(half.mesh(), {1, 0, 0}, s));
  CHECK(s.name == "untouched" && s.parts == 0);
}
