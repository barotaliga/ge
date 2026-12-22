// The map compiler's tree, its split (tree.hpp § The tree): which plane each node takes and the
// pieces cut by it, node by node.
//
// A bot map's space is this tree over tens of thousands of brushes, more than a million nodes, so
// the pieces are kept for the walk rather than for reading: every piece's corners and sides lie in
// three stacks a node pushes its children's onto and pops, so a node allocates nothing; and each
// piece's box is read before its corners, since most pieces are wholly on one side of a plane.
// Below the first few cuts the parts of the map have nothing to do with each other: each is a tree
// of its own, built beside the others and put in its place after, its nodes numbered as one walk
// would have.
//
// ge:summary Defines build_tree: the split plane chosen, pieces cut on stacks, no allocation a node
// ge:keywords map-compiler bsp split-plane choose-split brush-bsp build_tree piece-stack
// ge:skill brush perf
// ge:test tests/brush_compile_test.cpp
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <span>
#include <thread>
#include <utility>
#include <vector>

#include "brush/compile/tree.hpp"
#include "brush/own_threads.hpp"

namespace ge::brush::mapc {

namespace {

constexpr double kBrushEps = 0.1;  // a piece reaching less than this past a plane does not cross it
// A box's reach is worked out another way than its corners', so it is only believed this far from
// the line (map units; the rounding is a millionth of it).
constexpr double kBoxSlack = 1e-6;
// Past this many pieces a node weighs only `kFewPlanes` of its planes.
constexpr size_t kManyPieces = 64, kFewPlanes = 48;
// A node of no more pieces than this is a part built on its own.
constexpr size_t kPartPieces = 256;

// A piece's side: its corners are `corners` from `first` in the stack of corners.
struct Side {
  int plane = 0;  // oriented id, facing out of the piece
  int texinfo = -1;
  uint32_t first = 0, corners = 0;
  bool tested = false;
};

struct Chunk {
  uint32_t first_side = 0, sides = 0;
  uint32_t first_corner = 0, corners = 0;  // every side's, one after another
  uint32_t contents = kSolid;
  int brush = 0;
};

// Pieces on a stack; `box[k]` and `box[3 + k]` hold each piece's least and greatest along axis k.
struct Stack {
  std::vector<V3> corners;
  std::vector<Side> sides;
  std::vector<Chunk> chunks;
  std::vector<double> box[6];

  struct Mark {
    size_t corners, sides, chunks;
  };
  Mark mark() const { return {corners.size(), sides.size(), chunks.size()}; }
  void back_to(const Mark& m) {
    corners.resize(m.corners);
    sides.resize(m.sides);
    chunks.resize(m.chunks);
    for (std::vector<double>& b : box) b.resize(m.chunks);
  }

  void open(uint32_t contents, int brush) {
    Chunk c;
    c.first_side = uint32_t(sides.size());
    c.first_corner = uint32_t(corners.size());
    c.contents = contents;
    c.brush = brush;
    chunks.push_back(c);
  }
  void add_side(int plane, std::span<const V3> w, int texinfo, bool tested) {
    sides.push_back({plane, texinfo, uint32_t(corners.size()), uint32_t(w.size()), tested});
    corners.insert(corners.end(), w.begin(), w.end());
  }
  // The piece opened last, whole: its counts and its box.
  void close() {
    Chunk& c = chunks.back();
    c.sides = uint32_t(sides.size()) - c.first_side;
    c.corners = uint32_t(corners.size()) - c.first_corner;
    V3 lo = {1e30, 1e30, 1e30}, hi = {-1e30, -1e30, -1e30};
    for (size_t i = c.first_corner; i < corners.size(); ++i) {
      for (size_t k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], corners[i][k]);
        hi[k] = std::max(hi[k], corners[i][k]);
      }
    }
    for (size_t k = 0; k < 3; ++k) {
      box[k].push_back(lo[k]);
      box[3 + k].push_back(hi[k]);
    }
  }
  // Piece `i` of `from` as it is.
  void copy(const Stack& from, size_t i) {
    const Chunk c = from.chunks[i];
    open(c.contents, c.brush);
    const auto first = ptrdiff_t(c.first_corner);
    // By index, not iterator: `from` may be this stack, moved as it grows.
    const size_t to = corners.size();
    corners.resize(to + c.corners);
    std::copy_n(from.corners.begin() + first, c.corners, corners.begin() + ptrdiff_t(to));
    for (size_t k = 0; k < c.sides; ++k) {
      Side s = from.sides[c.first_side + k];
      s.first = s.first - c.first_corner + uint32_t(to);
      sides.push_back(s);
    }
    chunks.back().sides = c.sides;
    chunks.back().corners = c.corners;
    for (std::vector<double>& b : box) {
      const size_t axis = size_t(&b - box);
      b.push_back(from.box[axis][i]);
    }
  }
  std::span<const V3> winding(const Side& s) const { return {corners.data() + s.first, s.corners}; }
};

