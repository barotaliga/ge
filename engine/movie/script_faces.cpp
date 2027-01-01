// The film's words for a face and for limbs (faces.hpp), taken off an actor's line.
//
// ge:summary The .ges reader's words for faces and limbs: smiles, eyes at, raises, bends, size
// ge:keywords movie script ges words smiles frowns squints blinks winks raises lowers bends size
// ge:keywords eyebrow eyes face relaxes stares elbow head parser
// ge:skill movie
// ge:test tests/movie_face_test.cpp
#include <algorithm>
#include <array>

#include "movie/faces.hpp"
#include "movie/script_words.hpp"

namespace ge::movie {
namespace {

using Kind = FaceWord::Kind;
using ragdoll::PartKind;

// One mood at a time: the verbs, and what may stand after `looks`.
struct Mood {
  std::string_view word;
};
constexpr std::array kMoodWays{Mood{"smiles"}, Mood{"grins"}, Mood{"smirks"}, Mood{"frowns"}};
constexpr std::array kMoodLooks{Mood{"angry"},     Mood{"sad"},      Mood{"scared"},
                                Mood{"surprised"}, Mood{"doubtful"}, Mood{"disgusted"},
                                Mood{"sleepy"}};

// What bends, by the joint's name, and what may be another size.
struct Limb {
  std::string_view word, plural;
  PartKind part;
  PartKind also = PartKind::kCount;  // the bend shared between two
};
constexpr std::array kJointWords{Limb{"neck", "", PartKind::head, PartKind::neck},
                                 Limb{"waist", "", PartKind::belly, PartKind::chest},
                                 Limb{"shoulder", "shoulders", PartKind::upper_arm},
                                 Limb{"elbow", "elbows", PartKind::forearm},
                                 Limb{"wrist", "wrists", PartKind::hand},
                                 Limb{"hip", "hips", PartKind::thigh},
                                 Limb{"knee", "knees", PartKind::shin},
                                 Limb{"ankle", "ankles", PartKind::foot}};
constexpr std::array kSizeWords{
    Limb{"head", "", PartKind::head}, Limb{"arm", "arms", PartKind::upper_arm},
    Limb{"hand", "hands", PartKind::hand}, Limb{"leg", "legs", PartKind::thigh},
    Limb{"foot", "feet", PartKind::foot}};

double strength(Words& w) {
  if (!w.number_next()) return 1;
  const double v = w.num("how much");
  if (v < 0 || v > 1) w.refuse("how much is 0 (not at all) to 1 (all the way)");
  return v;
}

// 1 his left, -1 his right, 0 both or neither said.
int side(Words& w) { return w.take("left") ? 1 : w.take("right") ? -1 : 0; }

template <class T>
std::string all_of(const T& list) {
  std::string out;
  for (const auto& x : list) out += (out.empty() ? "" : ", ") + std::string(x.word);
  return out;
}

void set(Direction& d, std::string layer, const face::Expression& goal, Kind kind = Kind::set) {
  FaceWord f;
  f.kind = kind;
  f.layer = std::move(layer);
  f.goal = goal;
  d.face.push_back(std::move(f));
}

void mood(Words& w, Direction& d, std::string_view name) {
  const int which = name == "smirk" ? side(w) : 0;
  face::Expression e = face::add({}, face::expression(name)->full, strength(w));
  if (which < 0)
    std::swap(e.corner[0], e.corner[1]), std::swap(e.brow[0], e.brow[1]),
        std::swap(e.lid[0], e.lid[1]);
  // `looks sad 0.4 and surprised 0.6`, `smiles and squints`: one mood of them all.
  for (FaceWord& f : d.face)
    if (f.layer == "mood") {
      f.goal = face::add(f.goal, e);
      return;
    }
  set(d, "mood", e);
}

const Mood* find(const auto& list, const std::string& word) {
  for (const Mood& m : list)
    if (m.word == word) return &m;
  return nullptr;
}

void brows(Words& w, Direction& d, double way) {
  const bool one = w.take("an") || w.take("one");
  int which = side(w);
  if (w.take("eyebrows")) {
  } else if (w.take("eyebrow")) {
    if (one && which == 0) which = 1;
  } else {
    return w.refuse(w.found() +
                    " where an eyebrow, left eyebrow, right eyebrow or eyebrows may; an arm: bends "
                    "left shoulder 90");
  }
  const double much = strength(w) * way;
  for (int i = 0; i < 2; i++) {
    if (which != 0 && i != (which > 0 ? 0 : 1)) continue;
    face::Expression e;
    e.brow[i] = much;
    set(d, i ? "brow right" : "brow left", e);
  }
}

void eyes(Words& w, Direction& d) {
  face::Expression e;
  if (w.take("at")) {
    d.places = w.places("who or what");
    return set(d, "eyes", e, Kind::eyes_at);
  }
  bool said = w.take("ahead");
  while (!said || !w.done()) {
    double* to = nullptr;
    double way = 1;
    if (w.take("left"))
      to = &e.look;
    else if (w.take("right"))
      to = &e.look, way = -1;
    else if (w.take("up"))
      to = &e.lift;
    else if (w.take("down"))
      to = &e.lift, way = -1;
    else if (said)
      break;
    else
      return w.refuse(w.found() + " where at, ahead, left, right, up or down may");
    *to = strength(w) * way;
    said = true;
  }
  set(d, "eyes", e);
}

// `face jaw 0.4`, `face left lid 0.5`.
void part(Words& w, Direction& d) {
  const int which = side(w);
  const std::string name = w.word("a part of the face");
  if (!w.wrong.empty()) return;
  std::string names;
  for (const face::Part& p : face::parts()) {
    names += (names.empty() ? "" : ", ") + std::string(p.name);
    if (p.name != name) continue;
    if (which != 0 && !p.pair) return w.refuse("there is one " + name + ", no left and right one");
    const double v = w.num("how far");
    if (w.wrong.empty() && (v < p.least || v > 1))
      w.refuse("the " + name + " goes from " + (p.least < 0 ? "-1" : "0") + " to 1");
    for (int i = 0; i < (p.pair ? 2 : 1); i++) {
      if (which != 0 && i != (which > 0 ? 0 : 1)) continue;
      face::Expression e;
      *p.of(e, i) = v;
      set(d, "part " + name + (i ? " right" : ""), e);
    }
    return;
  }
  w.refuse("a face has no \"" + name + "\" to move; it has " + names);
}

const Limb* limb(const auto& list, const std::string& word, bool& plural) {
  for (const Limb& l : list) {
    plural = !l.plural.empty() && word == l.plural;
    if (plural || word == l.word) return &l;
  }
  return nullptr;
}

void bends(Words& w, Direction& d) {
  const int which = side(w);
  bool plural = false;
  const std::string word = w.word("a joint");
  const Limb* l = limb(kJointWords, word, plural);
  if (!w.wrong.empty()) return;
  if (!l)
    return w.refuse("\"" + word + "\" is no joint that bends; there is " + all_of(kJointWords));
  if (!plural && which == 0 && !l->plural.empty())
    return w.refuse("say which: bends left " + word + " 60, or bends " + std::string(l->plural) +
                    " 60");
  constexpr double kDegree = core::kPi / 180;
  ragdoll::Bent b;
  b.part = l->part, b.side = which;
  bool said = w.number_next();
  if (said) b.flex = w.num("how many degrees") * kDegree;
  while (w.wrong.empty()) {
    if (w.take("sideways"))
      b.away = w.num("how many degrees") * kDegree;
    else if (w.take("twisted"))
      b.twist = w.num("how many degrees") * kDegree;
    else
      break;
    said = true;
  }
  if (!said) return w.refuse(w.found() + " where the degrees, sideways or twisted may");
  if (l->also != PartKind::kCount) {
    b.flex /= 2, b.away /= 2, b.twist /= 2;
    d.limbs.push_back(b);
    b.part = l->also;
  }
  d.limbs.push_back(b);
}

bool sizes(Words& w, Direction& d) {
  const bool sided = w.peek() == "left" || w.peek() == "right";
  const size_t at = w.i + (sided ? 1 : 0);
  if (at + 1 >= w.w.size() || w.w[at + 1] != "size") return false;
  const int which = side(w);
  bool plural = false;
  const std::string word = w.word("a part of the body");
  const Limb* l = limb(kSizeWords, word, plural);
  w.take("size");
  d.sized = true;
  if (!l) {
    w.refuse("\"" + word + "\" has no size of its own; there is " + all_of(kSizeWords));
    return true;
  }
  ragdoll::Bent b;
  b.part = l->part, b.side = which;
  b.size = w.positive("how big, times what it is");
  if (w.wrong.empty() && b.size > 5) w.refuse("5 times is the most");
  d.limbs.push_back(b);
  return true;
}

// One of the words that `and` may join; false when none stands there.
bool one(Words& w, Direction& d) {
  if (const Mood* m = find(kMoodWays, w.peek())) {
    w.i++;
    mood(w, d, m->word.substr(0, m->word.size() - 1));  // `smiles` is a smile
  } else if (const Mood* k = w.peek() == "looks" && w.i + 1 < w.w.size()
                                 ? find(kMoodLooks, w.w[w.i + 1])
                                 : nullptr) {
    w.i += 2;
    mood(w, d, k->word);
  } else if (const Mood* more = d.face.empty() ? nullptr : find(kMoodLooks, w.peek())) {
    w.i++;  // `looks sad and surprised`
    mood(w, d, more->word);
  } else if (w.take("squints")) {
    set(d, "squint", face::add({}, face::expression("squint")->full, strength(w)));
  } else if (w.take("raises")) {
    brows(w, d, 1);
  } else if (w.take("lowers")) {
    brows(w, d, -1);
  } else if (w.take("eyes")) {
    eyes(w, d);
  } else if (w.take("face")) {
    part(w, d);
  } else {
    return false;
  }
  return true;
}

}  // namespace

bool face_verb(Words& w, Direction& d) {
  const size_t first = w.i;
  d.verb = Verb::face;
  if (w.take("blinks")) {
    set(d, "", {}, Kind::blink);
  } else if (w.take("winks")) {
    face::Expression e;
    e.lid[side(w) < 0 ? 1 : 0] = 1;
    set(d, "", e, Kind::wink);
  } else if (w.take("stares")) {
    set(d, "", {}, Kind::stare);
  } else if (w.take("relaxes")) {
    set(d, "", {}, Kind::relax);
  } else if (w.take("bends")) {
    d.verb = Verb::bend;
    bends(w, d);
  } else if (sizes(w, d)) {
    d.verb = Verb::bend;
  } else if (one(w, d)) {
    while (w.wrong.empty() && w.peek() == "and" && w.w.size() > w.i + 1 &&
           w.w[w.i + 1] != "stays" && w.take("and"))
      if (!one(w, d))
        w.refuse(w.found() +
                 " where another look of the face may: smiles, frowns, squints, "
                 "raises, eyes, face, or a mood (" +
                 all_of(kMoodLooks) + ")");
  } else {
    w.i = first;
    d.verb = Verb::wait;
    return false;
  }
  return true;
}

}  // namespace ge::movie
