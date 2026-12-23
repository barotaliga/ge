// Reading marks a line at a time, every fault with its line and what to put there instead; and
// writing them back so a tool can draft a file an agent then corrects.
//
// ge:summary Parses and writes the marks file, every fault with its line and the fix
// ge:keywords ragdoll marks read_marks write_marks parse error line tokens
// ge:skill assets
// ge:test tests/ragdoll_marks_test.cpp
#include "ragdoll/marks.hpp"

#include <cstdlib>
#include <vector>

#include "core/num_text.hpp"

namespace ge::ragdoll {

namespace {

std::vector<std::string_view> words(std::string_view line) {
  std::vector<std::string_view> w;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
    if (i >= line.size() || line[i] == '#') break;
    const size_t from = i;
    while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r') ++i;
    w.push_back(line.substr(from, i - from));
  }
  return w;
}

bool number(std::string_view s, double& out) {
  const std::string word(s);
  char* stop = nullptr;
  out = std::strtod(word.c_str(), &stop);
  return !word.empty() && *stop == 0 && out > -1e6 && out < 1e6;
}

struct Reader {
  MarksRead out;
  int32_t line = 0;

  bool fail(const std::string& what, const std::string& next) {
    out.error = "marks:" + std::to_string(line) + ": " + what + "; next: " + next;
    return false;
  }
  bool point(const std::vector<std::string_view>& w, size_t at, Vec3& p) {
    return at + 3 <= w.size() && number(w[at], p.x) && number(w[at + 1], p.y) &&
           number(w[at + 2], p.z);
  }

  bool part(const std::vector<std::string_view>& w) {
    if (w.size() < 12)
      return fail("a part needs a name, parent, kind, side, tissue and two points",
                  "write: part NAME PARENT KIND l|r|- flesh X Y Z X Y Z");
    Skeleton& s = out.skeleton;
    if (s.parts >= kMostParts)
      return fail("more than " + std::to_string(kMostParts) + " parts",
                  "join small parts together");
    if (s.find(w[1]) >= 0)
      return fail("part " + std::string(w[1]) + " is there twice", "give each part its own name");
    const int32_t parent = w[2] == "-" ? -1 : s.find(w[2]);
    if (w[2] != "-" && parent < 0)
      return fail("no part " + std::string(w[2]) + " above this line",
                  "put the parent's line before its children's");
    if ((parent < 0) != (s.parts == 0))
      return fail("only the first part has no parent", "hang the part on another one");
    const PartKind kind = kind_named(w[3]);
    if (kind == PartKind::kCount)
      return fail("no kind " + std::string(w[3]),
                  "use one of: pelvis belly chest neck head jaw upper_arm forearm hand thigh shin "
                  "foot toe tail wing body limb gear");
    if (w[4] != "l" && w[4] != "r" && w[4] != "-")
      return fail("side " + std::string(w[4]) + " is not l, r or -",
                  "write the creature's own side");
    const Tissue tissue = tissue_named(w[5]);
    if (tissue == Tissue::kCount)
      return fail("no tissue " + std::string(w[5]), "use flesh, bone, machine or gear");
    Vec3 from, to;
    if (!point(w, 6, from) || !point(w, 9, to))
      return fail("the points are not six numbers", "write the joint, then the bone's far end");
    const int32_t i = s.add(w[1], parent, kind, w[4] == "l" ? 1 : w[4] == "r" ? -1 : 0, from, to);
    Part& p = s.part[static_cast<size_t>(i)];
    p.tissue = tissue;
    size_t k = 12;
    while (k < w.size()) {
      const std::string_view key = w[k];
      if (key == "marked") {
        p.as_marked = true;
        ++k;
        continue;
      }
      if (key == "piece") {
        Vec3 middle;
        if (!point(w, k + 1, middle))
          return fail("piece needs three numbers", "write the middle of the mesh's loose piece");
        p.pieces.push_back(middle);
        k += 4;
        continue;
      }
      Range* range = key == "flex"    ? &p.flex
                     : key == "side"  ? &p.side_way
                     : key == "twist" ? &p.twist
                                      : nullptr;
      if (range != nullptr) {
        if (k + 2 >= w.size() || !number(w[k + 1], range->lo) || !number(w[k + 2], range->hi) ||
            range->lo > range->hi)
          return fail(std::string(key) + " needs two angles, the lower first",
                      "write degrees, as in: flex -20 90");
        k += 3;
        continue;
      }
      double* one = key == "thick"    ? &p.thick
                    : key == "strong" ? &p.strength
                    : key == "stance" ? &p.stance
                                      : nullptr;
      if (one == nullptr)
        return fail("no setting " + std::string(key),
                    "use thick, flex, side, twist, strong, stance, marked or piece");
      if (k + 1 >= w.size() || !number(w[k + 1], *one))
        return fail(std::string(key) + " needs a number", "write it after the word");
      k += 2;
    }
    return true;
  }