// The least and greatest distance of a piece's corners from `pl`.
void reach(const Stack& st, size_t i, const PlaneD& pl, double* lo, double* hi) {
  *lo = 1e30;
  *hi = -1e30;
  const Chunk& c = st.chunks[i];
  for (size_t k = c.first_corner; k < size_t(c.first_corner) + c.corners; ++k) {
    const double d = dist(pl, st.corners[k]);
    *lo = std::min(*lo, d);
    *hi = std::max(*hi, d);
  }
}

// Where a box's middle and its furthest corner stand to a plane.
struct BoxReach {
  double middle, half;
};
BoxReach box_reach(const Stack& st, size_t i, const PlaneD& pl) {
  double middle = -pl.d, half = 0;
  for (size_t k = 0; k < 3; ++k) {
    const double lo = st.box[k][i], hi = st.box[3 + k][i];
    middle += pl.n[k] * (lo + hi) * 0.5;
    half += std::fabs(pl.n[k]) * (hi - lo) * 0.5;
  }
  return {middle, half};
}

// How far the whole tree is, by the shares of its leaves, and whether the caller wants it still;
// the caller is only ever asked on its own thread.
class Asked {
 public:
  explicit Asked(const Onward& onward) : onward_(onward) {}
  // Another `share` done; false when the work was given up.
  bool more(double share) {
    if (!onward_) return true;
    double done = 0;
    {
      const std::lock_guard<std::mutex> hold(lock_);
      done = done_ += share;
    }
    if (std::this_thread::get_id() == caller_ && !onward_(done)) on_ = false;
    return on_;
  }
  bool on() const { return on_; }

 private:
  const Onward& onward_;
  const std::thread::id caller_ = std::this_thread::get_id();
  std::mutex lock_;
  double done_ = 0;
  std::atomic<bool> on_{true};
};

// The nodes of a tree while it is built, as little of each as the walk finds out; what follows from
// its parent is filled in when it is put in its place.
struct Cuts {
  struct Cut {
    int plane = -1;           // canonical index; -1 a leaf
    int child[2] = {-1, -1};  // in front, behind
    uint32_t contents = kEmpty;
    uint32_t first_brush = 0, brushes = 0;  // a leaf's, in `brushes`
  };
  std::vector<Cut> nodes;
  std::vector<int> brushes;
};

// A node left to be built as a tree of its own: its pieces, its box and its share of the time.
struct Part {
  int node = 0;  // in the tree above
  Stack pieces;
  double share = 0;
  Cuts cuts;  // numbered from its own top
};

class Splitter {
 public:
  // Nodes go into `cuts`; with `parts` every small enough node is left there, unbuilt.
  Splitter(const Planes& planes, Cuts* cuts, Asked* asked, std::vector<Part>* parts)
      : planes_(planes), cuts_(*cuts), asked_(*asked), parts_(parts), seen_(planes.size(), 0) {}

  void run(Stack pieces, double share) {
    st_ = std::move(pieces);
    node(0, share);
  }

 private:
  int node(size_t first, double share);
  int choose(size_t first);
  int64_t weigh(size_t first, int plane, int64_t best);
  void cut(size_t i, int plane, const PlaneD& pl, int type);

  const Planes& planes_;
  Cuts& cuts_;
  Asked& asked_;
  std::vector<Part>* parts_;
  Stack st_;                    // the walk's: a node's pieces are the ones from `first` to the top
  Stack fronts_;                // a node's front pieces while its back ones are pushed
  std::vector<uint64_t> seen_;  // by plane: the last look at a node's sides that met it
  uint64_t look_ = 0;
  // Kept between calls for their room only.
  std::vector<int> planes_tried_, axial_, weighed_;
  std::vector<uint32_t> unsure_;
  Winding side_, front_, back_, mid_, spare_;
};

