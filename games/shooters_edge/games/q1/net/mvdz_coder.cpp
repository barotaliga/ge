// MVDZ's coder (mvdz_coder.hpp): the interval, the rows, the signed residuals.
//
// THE INTERVAL is 32 bits wide and never narrower than 2^24, so a row's total (at most 2^19) always
// divides it. A row holding d different bytes, n in all, gives a byte met c times 2c - 1 parts and
// the escape d, 2n parts together.
//
// ge:summary MVDZ's range coder's insides: interval steps, carries, row lookups, residual buckets
// ge:keywords mvdz range-coder interval carry escape duplicate-symbol grid view-angle
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_mvdz_test.cpp
#include "shooters_edge/games/q1/net/mvdz_coder.hpp"

#include <algorithm>

namespace shooters_edge::net::mvdz {

namespace {

constexpr uint32_t kNarrowest = uint32_t{1} << 24;
constexpr int kMostBucket = 64;

constexpr uint32_t row_of(Field f, uint32_t context) {
  return kFirstRow[static_cast<size_t>(f)] + context;
}
constexpr uint32_t fallback_of(Field f) { return kFirstRow.back() + static_cast<uint32_t>(f); }

constexpr uint32_t parts(uint32_t entry) { return 2 * (entry / kOneCount) - 1; }
constexpr uint8_t byte_of(uint32_t entry) { return static_cast<uint8_t>(entry % kOneCount); }

constexpr int width_of(Field f, int size) { return f == Field::user_angle ? 16 : 8 * size; }

}  // namespace

uint32_t grid(uint32_t angle) {
  const int64_t n = signed_bits(16, angle);
  if (n == 0) return 0;
  const auto m = static_cast<uint32_t>((n < 0 ? -n : n) * 45);
  const auto w = static_cast<uint32_t>(std::bit_width(m));
  return (n < 0 ? 0x80000000u : 0u) | ((w + 113) << 23) | ((m << (24 - w)) & 0x7FFFFF);
}

bool ungrid(uint32_t bits, uint32_t& angle) {
  const int shift = 137 - static_cast<int>((bits >> 23) & 255);
  if (shift < 0) return false;
  const uint32_t m = shift >= 32 ? 0 : ((bits & 0x7FFFFF) | 0x800000) >> shift;
  angle = low_bits(16, (bits >> 31) != 0 ? 0u - m / 45 : m / 45);
  return grid(angle) == bits;
}

// --- the rows ------------------------------------------------------------------------------------

void Models::reset() {
  pool_.clear();
  round_++;
}

Models::Row& Models::row(uint32_t i) {
  Row& r = rows_[i];
  if (r.round != round_) r = {.round = round_};
  return r;
}

void Models::add(Row& r, uint8_t symbol) {
  if (r.size == r.room) {
    const auto room = static_cast<uint16_t>(r.room == 0 ? 2 : r.room * 2);
    const auto to = static_cast<uint32_t>(pool_.size());
    pool_.resize(pool_.size() + room);
    std::copy_n(pool_.begin() + r.at, r.size, pool_.begin() + to);
    r.at = to;
    r.room = room;
  }
  pool_[r.at + r.size++] = kOneCount + symbol;
  r.total++;
}

// --- unpacking -----------------------------------------------------------------------------------

Unpacker::Unpacker(Models& m, std::span<const uint8_t> coded, std::span<uint8_t> out)
    : models_(m), coded_(coded), out_(out) {
  if (coded_.size() < 4) {
    failed = true;
    return;
  }
  for (; next_ < 4; next_++) value_ = (value_ << 8) | coded_[next_];
}

void Unpacker::put(uint8_t v) {
  if (at_ >= out_.size())
    failed = true;
  else
    out_[at_++] = v;
}

void Unpacker::patch(size_t at, uint32_t v) {
  if (failed) return;
  for (size_t i = 0; i < 4; i++) out_[at + i] = static_cast<uint8_t>(v >> (8 * i));
}

// Which of `total` parts the value stands in.
uint32_t Unpacker::slot(uint32_t total) {
  unit_ = width_ / total;
  const uint32_t s = value_ / unit_;
  if (s >= total) failed = true;
  return s;
}

void Unpacker::take(uint32_t start, uint32_t frequency) {
  value_ -= unit_ * start;
  width_ = unit_ * frequency;
  while (width_ < kNarrowest) {
    if (next_ == coded_.size()) {
      failed = true;
      return;
    }
    value_ = (value_ << 8) | coded_[next_++];
    width_ <<= 8;
  }
}

uint32_t Unpacker::bits(int n) {
  if (n == 0 || failed) return 0;
  const uint32_t v = slot(uint32_t{1} << n);
  if (failed) return 0;
  take(v, 1);
  return v;
}

// The byte coded in `r`; -1: escaped, or damage.
int Unpacker::find(Models::Row& r) {
  if (r.total == 0) return -1;
  const uint32_t s = slot(2 * r.total);
  if (failed) return -1;
  uint32_t* e = models_.symbols(r);
  uint32_t start = 0;
  for (size_t i = 0; i < r.size; i++) {
    const uint32_t f = parts(e[i]);
    if (s < start + f) {
      take(start, f);
      e[i] += kOneCount;
      r.total++;
      return byte_of(e[i]);
    }
    start += f;
  }
  take(start, r.size);
  return -1;
}

uint8_t Unpacker::symbol(Field f, uint32_t context) {
  if (failed) return 0;
  Models::Row& own = models_.row(row_of(f, context));
  if (const int v = find(own); v >= 0) return static_cast<uint8_t>(v);
  Models::Row& shared = models_.row(fallback_of(f));
  const int met = failed ? -1 : find(shared);
  const auto v = static_cast<uint8_t>(met >= 0 ? met : static_cast<int>(bits(8)));
  if (failed) return 0;
  // A byte a row holds is never escaped from it.
  const auto holds = [&](const Models::Row& r) {
    const uint32_t* e = models_.symbols(r);
    return std::any_of(e, e + r.size, [v](uint32_t x) { return byte_of(x) == v; });
  };
  if (holds(own) || (met < 0 && holds(shared))) {
    failed = true;
    return 0;
  }
  models_.add(own, v);
  if (met < 0) models_.add(shared, v);
  return v;
}

int64_t Unpacker::residual(Field f, uint32_t context) {
  const int s = symbol(f, context);
  if (s == 0) return 0;
  if (s > kMostBucket) {
    failed = true;
    return 0;
  }
  const int exponent = (s - 1) / 2;
  uint32_t tail = bits(std::min(exponent, 16));
  if (exponent > 16) tail |= bits(exponent - 16) << 16;
  if (exponent == 31 && (s != kMostBucket || tail != 0)) failed = true;
  const int64_t magnitude = (int64_t{1} << exponent) | tail;
  return s % 2 != 0 ? magnitude : -magnitude;
}

uint32_t Unpacker::number(Field f, uint32_t context, int size, int64_t near, int64_t& r) {
  const int w = width_of(f, size);
  r = residual(f, context);
  if (signed_bits(w, static_cast<uint64_t>(r)) != r) failed = true;
  if (failed) return 0;
  const uint32_t v = low_bits(w, static_cast<uint64_t>(near + r));
  const uint32_t kept = f == Field::user_angle ? grid(v) : v;
  for (int i = 0; i < size; i++) put(static_cast<uint8_t>(kept >> (8 * i)));
  return v;
}

// --- packing -------------------------------------------------------------------------------------

uint32_t Source::u32(size_t ahead) const {
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++) v |= uint32_t{plain_[at_ + ahead + i]} << (8 * i);
  return v;
}

