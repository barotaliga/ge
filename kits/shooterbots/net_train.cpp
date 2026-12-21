// A small net trained on the CPU (net_train.hpp): the forward pass kept, the error carried back.
//
// ge:summary net_train: Adam over mini-batches, softmax cross-entropy, the backward pass by layer
// ge:keywords net-train adam softmax cross-entropy backprop gradient
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_train_test.cpp
#include "shooterbots/net_train.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kBeta1 = 0.9f, kBeta2 = 0.999f, kEps = 1e-8f;

// The layers' activations sized for `net`: act[l] the inputs of layer l, act[layers] the output.
void size_scratch(const Net& net, NetTrainer& t) {
  const size_t n = net.layers.size();
  t.act.resize(n + 1);
  t.delta.resize(n + 1);
  t.act[0].assign(net.inputs, 0.0f);
  t.delta[0].assign(net.inputs, 0.0f);
  for (size_t l = 0; l < n; ++l) {
    t.act[l + 1].assign(net.layers[l].outputs, 0.0f);
    t.delta[l + 1].assign(net.layers[l].outputs, 0.0f);
  }
}

// Row `r` run forward into t.act; the softmax of the last layer into `odds` (double).
void forward(const Net& net, const float* in, NetTrainer& t, std::vector<double>& odds) {
  std::copy(in, in + net.inputs, t.act[0].begin());
  for (size_t l = 0; l < net.layers.size(); ++l) {
    const NetLayer& L = net.layers[l];
    const float* from = t.act[l].data();
    float* to = t.act[l + 1].data();
    const float* w = L.weights.data();
    for (uint32_t o = 0; o < L.outputs; ++o, w += L.inputs) {
      float sum = L.biases[o];
      for (uint32_t i = 0; i < L.inputs; ++i) sum += w[i] * from[i];
      to[o] = L.relu && sum < 0 ? 0.0f : sum;
    }
  }
  const std::vector<float>& out = t.act.back();
  odds.resize(out.size());
  float top = out[0];
  for (const float v : out) top = std::max(top, v);
  double total = 0;
  for (size_t k = 0; k < out.size(); ++k) {
    odds[k] = core::libm::exp(static_cast<double>(out[k]) - static_cast<double>(top));
    total += odds[k];
  }
  for (double& p : odds) p /= total;
}

int best_of(const std::vector<double>& odds) {
  int best = 0;
  for (size_t k = 1; k < odds.size(); ++k)
    if (odds[k] > odds[static_cast<size_t>(best)]) best = static_cast<int>(k);
  return best;
}

double cross_entropy(const std::vector<double>& odds, uint16_t label) {
  return -core::libm::log(std::max(odds[label], 1e-30));
}

}  // namespace

void NetRows::add(const float* in, uint16_t answer) {
  x.insert(x.end(), in, in + inputs);
  label.push_back(answer);
}

bool net_rows_fit(const Net& net, const NetRows& rows) {
  if (net.layers.empty() || rows.inputs != net.inputs) return false;
  if (rows.x.size() != static_cast<size_t>(rows.inputs) * rows.size()) return false;
  for (const uint16_t l : rows.label)
    if (l >= net.outputs()) return false;
  return true;
}

NetScore net_score(const Net& net, const NetRows& rows) {
  NetScore s;
  if (!net_rows_fit(net, rows) || rows.size() == 0) return s;
  NetTrainer t;
  size_scratch(net, t);
  std::vector<double> odds;
  size_t right = 0;
  double loss = 0;
  for (size_t r = 0; r < rows.size(); ++r) {
    forward(net, rows.x.data() + r * rows.inputs, t, odds);
    right += best_of(odds) == rows.label[r] ? 1 : 0;
    loss += cross_entropy(odds, rows.label[r]);
  }
  s.rows = rows.size();
  s.right = static_cast<double>(right) / static_cast<double>(rows.size());
  s.loss = loss / static_cast<double>(rows.size());
  return s;
}