// A split's score: 5 a piece cut, the unevenness of the sides, 5 more off the axes. Answers `best`
// or more as soon as it is sure to be no better.
int64_t Splitter::weigh(size_t first, int plane, int64_t best) {
  const PlaneD& pl = planes_.canonical(plane);
  const int type = planes_.type(plane);
  const size_t n = st_.chunks.size();
  int64_t front = 0, back = 0, cuts = 0;
  if (type < 3) {
    const double* lo = st_.box[size_t(type)].data();
    const double* hi = st_.box[3 + size_t(type)].data();
    for (size_t i = first; i < n; ++i) {
      const bool f = lo[i] > pl.d - kBrushEps || lo[i] - pl.d > -kBrushEps;
      const bool b = hi[i] < pl.d + kBrushEps || hi[i] - pl.d < kBrushEps;
      front += f ? 1 : 0;
      back += !f && b ? 1 : 0;
    }
    cuts = int64_t(n - first) - front - back;
    return 5 * cuts + std::llabs(front - back);
  }
  unsure_.resize(n - first);
  size_t unsure = 0;
  const double* b[6];
  for (size_t k = 0; k < 6; ++k) b[k] = st_.box[k].data();
  const V3 h = {pl.n[0] * 0.5, pl.n[1] * 0.5, pl.n[2] * 0.5};
  const V3 a = {std::fabs(h[0]), std::fabs(h[1]), std::fabs(h[2])};
  for (size_t i = first; i < n; ++i) {
    const double middle =
        h[0] * (b[0][i] + b[3][i]) + h[1] * (b[1][i] + b[4][i]) + h[2] * (b[2][i] + b[5][i]) - pl.d;
    const double half =
        a[0] * (b[3][i] - b[0][i]) + a[1] * (b[4][i] - b[1][i]) + a[2] * (b[5][i] - b[2][i]);
    const int f = middle - half > kBoxSlack - kBrushEps ? 1 : 0;
    const int r = middle + half < -kBoxSlack - kBrushEps ? 1 : 0;
    front += f;
    back += r;
    unsure_[unsure] = uint32_t(i);
    unsure += size_t(1 - (f | r));
  }
  // Each piece not known yet is cut (5) or moves the unevenness by one.
  if (5 + std::llabs(front - back) - int64_t(unsure) >= best) return best;
  for (size_t k = 0; k < unsure; ++k) {
    double lo = 0, hi = 0;
    reach(st_, unsure_[k], pl, &lo, &hi);
    if (lo > -kBrushEps) {
      ++front;
    } else if (hi < kBrushEps) {
      ++back;
    } else if (5 * ++cuts + 5 >= best) {
      return best;
    }
  }
  return 5 * cuts + std::llabs(front - back) + 5;
}

int Splitter::choose(size_t first) {
  const size_t pieces = st_.chunks.size() - first;
  if (pieces == 0) return -1;
  for (int pass = 0; pass < 2; ++pass) {
    std::vector<int>& cands = planes_tried_;
    cands.clear();
    ++look_;
    for (size_t k = st_.chunks[first].first_side; k < st_.sides.size(); ++k) {
      const Side& s = st_.sides[k];
      if (s.tested || (pass == 0 && s.texinfo < 0)) continue;
      uint64_t& seen = seen_[size_t(s.plane >> 1)];
      if (seen == look_) continue;
      seen = look_;
      cands.push_back(s.plane >> 1);
    }
    if (cands.empty()) continue;
    std::sort(cands.begin(), cands.end());
    if (cands.size() == 1) return cands.front();
    if (pieces > kManyPieces) {
      // Axial planes first when there are any.
      axial_.clear();
      for (const int c : cands) {
        if (planes_.type(c) < 3) axial_.push_back(c);
      }
      if (!axial_.empty()) cands.swap(axial_);
      if (cands.size() > kFewPlanes) {
        weighed_.clear();
        for (size_t i = 0; i < kFewPlanes; ++i) {
          weighed_.push_back(cands[i * cands.size() / kFewPlanes]);
        }
        cands.swap(weighed_);
      }
    }
    int best = -1;
    int64_t best_score = INT64_MAX;
    for (const int c : cands) {
      const int64_t score = weigh(first, c, best_score);
      if (score < best_score) {
        best = c;
        best_score = score;
      }
    }
    return best;
  }
  return -1;
}

