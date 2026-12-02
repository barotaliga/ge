// The adaptive code's tree and its two uses. The tree keeps every node in ONE ORDER, lightest
// first (`lighter`/`heavier` neighbours): nodes of one weight stand together as a BLOCK, and each
// block knows its LEADER, the last of it. Counting a node (`count`) first trades it with its
// block's leader, in the tree and in the order, so that adding one to its weight keeps the order
// sorted; then it moves into the next block or starts one, and its parent is counted in turn.
// The order of every step is the protocol: two ends that differ in one trade disagree on every
// path after it. It is held by packed bytes the original program wrote
// (tests/shooters_edge_q3_adaptive_test.cpp).
//
// The counting procedure follows the adaptive coder of Quake III Arena's source release step for
// step: Copyright (C) 1999-2005 Id Software, Inc., GPL-2.0-or-later.
//
// ge:summary Quake III Arena's adaptive byte packing: the tree, its counting, pack and unpack
// ge:keywords q3 adaptive huffman tree block leader count trade pack unpack connect
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_adaptive_test.cpp
#include "shooters_edge/q3/server/q3_adaptive.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace shooters_edge::net {

namespace {

constexpr int16_t kNone = -1;
constexpr int kNotSent = 256;                // the leaf "a byte value not sent before"
constexpr int kInner = 257;                  // a node with two children
constexpr int kMostNodes = 2 * 256 + 1;      // that leaf, and a leaf and an inner node a byte value

struct Node {
  int16_t parent = kNone, left = kNone, right = kNone;
  int16_t lighter = kNone, heavier = kNone;  // its neighbours in the order
  int16_t block = kNone;                     // the block of its weight
  int16_t symbol = kNotSent;
  uint32_t weight = 0;
};

struct Tree {
  std::array<Node, kMostNodes> nodes;
  int node_count = 1;  // node 0 is the not-sent leaf, the lightest for good
  int16_t root = 0;
  std::array<int16_t, 257> leaf;                // each symbol's leaf, kNone before it is sent
  std::array<int16_t, kMostNodes> leader;       // each block's last node
  std::array<int16_t, kMostNodes> spare_block;  // blocks given back
  int spare_count = 0, block_count = 0;

  Tree() {
    leaf.fill(kNone);
    leaf[kNotSent] = 0;
  }

  int16_t new_block(int16_t first) {
    const int16_t b = spare_count > 0 ? spare_block[size_t(--spare_count)] : int16_t(block_count++);
    leader[size_t(b)] = first;
    return b;
  }
  Node& at(int16_t n) { return nodes[size_t(n)]; }

  // `a` and `b` trade places in the tree.
  void trade_places(int16_t a, int16_t b) {
    const int16_t pa = at(a).parent, pb = at(b).parent;
    if (pa != kNone)
      (at(pa).left == a ? at(pa).left : at(pa).right) = b;
    else
      root = b;
    if (pb != kNone)
      (at(pb).left == b ? at(pb).left : at(pb).right) = a;
    else
      root = a;
    at(a).parent = pb;
    at(b).parent = pa;
  }

  // `a` and `b` trade places in the order.
  void trade_ranks(int16_t a, int16_t b) {
    std::swap(at(a).heavier, at(b).heavier);
    std::swap(at(a).lighter, at(b).lighter);
    if (at(a).heavier == a) at(a).heavier = b;  // they stood side by side
    if (at(b).heavier == b) at(b).heavier = a;
    if (at(a).heavier != kNone) at(at(a).heavier).lighter = a;
    if (at(b).heavier != kNone) at(at(b).heavier).lighter = b;
    if (at(a).lighter != kNone) at(at(a).lighter).heavier = a;
    if (at(b).lighter != kNone) at(at(b).lighter).heavier = b;
  }

  // One more of `n`, and of every node above it.
  void count(int16_t n) {
    if (n == kNone) return;
    const auto same_weight = [this](int16_t a, int16_t b) {
      return b != kNone && at(b).weight == at(a).weight;
    };
    if (same_weight(n, at(n).heavier)) {
      const int16_t first = leader[size_t(at(n).block)];
      if (first != at(n).parent) trade_places(first, n);
      trade_ranks(first, n);
    }
    // Leave the block: its leader is now the node below, or the block is empty.
    if (same_weight(n, at(n).lighter)) {
      leader[size_t(at(n).block)] = at(n).lighter;
    } else {
      leader[size_t(at(n).block)] = kNone;
      spare_block[size_t(spare_count++)] = at(n).block;
    }
    at(n).weight++;
    at(n).block = same_weight(n, at(n).heavier) ? at(at(n).heavier).block : new_block(n);
    if (at(n).parent == kNone) return;
    count(at(n).parent);
    // A parent never stands below its child.
    if (at(n).lighter == at(n).parent) {
      trade_ranks(n, at(n).parent);
      if (leader[size_t(at(n).block)] == n) leader[size_t(at(n).block)] = at(n).parent;
    }
  }