NetScore net_train(Net& net, const NetRows& rows, const NetTrainOptions& options, NetTrainer& t) {
  if (!net_rows_fit(net, rows) || rows.size() == 0) return net_score(net, rows);
  const size_t n = net.layers.size();
  // Two slots a layer: its weights, then its biases.
  if (t.m.size() != 2 * n) {
    t.m.assign(2 * n, {});
    t.v.assign(2 * n, {});
    t.steps = 0;
    t.beta1_pow = t.beta2_pow = 1;
  }
  t.grad.resize(2 * n);
  for (size_t l = 0; l < n; ++l) {
    const NetLayer& L = net.layers[l];
    for (size_t k = 0; k < 2; ++k) {
      const size_t size = k == 0 ? L.weights.size() : L.biases.size();
      if (t.m[2 * l + k].size() != size) {
        t.m[2 * l + k].assign(size, 0.0f);
        t.v[2 * l + k].assign(size, 0.0f);
      }
      t.grad[2 * l + k].assign(size, 0.0f);
    }
  }
  size_scratch(net, t);
  t.order.resize(rows.size());
  for (uint32_t r = 0; r < rows.size(); ++r) t.order[r] = r;
  core::Rng rng = core::make_rng(options.seed);
  std::vector<double> odds;
  const size_t batch = static_cast<size_t>(std::max(options.batch, 1));
  for (int epoch = 0; epoch < options.epochs; ++epoch) {
    // Fisher-Yates from the seed: the rows' order this epoch.
    for (size_t i = rows.size() - 1; i > 0; --i) {
      const auto j = static_cast<size_t>(core::next(rng) * static_cast<double>(i + 1));
      std::swap(t.order[i], t.order[std::min(j, i)]);
    }
    for (size_t from = 0; from < rows.size(); from += batch) {
      const size_t to = std::min(from + batch, rows.size());
      for (std::vector<float>& g : t.grad) std::fill(g.begin(), g.end(), 0.0f);
      for (size_t k = from; k < to; ++k) {
        const uint32_t r = t.order[k];
        forward(net, rows.x.data() + static_cast<size_t>(r) * rows.inputs, t, odds);
        std::vector<float>& d_out = t.delta[n];
        for (size_t o = 0; o < d_out.size(); ++o)
          d_out[o] = static_cast<float>(odds[o] - (o == rows.label[r] ? 1.0 : 0.0));
        for (size_t l = n; l-- > 0;) {
          const NetLayer& L = net.layers[l];
          const float* a = t.act[l].data();
          const float* d = t.delta[l + 1].data();
          float* gw = t.grad[2 * l].data();
          float* gb = t.grad[2 * l + 1].data();
          for (uint32_t o = 0; o < L.outputs; ++o) {
            gb[o] += d[o];
            float* row = gw + static_cast<size_t>(o) * L.inputs;
            for (uint32_t i = 0; i < L.inputs; ++i) row[i] += d[o] * a[i];
          }
          if (l == 0) break;
          // The error at this layer's inputs: through the weights, then the layer before's relu.
          float* back = t.delta[l].data();
          std::fill(back, back + L.inputs, 0.0f);
          const float* w = L.weights.data();
          for (uint32_t o = 0; o < L.outputs; ++o, w += L.inputs)
            for (uint32_t i = 0; i < L.inputs; ++i) back[i] += w[i] * d[o];
          if (net.layers[l - 1].relu)
            for (uint32_t i = 0; i < L.inputs; ++i)
              if (a[i] <= 0) back[i] = 0;
        }
      }
      // Adam on the batch's mean.
      t.steps++;
      const float scale = 1.0f / static_cast<float>(to - from);
      t.beta1_pow *= kBeta1;
      t.beta2_pow *= kBeta2;
      const float c1 = 1 - t.beta1_pow, c2 = 1 - t.beta2_pow;
      for (size_t l = 0; l < n; ++l) {
        NetLayer& L = net.layers[l];
        for (size_t k = 0; k < 2; ++k) {
          std::vector<float>& p = k == 0 ? L.weights : L.biases;
          std::vector<float>& m = t.m[2 * l + k];
          std::vector<float>& v = t.v[2 * l + k];
          const std::vector<float>& g = t.grad[2 * l + k];
          for (size_t i = 0; i < p.size(); ++i) {
            const float gi = g[i] * scale;
            m[i] = kBeta1 * m[i] + (1 - kBeta1) * gi;
            v[i] = kBeta2 * v[i] + (1 - kBeta2) * gi * gi;
            const float mh = m[i] / c1, vh = v[i] / c2;
            p[i] -= options.rate * mh / (std::sqrt(vh) + kEps);
          }
        }
      }
    }
  }
  return net_score(net, rows);
}

}  // namespace ge::shooterbots
