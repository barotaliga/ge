// The bots' net trained on the CPU (kits/shooterbots/net_train.hpp): a net learns a pattern no
// straight line splits, training twice from the same start gives the same bits, a warm start goes
// on from the net given, and rows that do not fit change nothing.
//
// ge:summary Tests: net_train learns XOR-like rows, same bits twice, warm start, rows refused
// ge:keywords test net-train adam softmax cross-entropy warm-start deterministic
// ge:skill shooterbots bots testing
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_train.hpp"

namespace sb = ge::shooterbots;

namespace {

// 2 inputs -> 12 (relu) -> 2, small weights off a seed.
sb::Net fresh(uint32_t seed) {
  ge::core::Rng r = ge::core::make_rng(seed);
  const auto w = [&] { return static_cast<float>(ge::core::next(r) - 0.5); };
  sb::Net n;
  n.view_version = 1;
  n.inputs = 2;
  sb::NetLayer a{2, 12, true, {}, {}};
  for (int i = 0; i < 24; ++i) a.weights.push_back(w() * 2);
  a.biases.assign(12, 0.05f);
  sb::NetLayer b{12, 2, false, {}, {}};
  for (int i = 0; i < 24; ++i) b.weights.push_back(w());
  b.biases.assign(2, 0.0f);
  n.layers = {a, b};
  return n;
}

// Points in the four quarters; the label is whether x and y share a sign (XOR's shape).
sb::NetRows quarters(uint32_t seed, int count) {
  ge::core::Rng r = ge::core::make_rng(seed);
  sb::NetRows rows;
  rows.inputs = 2;
  for (int i = 0; i < count; ++i) {
    const float in[2] = {static_cast<float>(ge::core::next(r) * 2 - 1),
                         static_cast<float>(ge::core::next(r) * 2 - 1)};
    rows.add(in, (in[0] > 0) == (in[1] > 0) ? 1 : 0);
  }
  return rows;
}

bool same_bits(const sb::Net& a, const sb::Net& b) {
  if (a.layers.size() != b.layers.size()) return false;
  for (size_t l = 0; l < a.layers.size(); ++l) {
    const auto& x = a.layers[l];
    const auto& y = b.layers[l];
    if (x.weights.size() != y.weights.size() || x.biases.size() != y.biases.size()) return false;
    if (std::memcmp(x.weights.data(), y.weights.data(), x.weights.size() * 4) != 0) return false;
    if (std::memcmp(x.biases.data(), y.biases.data(), x.biases.size() * 4) != 0) return false;
  }
  return true;
}

TEST(a_net_learns_a_pattern_no_straight_line_splits) {
  sb::Net net = fresh(3);
  const sb::NetRows train = quarters(11, 800), held = quarters(12, 400);
  const sb::NetScore before = sb::net_score(net, held);
  sb::NetTrainer t;
  sb::NetTrainOptions o;
  o.epochs = 60;
  o.batch = 32;
  o.rate = 0.01f;
  sb::net_train(net, train, o, t);
  const sb::NetScore after = sb::net_score(net, held);
  CHECK(after.rows == size_t{400});
  CHECK(after.right > 0.93);
  CHECK(after.loss < before.loss * 0.5);
}

TEST(training_twice_from_the_same_start_gives_the_same_bits) {
  sb::Net a = fresh(5), b = fresh(5);
  const sb::NetRows rows = quarters(21, 300);
  sb::NetTrainer ta, tb;
  sb::NetTrainOptions o;
  o.epochs = 5;
  o.seed = 9;
  sb::net_train(a, rows, o, ta);
  sb::net_train(b, rows, o, tb);
  CHECK(same_bits(a, b));
  CHECK(ta.steps == tb.steps && ta.steps == int64_t{25});
  // Another seed draws another order, and other weights.
  sb::Net c = fresh(5);
  sb::NetTrainer tc;
  o.seed = 10;
  sb::net_train(c, rows, o, tc);
  CHECK(!same_bits(a, c));
}

TEST(a_warm_start_goes_on_from_the_net_given) {
  sb::Net net = fresh(7);
  const sb::NetRows rows = quarters(31, 600), held = quarters(32, 300);
  sb::NetTrainer t;
  sb::NetTrainOptions o;
  o.epochs = 20;
  o.rate = 0.01f;
  sb::net_train(net, rows, o, t);
  const double first = sb::net_score(net, held).loss;
  // Saved and read back, then trained on: no worse than where it stood.
  std::string error;
  sb::Net again;
  CHECK(sb::read_net(sb::write_net(net), again, error));
  CHECK(same_bits(net, again));
  sb::NetTrainer t2;
  o.epochs = 20;
  o.rate = 0.003f;
  sb::net_train(again, rows, o, t2);
  CHECK(sb::net_score(again, held).loss <= first);
}

TEST(rows_that_do_not_fit_change_nothing) {
  sb::Net net = fresh(1);
  const sb::Net kept = net;
  sb::NetRows wide;
  wide.inputs = 3;
  const float in[3] = {1, 2, 3};
  wide.add(in, 0);
  sb::NetRows high;
  high.inputs = 2;
  high.add(in, 5);  // no answer 5 in two outputs
  CHECK(!sb::net_rows_fit(net, wide));
  CHECK(!sb::net_rows_fit(net, high));
  sb::NetTrainer t;
  sb::net_train(net, wide, {}, t);
  sb::net_train(net, high, {}, t);
  CHECK(same_bits(net, kept));
  CHECK(sb::net_score(net, sb::NetRows{}).rows == size_t{0});
}

}  // namespace
