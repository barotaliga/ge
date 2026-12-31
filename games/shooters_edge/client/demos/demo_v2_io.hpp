// The replay v2 face's three IOs the walk runs over: the probe that checks a body walks whole, the
// packer that codes what it reads and the unpacker that writes back what it decodes; and the walk's
// entry, `walk_body`, built once for each in demo_v2_walk.cpp.
//
// ge:summary The replay v2 face's IOs: probe, packer and unpacker the walk runs over, and the
// ge:summary walk's entry
// ge:keywords replay-v2 face probe pack unpack io walk_body bytes internal
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_v2_test.cpp
#pragma once

#include "shooters_edge/client/demos/demo_v2_face.hpp"

namespace shooters_edge::client::detail::demo_v2 {

// THE IOS. Each gives the walk a field's value; the packer codes what it reads, the unpacker
// writes what it decodes, the probe only reads. `kLive` says the walk may update its memory.

struct Src {
  std::span<const uint8_t> b;
  size_t at = 0, end = 0;
  bool bad = false;
  uint32_t take(int n) {
    const auto un = static_cast<size_t>(n);
    if (at > end || end - at < un) {
      bad = true;
      at = end;
      return 0;
    }
    uint32_t v = 0;
    for (size_t i = 0; i < un; i++) v |= static_cast<uint32_t>(b[at + i]) << (8 * i);
    at += un;
    return v;
  }
};

struct Probe {
  static constexpr bool kLive = false;
  Src s;
  Shape own;
  double mark() const { return 0; }
  void spend(uint32_t, double) {}
  void part(DemoPart, double) {}
  Shape& shape(Face&) { return own; }
  bool ok() const { return !s.bad; }
  bool body_end(gr::Prob&) { return s.at >= s.end; }
  uint32_t byte(gr::ByteModel&, uint8_t) { return s.take(1); }
  uint32_t num(gr::IntModel&, int n, uint32_t) { return s.take(n); }
  uint32_t raw(int n) { return s.take(n); }
  int32_t fcoord(gr::IntModel&, gr::Prob&, int32_t) { return eighths(s.take(4)); }
  uint32_t guess16(gr::Prob&, uint32_t guess) {
    if (s.at + 2 <= s.end && (s.b[s.at] | s.b[s.at + 1] << 8) == static_cast<int>(guess)) {
      s.at += 2;
      return guess;
    }
    return kMissed;
  }
  size_t string(Face&) {
    const size_t from = s.at;
    while (s.at < s.end && s.b[s.at] != 0) s.at++;
    if (s.at >= s.end) {
      s.bad = true;
      return 0;
    }
    s.at++;
    return s.at - from - 1;
  }
  template <class Ctx>
  uint32_t pair16(gr::IntModel&, int32_t, gr::ByteModel&, Ctx) {
    return s.take(2);
  }
};

struct Pack {
  static constexpr bool kLive = true;
  Src s;
  gr::RangeWriter w;
  DemoPackReport* rep = nullptr;  // where the bits each message and part took are added up
  // The bits written so far, to a fraction of a bit: the bytes out and held, less what the range
  // has left.
  double mark() const {
    if (rep == nullptr) return 0;
    return 8.0 * static_cast<double>(w.out->size() + w.cache_size) -
           ge::core::libm::log2(static_cast<double>(w.range));
  }
  void spend(uint32_t id, double from) {
    if (rep != nullptr) rep->message_bytes[id & 255u] += (mark() - from) / 8;
  }
  void part(DemoPart k, double from) {
    if (rep != nullptr) rep->part_bytes[static_cast<size_t>(k)] += (mark() - from) / 8;
  }
  Shape& shape(Face& f) { return f.shape; }
  bool ok() const { return !s.bad; }
  bool body_end(gr::Prob& p) {
    const int bit = s.at >= s.end ? 1 : 0;
    gr::put_bit(w, p, bit);
    return bit != 0;
  }
  uint32_t byte(gr::ByteModel& m, uint8_t ctx) {
    const uint32_t v = s.take(1);
    gr::put_byte(w, m, ctx, static_cast<uint8_t>(v));
    return v;
  }
  uint32_t num(gr::IntModel& m, int n, uint32_t pred) {
    const uint32_t v = s.take(n);
    gr::put_int(w, m, wrap(v - pred, n));
    return v;
  }
  uint32_t raw(int n) {
    const uint32_t v = s.take(n);
    gr::put_raw(w, v, 8 * n);
    return v;
  }
  int32_t fcoord(gr::IntModel& m, gr::Prob& p, int32_t pred) {
    const uint32_t v = s.take(4);
    int32_t k = 0;
    if (exact_eighths(v, k)) {
      gr::put_bit(w, p, 0);
      gr::put_int(w, m,
                  static_cast<int32_t>(static_cast<uint32_t>(k) - static_cast<uint32_t>(pred)));
    } else {
      gr::put_bit(w, p, 1);
      gr::put_raw(w, v, 32);
    }
    return k;
  }
  // A 16-bit word guessed: one bit when it is the guess, else `kMissed` and nothing read.
  uint32_t guess16(gr::Prob& p, uint32_t guess) {
    const bool hit =
        s.at + 2 <= s.end && (s.b[s.at] | s.b[s.at + 1] << 8) == static_cast<int>(guess);
    gr::put_bit(w, p, hit ? 0 : 1);
    if (!hit) return kMissed;
    s.at += 2;
    return guess;
  }
  size_t string(Face& f) {
    Models& m = *f.m;
    const size_t from = s.at;
    while (s.at < s.end && s.b[s.at] != 0) s.at++;
    const auto str = s.b.subspan(from, s.at - from);
    s.at++;  // the 0
    std::string lits;
    std::vector<int32_t> nums;
    split(str, lits, nums);
    Texts& tx = f.texts;
    size_t pos = 0;
    while (pos < tx.mru.size() && tx.mru[pos].lits != lits) pos++;
    if (pos < tx.mru.size()) {
      gr::put_int(w, m.tpl, static_cast<int32_t>(pos + 1));
      tx.to_front(pos);
    } else {
      gr::put_int(w, m.tpl, 0);
      gr::put_int(w, m.tpl_count, static_cast<int32_t>(nums.size()));
      const Copy cp = f.coder >= 2 ? best_copy(tx, lits) : Copy{};
      size_t lo = 0, hi = lits.size();
      uint8_t prev = 0;
      if (f.coder >= 2) {
        gr::put_int(w, m.copy_ref, static_cast<int32_t>(cp.ref));
        if (cp.ref != 0) {
          gr::put_int(w, m.copy_pre, static_cast<int32_t>(cp.pre));
          gr::put_int(w, m.copy_suf, static_cast<int32_t>(cp.suf));
          gr::put_int(w, m.copy_mid, static_cast<int32_t>(lits.size() - cp.pre - cp.suf));
          lo = cp.pre;
          hi = lits.size() - cp.suf;
          if (cp.pre > 0) prev = static_cast<uint8_t>(lits[cp.pre - 1]);
        }
      }
      for (size_t k = lo; k < hi; k++) {
        gr::put_byte(w, m.text, prev, static_cast<uint8_t>(lits[k]));
        prev = static_cast<uint8_t>(lits[k]);
      }
      Template t;
      t.lits = std::move(lits);
      t.count = nums.size();
      tx.add(std::move(t));
    }
    Template& t = tx.mru[0];
    for (size_t j = 0; j < nums.size(); j++) {
      const int32_t pred = text_pred(f, t, j, nums[0]);
      gr::put_int(
          w, m.tnum[std::min<size_t>(j, 15)],
          static_cast<int32_t>(static_cast<uint32_t>(nums[j]) - static_cast<uint32_t>(pred)));
    }
    Texts::remember(t, nums, f.clock);
    return str.size();
  }
  // A 16-bit word as its low 9 bits (a number, against `pred`) and its top 7 (a byte under the
  // context `ctx` gives for the number).
  template <class Ctx>
  uint32_t pair16(gr::IntModel& nm, int32_t pred, gr::ByteModel& hm, Ctx ctx) {
    const uint32_t v = s.take(2);
    const uint32_t n = v & 511u;
    gr::put_int(w, nm, static_cast<int32_t>(n) - pred);
    gr::put_byte(w, hm, ctx(n), static_cast<uint8_t>(v >> 9));
    return v;
  }
};

struct Unpack {
  static constexpr bool kLive = true;
  gr::RangeReader r;
  std::vector<uint8_t>* out = nullptr;
  size_t body = 0;  // where the body being written starts
  bool fault = false;
  double mark() const { return 0; }
  void spend(uint32_t, double) {}
  void part(DemoPart, double) {}
  Shape& shape(Face& f) { return f.shape; }
  bool ok() const { return !r.bad && !fault && out->size() - body <= kMostBody; }
  bool body_end(gr::Prob& p) { return gr::get_bit(r, p) != 0 || !ok(); }
  void put(uint32_t v, int n) {
    for (int i = 0; i < n; i++) out->push_back(static_cast<uint8_t>(v >> (8 * i)));
  }
  uint32_t byte(gr::ByteModel& m, uint8_t ctx) {
    const uint32_t v = gr::get_byte(r, m, ctx);
    put(v, 1);
    return v;
  }
  uint32_t num(gr::IntModel& m, int n, uint32_t pred) {
    const uint32_t v = (pred + static_cast<uint32_t>(gr::get_int(r, m))) & mask_of(n);
    put(v, n);
    return v;
  }
  uint32_t raw(int n) {
    const uint32_t v = gr::get_raw(r, 8 * n);
    put(v, n);
    return v;
  }
  int32_t fcoord(gr::IntModel& m, gr::Prob& p, int32_t pred) {
    if (gr::get_bit(r, p) == 0) {
      const auto k = static_cast<int32_t>(static_cast<uint32_t>(pred) +
                                          static_cast<uint32_t>(gr::get_int(r, m)));
      put(std::bit_cast<uint32_t>(static_cast<float>(k) * 0.125f), 4);
      return k;
    }
    const uint32_t v = gr::get_raw(r, 32);
    put(v, 4);
    return eighths(v);
  }
  uint32_t guess16(gr::Prob& p, uint32_t guess) {
    if (gr::get_bit(r, p) != 0) return kMissed;
    put(guess, 2);
    return guess;
  }
  size_t string(Face& f) {
    Models& m = *f.m;
    Texts& tx = f.texts;
    const int32_t pos = gr::get_int(r, m.tpl);
    if (pos < 0 || static_cast<size_t>(pos) > tx.mru.size()) {
      fault = true;
      return 0;
    }
    if (pos > 0) {
      tx.to_front(static_cast<size_t>(pos) - 1);
    } else {
      const int32_t count = gr::get_int(r, m.tpl_count);
      if (count < 0 || static_cast<size_t>(count) > kMostNumbers) {
        fault = true;
        return 0;
      }
      Template t;
      t.count = static_cast<size_t>(count);
      const int32_t ref = f.coder >= 2 ? gr::get_int(r, m.copy_ref) : 0;
      if (ref < 0 || static_cast<size_t>(ref) > std::min(tx.mru.size(), kCopyFrom)) {
        fault = true;
        return 0;
      }
      if (ref == 0) {
        uint8_t prev = 0;
        for (size_t ends = 0; ends <= t.count && ok();) {
          const uint8_t c = gr::get_byte(r, m.text, prev);
          t.lits += static_cast<char>(c);
          prev = c;
          if (c == 0) ends++;
          if (t.lits.size() > kMostBody) fault = true;
        }
      } else {  // the copy's start, the middle spelled, the copy's end
        const std::string& src = tx.mru[static_cast<size_t>(ref) - 1].lits;
        const int32_t pre = gr::get_int(r, m.copy_pre);
        const int32_t suf = gr::get_int(r, m.copy_suf);
        const int32_t mid = gr::get_int(r, m.copy_mid);
        if (pre < 0 || suf < 0 || mid < 0 ||
            static_cast<size_t>(pre) + static_cast<size_t>(suf) > src.size() ||
            static_cast<uint32_t>(mid) > kMostBody) {
          fault = true;
          return 0;
        }
        t.lits.assign(src, 0, static_cast<size_t>(pre));
        uint8_t prev = pre > 0 ? static_cast<uint8_t>(t.lits.back()) : 0;
        for (int32_t k = 0; k < mid && ok(); k++) {
          const uint8_t c = gr::get_byte(r, m.text, prev);
          t.lits += static_cast<char>(c);
          prev = c;
        }
        t.lits.append(src, src.size() - static_cast<size_t>(suf), static_cast<size_t>(suf));
        if (static_cast<size_t>(std::count(t.lits.begin(), t.lits.end(), '\0')) != t.count + 1)
          fault = true;
      }
      if (!ok()) return 0;
      tx.add(std::move(t));
    }
    Template& t = tx.mru[0];
    std::vector<int32_t> nums(t.count);
    for (size_t j = 0; j < t.count; j++) {
      const int32_t pred = text_pred(f, t, j, j == 0 ? 0 : nums[0]);
      nums[j] = static_cast<int32_t>(
          static_cast<uint32_t>(pred) +
          static_cast<uint32_t>(gr::get_int(r, m.tnum[std::min<size_t>(j, 15)])));
    }
    const size_t from = out->size();
    size_t j = 0;
    for (const char c : t.lits) {
      if (c != 0) {
        out->push_back(static_cast<uint8_t>(c));
      } else if (j < nums.size()) {
        const std::string d = std::to_string(nums[j++]);
        out->insert(out->end(), d.begin(), d.end());
      }
    }
    const size_t len = out->size() - from;
    out->push_back(0);
    Texts::remember(t, nums, f.clock);
    return len;
  }
  template <class Ctx>
  uint32_t pair16(gr::IntModel& nm, int32_t pred, gr::ByteModel& hm, Ctx ctx) {
    const int32_t n = pred + gr::get_int(r, nm);
    if (n < 0 || n > 511) {
      fault = true;
      return 0;
    }
    const uint32_t hi = gr::get_byte(r, hm, ctx(static_cast<uint32_t>(n)));
    if (hi > 127) fault = true;
    const uint32_t v = static_cast<uint32_t>(n) | (hi & 127u) << 9;
    put(v, 2);
    return v;
  }
};

template <class IO>
void bytes(IO& io, gr::ByteModel& m, size_t n) {
  uint32_t prev = 0;
  for (size_t i = 0; i < n && io.ok(); i++) prev = io.byte(m, static_cast<uint8_t>(prev));
}

// One record's body walked, message by message (demo_v2_walk.cpp, built for the three IOs).
template <class IO>
bool walk_body(IO& io, Face& f, uint32_t type);

}  // namespace shooters_edge::client::detail::demo_v2