  bool take(const std::vector<std::string_view>& w) {
    Skeleton& s = out.skeleton;
    if (w[0] == "part") return part(w);
    if (w.size() < 2)
      return fail(std::string(w[0]) + " has nothing after it", "write its value on the same line");
    if (w[0] == "ragdoll-marks")
      return w[1] == "1" || fail("version " + std::string(w[1]) + " is not 1", "write version 1");
    if (w[0] == "name") return s.name = std::string(w[1]), true;
    if (w[0] == "pose") return s.pose = w[1] == "-" ? "" : std::string(w[1]), true;
    if (w[0] == "stands") {
      if (s.parts > 0) return fail("stands comes after a part", "put it above the first part");
      return s.stands = w[1] == "yes", true;
    }
    if (w[0] == "height")
      return (number(w[1], s.height) && s.height > 0) ||
             fail("the height is not a number above 0", "write the mesh's height in the pose");
    if (w[0] == "forward")
      return (point(w, 1, s.forward) &&
              s.forward.x * s.forward.x + s.forward.z * s.forward.z > 0) ||
             fail("forward is not a level direction", "write three numbers, as in: forward 1 0 0");
    return fail("no line starts with " + std::string(w[0]),
                "use name, pose, height, forward, stands or part");
  }
};

}  // namespace

MarksRead read_marks(std::string_view text) {
  Reader r;
  bool first = true;
  while (!text.empty()) {
    const size_t end = text.find('\n');
    const std::string_view l = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    ++r.line;
    const std::vector<std::string_view> w = words(l);
    if (w.empty()) continue;
    if (first && w[0] != "ragdoll-marks") {
      r.fail("the file does not start with ragdoll-marks 1", "make that its first line");
      return r.out;
    }
    first = false;
    if (!r.take(w)) return r.out;
  }
  if (r.out.skeleton.parts == 0) {
    r.fail("no parts", "add a line: part pelvis - pelvis - flesh X Y Z X Y Z");
    return r.out;
  }
  if (r.out.skeleton.height <= 0) {
    r.fail("no height", "add a line: height N");
    return r.out;
  }
  r.out.ok = true;
  return r.out;
}

std::string write_marks(const Skeleton& s) {
  const auto n = [](double v) { return core::num::to_fixed(v, 2); };
  std::string o = "ragdoll-marks 1\nname " + (s.name.empty() ? std::string("creature") : s.name) +
                  "\npose " + (s.pose.empty() ? std::string("-") : s.pose) + "\nheight " +
                  n(s.height) + "\nforward " + n(s.forward.x) + " " + n(s.forward.y) + " " +
                  n(s.forward.z) + "\nstands " + (s.stands ? "yes" : "no") + "\n";
  for (int32_t i = 0; i < s.parts; ++i) {
    const Part& p = s.part[static_cast<size_t>(i)];
    const KindDef& k = kind_def(p.kind);
    o += "part " + p.name + " " +
         (p.parent < 0 ? std::string("-") : s.part[static_cast<size_t>(p.parent)].name) + " " +
         k.name + " " +
         (p.side > 0   ? "l"
          : p.side < 0 ? "r"
                       : "-") +
         " " + tissue_name(p.tissue) + " " + n(p.from.x) + " " + n(p.from.y) + " " + n(p.from.z) +
         " " + n(p.to.x) + " " + n(p.to.y) + " " + n(p.to.z);
    if (p.thick > 0) o += " thick " + n(p.thick);
    const auto range = [&](const char* word, const Range& mine, const Range& kinds) {
      if (mine.lo != kinds.lo || mine.hi != kinds.hi)
        o += std::string(" ") + word + " " + n(mine.lo) + " " + n(mine.hi);
    };
    range("flex", p.flex, k.flex);
    range("side", p.side_way, k.side);
    range("twist", p.twist, k.twist);
    if (p.strength != 1) o += " strong " + n(p.strength);
    if (p.stance != k.stance) o += " stance " + n(p.stance);
    if (p.as_marked && s.stands) o += " marked";
    for (const Vec3& q : p.pieces) o += " piece " + n(q.x) + " " + n(q.y) + " " + n(q.z);
    o += "\n";
  }
  return o;
}

}  // namespace ge::ragdoll