uint32_t Source::take_number(Field f, int size) {
  uint32_t v = 0;
  for (int i = 0; i < size; i++) v |= uint32_t{take()} << (8 * i);
  if (f != Field::user_angle || failed) return v;
  uint32_t angle = 0;
  if (!ungrid(v, angle)) failed = true;
  return angle;
}

void Packer::give(uint32_t start, uint32_t frequency, uint32_t total) {
  const uint32_t unit = width_ / total;
  const uint32_t before = value_;
  value_ += unit * start;
  if (value_ < before)  // carried: one more in the bytes already written
    for (size_t i = coded_.size(); i > 0; i--)
      if (++coded_[i - 1] != 0) break;
  width_ = unit * frequency;
  while (width_ < kNarrowest) {
    coded_.push_back(static_cast<uint8_t>(value_ >> 24));
    value_ <<= 8;
    width_ <<= 8;
  }
}

void Packer::bits(int n, uint32_t v) {
  if (n > 0) give(v, 1, uint32_t{1} << n);
}

// `v` coded in `r` when it holds it, the escape when not.
bool Packer::hit(Models::Row& r, uint8_t v) {
  if (r.total == 0) return false;
  uint32_t* e = models_.symbols(r);
  uint32_t start = 0;
  for (size_t i = 0; i < r.size; i++) {
    const uint32_t f = parts(e[i]);
    if (byte_of(e[i]) == v) {
      give(start, f, 2 * r.total);
      e[i] += kOneCount;
      r.total++;
      return true;
    }
    start += f;
  }
  give(start, r.size, 2 * r.total);
  return false;
}

void Packer::symbol(Field f, uint32_t context, uint8_t v) {
  Models::Row& own = models_.row(row_of(f, context));
  if (hit(own, v)) return;
  Models::Row& shared = models_.row(fallback_of(f));
  if (!hit(shared, v)) {
    bits(8, v);
    models_.add(shared, v);
  }
  models_.add(own, v);
}

uint32_t Packer::number(Field f, uint32_t context, int size, int64_t near, int64_t& r) {
  const uint32_t v = take_number(f, size);
  r = signed_bits(width_of(f, size), static_cast<uint64_t>(int64_t{v} - near));
  const int s = bucket(r);
  symbol(f, context, static_cast<uint8_t>(s));
  if (s == 0) return v;
  const int exponent = (s - 1) / 2;
  const auto tail = static_cast<uint32_t>((r < 0 ? -r : r) - (int64_t{1} << exponent));
  bits(std::min(exponent, 16), low_bits(std::min(exponent, 16), tail));
  if (exponent > 16) bits(exponent - 16, tail >> 16);
  return v;
}

std::vector<uint8_t> Packer::finish() {
  for (int i = 3; i >= 0; i--) coded_.push_back(static_cast<uint8_t>(value_ >> (8 * i)));
  return std::move(coded_);
}

}  // namespace shooters_edge::net::mvdz