// Piece `i` by canonical plane `plane`: its part behind onto the walk's stack, its part in front
// onto `fronts_`; a part that does not close is dropped.
void Splitter::cut(size_t i, int plane, const PlaneD& pl, int type) {
  double lo = 0, hi = 0;
  if (type < 3) {
    lo = st_.box[size_t(type)][i] - pl.d;
    hi = st_.box[3 + size_t(type)][i] - pl.d;
  } else {
    const BoxReach box = box_reach(st_, i, pl);
    if (box.middle + box.half < kBrushEps - kBoxSlack) {
      hi = -kBrushEps;
    } else if (box.middle - box.half > kBrushEps + kBoxSlack) {
      lo = hi = 2 * kBrushEps;
    } else {
      reach(st_, i, pl, &lo, &hi);
    }
  }
  if (hi < kBrushEps) {
    st_.copy(st_, i);
    return;
  }
  if (lo > -kBrushEps) {
    fronts_.copy(st_, i);
    return;
  }
  const Chunk c = st_.chunks[i];
  mid_ = base_winding(pl);
  for (size_t k = 0; k < c.sides; ++k) {
    if (!clip_in_place(&mid_, planes_.oriented(st_.sides[c.first_side + k].plane), 0, &spare_))
      break;
  }
  if (tiny(mid_)) {
    if (hi > -lo) {
      fronts_.copy(st_, i);
    } else {
      st_.copy(st_, i);
    }
    return;
  }
  const Stack::Mark front_mark = fronts_.mark(), back_mark = st_.mark();
  fronts_.open(c.contents, c.brush);
  st_.open(c.contents, c.brush);
  for (size_t k = 0; k < c.sides; ++k) {
    const Side s = st_.sides[c.first_side + k];
    const std::span<const V3> w = st_.winding(s);
    side_.assign(w.begin(), w.end());
    split_winding(side_, pl, kOnEps, &front_, &back_);
    if (!tiny(front_)) fronts_.add_side(s.plane, front_, s.texinfo, s.tested);
    if (!tiny(back_)) st_.add_side(s.plane, back_, s.texinfo, s.tested);
  }
  st_.add_side(plane * 2, mid_, -1, true);
  std::reverse(mid_.begin(), mid_.end());
  fronts_.add_side(plane * 2 + 1, mid_, -1, true);
  fronts_.close();
  st_.close();
  // Fewer than four sides close nothing.
  if (fronts_.chunks.back().sides < 4) fronts_.back_to(front_mark);
  if (st_.chunks.back().sides < 4) st_.back_to(back_mark);
}

// The node over the pieces from `first` to the top of the walk's stack, and all below it; `share`
// is its part of the whole tree's time, split between its children by their pieces.
int Splitter::node(size_t first, double share) {
  const int id = int(cuts_.nodes.size());
  cuts_.nodes.emplace_back();
  if (!asked_.on()) return id;
  if (parts_ != nullptr && st_.chunks.size() - first <= kPartPieces) {
    Part part;
    part.node = id;
    part.share = share;
    for (size_t i = first; i < st_.chunks.size(); ++i) part.pieces.copy(st_, i);
    parts_->push_back(std::move(part));
    return id;
  }
  const int split = choose(first);
  if (split < 0) {
    Cuts::Cut& leaf = cuts_.nodes[size_t(id)];
    const auto from = ptrdiff_t(cuts_.brushes.size());
    for (size_t i = first; i < st_.chunks.size(); ++i) {
      leaf.contents = std::max(leaf.contents, st_.chunks[i].contents);
      cuts_.brushes.push_back(st_.chunks[i].brush);
    }
    std::sort(cuts_.brushes.begin() + from, cuts_.brushes.end());
    cuts_.brushes.erase(std::unique(cuts_.brushes.begin() + from, cuts_.brushes.end()),
                        cuts_.brushes.end());
    leaf.first_brush = uint32_t(from);
    leaf.brushes = uint32_t(cuts_.brushes.size()) - leaf.first_brush;
    asked_.more(share);
    return id;
  }
  const PlaneD pl = planes_.canonical(split);
  const int type = planes_.type(split);
  const Stack::Mark mine = st_.mark();
  fronts_.back_to({0, 0, 0});
  for (size_t i = first; i < mine.chunks; ++i) cut(i, split, pl, type);
  const Stack::Mark backs = st_.mark();
  for (size_t i = 0; i < fronts_.chunks.size(); ++i) st_.copy(fronts_, i);
  for (size_t k = mine.sides; k < st_.sides.size(); ++k) {
    if ((st_.sides[k].plane >> 1) == split) st_.sides[k].tested = true;
  }
  const size_t behind = backs.chunks - mine.chunks, before = st_.chunks.size() - backs.chunks;
  const double in_front = share * (double(before) + 1) / double(before + behind + 2);
  cuts_.nodes[size_t(id)].plane = split;
  const int f = node(backs.chunks, in_front);
  st_.back_to(backs);
  const int b = node(mine.chunks, share - in_front);
  st_.back_to(mine);
  cuts_.nodes[size_t(id)].child[0] = f;
  cuts_.nodes[size_t(id)].child[1] = b;
  return id;
}