  // A node of weight 1 put in the order right above the not-sent leaf.
  int16_t add_lightest(int symbol) {
    const int16_t n = int16_t(node_count++);
    Node& node = at(n);
    node.symbol = int16_t(symbol);
    node.weight = 1;
    const int16_t above = at(0).heavier;
    node.heavier = above;
    if (above != kNone) at(above).lighter = n;
    node.block = above != kNone && at(above).weight == 1 ? at(above).block : new_block(n);
    at(0).heavier = n;
    node.lighter = 0;
    return n;
  }

  // `symbol` was sent: count it, growing the tree by its leaf the first time.
  void sent(uint8_t symbol) {
    if (leaf[symbol] != kNone) {
      count(leaf[symbol]);
      return;
    }
    // The not-sent leaf's place is taken by an inner node holding it and the new leaf.
    const int16_t inner = add_lightest(kInner);
    const int16_t fresh = add_lightest(symbol);
    const int16_t above = at(0).parent;
    if (above != kNone)
      (at(above).left == 0 ? at(above).left : at(above).right) = inner;
    else
      root = inner;
    at(inner).right = fresh;
    at(inner).left = 0;
    at(inner).parent = above;
    at(0).parent = at(fresh).parent = inner;
    leaf[symbol] = fresh;
    count(above);
  }
};

struct BitsOut {
  std::vector<uint8_t>& out;
  size_t bit;
  void put(int v) {
    if ((bit & 7) == 0) out.push_back(0);
    out[bit >> 3] |= uint8_t(v << (bit & 7));
    bit++;
  }
};

struct BitsIn {
  std::span<const uint8_t> in;
  size_t bit;
  int get() {
    const size_t byte = bit >> 3;
    const int v = byte < in.size() ? (in[byte] >> (bit & 7)) & 1 : 0;
    bit++;
    return v;
  }
};

// The path from the root to `n`.
void put_path(Tree& t, int16_t n, BitsOut& w) {
  bool turns[kMostNodes];
  int depth = 0;
  for (int16_t child = n, up = t.at(n).parent; up != kNone; child = up, up = t.at(up).parent)
    turns[depth++] = t.at(up).right == child;
  while (depth > 0) w.put(turns[--depth] ? 1 : 0);
}

}  // namespace

std::vector<uint8_t> q3_adaptive_pack(std::span<const uint8_t> plain) {
  std::vector<uint8_t> out;
  if (plain.empty() || plain.size() > kQ3AdaptiveMost) return out;
  out.reserve(plain.size() + 3);
  out.push_back(uint8_t(plain.size() >> 8));
  out.push_back(uint8_t(plain.size()));
  Tree tree;
  BitsOut w{out, 16};
  for (const uint8_t symbol : plain) {
    if (tree.leaf[symbol] == kNone) {
      put_path(tree, 0, w);
      for (int i = 7; i >= 0; i--) w.put((symbol >> i) & 1);
    } else {
      put_path(tree, tree.leaf[symbol], w);
    }
    tree.sent(symbol);
  }
  if ((w.bit & 7) == 0) out.push_back(0);  // § THE PACKED FORM
  return out;
}

std::vector<uint8_t> q3_adaptive_unpack(std::span<const uint8_t> packed, size_t room, bool& cut) {
  cut = packed.size() < 2;
  if (cut) return {};
  std::vector<uint8_t> out(std::min(size_t(packed[0]) * 256 + packed[1], room), 0);
  Tree tree;
  BitsIn r{packed, 16};
  for (uint8_t& byte : out) {
    // A read may start on the byte past the packed form's end, never further.
    if ((r.bit >> 3) > packed.size()) {
      cut = true;
      break;
    }
    int16_t n = tree.root;
    while (n != kNone && tree.at(n).symbol == kInner) n = r.get() ? tree.at(n).right : tree.at(n).left;
    int symbol = n == kNone ? 0 : tree.at(n).symbol;
    if (symbol == kNotSent) {
      symbol = 0;
      for (int i = 0; i < 8; i++) symbol = symbol << 1 | r.get();
    }
    byte = uint8_t(symbol);
    tree.sent(byte);
  }
  return out;
}

}  // namespace shooters_edge::net
