// A SMALL NET TRAINED ON THE CPU, in C++, so a server can go on refining the nets its bots think
// with from the matches played on it (docs/goals/M82.md § M82o) without Python or a GPU: the
// dense layers of net.hpp, a softmax over the last layer's outputs as the answer's odds, and the
// cross-entropy against each row's label.
//
// - THE ROWS (`NetRows`): `inputs` floats a row, one after the other, and a label a row (the
//   answer's index, under the net's outputs).
// - THE STEP: Adam (rate, 0.9, 0.999, 1e-8) over mini-batches of `batch` rows, the gradient a
//   batch's mean; the rows' order drawn again each epoch from `seed` (core::Rng). Training goes
//   ON FROM THE NET GIVEN (warm): the last net plus a few epochs on new rows with a share of the
//   old mixed in is what works for these heads (M82d).
// - THE SAME BITS EVERYWHERE: every sum in one fixed order of plain float operations, the softmax
//   through the engine's own exp (core/libm), the square root correctly rounded, no allocation
//   per row (`NetTrainer` holds the scratch). The same net, rows and options give the same
//   weights on every compiler and OS.
// - JUDGED ON ROWS IT DID NOT SEE (`net_score`): the share of rows whose best answer is the label,
//   and the mean cross-entropy, so a caller keeps a refined net only when it beats the one it
//   would replace on held-back matches.
//
// ge:summary A small dense net trained on the CPU: Adam on softmax cross-entropy, warm, same bits
// ge:keywords net-train train-net adam softmax cross-entropy backprop warm-start refine genet
// ge:keywords bot-ml where-head held-back deterministic m82o
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_train_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooterbots/net.hpp"

namespace ge::shooterbots {

struct NetRows {
  uint32_t inputs = 0;
  std::vector<float> x;         // inputs a row, row after row
  std::vector<uint16_t> label;  // the answer's index a row
  size_t size() const { return label.size(); }
  // One row added (`in` holds `inputs` floats).
  void add(const float* in, uint16_t answer);
};

struct NetTrainOptions {
  int epochs = 4;
  int batch = 64;
  float rate = 1e-3f;
  uint32_t seed = 1;
};

struct NetScore {
  size_t rows = 0;
  double right = 0;  // the share whose best answer is the label
  double loss = 0;   // the mean cross-entropy, nats
};

// The trainer's moments and scratch, kept between calls on one net's shape.
struct NetTrainer {
  std::vector<std::vector<float>> m, v;  // Adam's moments, a layer's weights then biases
  std::vector<std::vector<float>> grad;  // the batch's sums, the same layout
  std::vector<std::vector<float>> act,
      delta;  // per layer: its inputs, and the error at its outputs
  std::vector<uint32_t> order;
  int64_t steps = 0;
  float beta1_pow = 1, beta2_pow = 1;  // Adam's betas to the power of the steps taken
};

// Whether `rows` fit `net` (the inputs, and every label under its outputs).
bool net_rows_fit(const Net& net, const NetRows& rows);
// `net` trained on `rows` by `options` (rows that do not fit change nothing). Answers the score
// on `rows` after the last epoch.
NetScore net_train(Net& net, const NetRows& rows, const NetTrainOptions& options,
                   NetTrainer& trainer);
// `net` scored on `rows`.
NetScore net_score(const Net& net, const NetRows& rows);

}  // namespace ge::shooterbots