// `top` with every part's nodes in its node's place, numbered as they would have been in one walk:
// each node before all below it, and those in front before those behind. The parts are let go of on
// the way.
void put_together(const Cuts& top, std::vector<Part>& parts, const Planes& planes, Tree* tree) {
  std::vector<int> moved(top.nodes.size(), 0);  // a top node's number in the whole
  size_t total = 0;
  for (size_t n = 0, p = 0; n < top.nodes.size(); ++n) {
    moved[n] = int(total);
    const bool part = p < parts.size() && size_t(parts[p].node) == n;
    total += part ? parts[p++].cuts.nodes.size() : 1;
  }
  std::vector<Node>& nodes = tree->nodes;
  nodes.reserve(total + 1);  // and the outside, which the portals add
  nodes.resize(total);
  nodes[0].lo = tree->lo;
  nodes[0].hi = tree->hi;
  size_t at = 0;
  const auto place = [&](const Cuts& from, const Cuts::Cut& c, int in_front, int behind) {
    Node& node = nodes[at++];
    node.plane = c.plane;
    node.contents = c.contents;
    if (c.plane < 0) {
      const auto first = from.brushes.begin() + ptrdiff_t(c.first_brush);
      node.brushes.assign(first, first + ptrdiff_t(c.brushes));
      return;
    }
    node.child[0] = in_front;
    node.child[1] = behind;
    // The children's boxes: the node's own, cut where its plane is axial.
    Node &f = nodes[size_t(in_front)], &b = nodes[size_t(behind)];
    f.lo = b.lo = node.lo;
    f.hi = b.hi = node.hi;
    const auto axis = size_t(planes.type(c.plane));
    if (axis >= 3) return;
    const double d = planes.canonical(c.plane).d;
    f.lo[axis] = std::max(node.lo[axis], d);
    b.hi[axis] = std::min(node.hi[axis], d);
  };
  size_t p = 0;
  for (size_t n = 0; n < top.nodes.size(); ++n) {
    if (p < parts.size() && size_t(parts[p].node) == n) {
      const Cuts below = std::move(parts[p++].cuts);
      for (const Cuts::Cut& c : below.nodes)
        place(below, c, c.child[0] + moved[n], c.child[1] + moved[n]);
      continue;
    }
    const Cuts::Cut& c = top.nodes[n];
    if (c.plane < 0)
      place(top, c, -1, -1);
    else
      place(top, c, moved[size_t(c.child[0])], moved[size_t(c.child[1])]);
  }
}

}  // namespace

bool build_tree(std::vector<Piece> pieces, const V3& lo, const V3& hi, Planes* planes, Tree* tree,
                const Onward& onward, size_t threads) {
  tree->nodes.clear();
  tree->lo = lo;
  tree->hi = hi;
  tree->head = 0;
  Stack all;
  for (const Piece& p : pieces) {
    all.open(p.contents, p.brush);
    for (const Piece::PSide& s : p.sides) all.add_side(s.plane, s.w, s.texinfo, s.tested);
    all.close();
  }
  std::vector<Piece>().swap(pieces);
  Asked asked(onward);
  Cuts top;
  std::vector<Part> parts;
  Splitter(*planes, &top, &asked, &parts).run(std::move(all), 1);
  on_own_threads(
      parts.size(),
      [&](size_t i) {
        Part& part = parts[i];
        Splitter(*planes, &part.cuts, &asked, nullptr).run(std::move(part.pieces), part.share);
        part.pieces = {};
      },
      threads);
  if (!asked.on()) return false;
  put_together(top, parts, *planes, tree);
  return true;
}

}  // namespace ge::brush::mapc
