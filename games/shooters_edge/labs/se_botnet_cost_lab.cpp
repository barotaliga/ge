// LAB `se-botnet-cost`: what the bots' net costs the CPU at each size it may be trained to. For
// each size (`--sizes`, width x hidden layers) a net of the live view's inputs and heads is made
// with seeded weights (the cost does not depend on their values) and `net_run` is timed over many
// runs; the per-run time gives the share of one core that `--bots` bots take when each picks
// `--rate` times a second (the net's pick every 8 commands, about 10 a second) and when each picks
// every command (77 a second). Times are measured (never in the digest); the weights' count and
// bytes are.
//
// ge:summary Lab: the bots' net timed at each size, its share of a core for a match's bots
// ge:keywords lab bench botnet net_run cost width depth weights inference bots cpu-share
// ge:skill shooterbots perf labs
#include <chrono>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"

namespace {

namespace sb = ge::shooterbots;
using ge::lab::Det;

constexpr double kCommandsPerSecond = 77;  // a player's commands a second

// A net of `inputs` in, `width` x `depth` hidden layers with relu, `outputs` out, seeded weights.
sb::Net make_net(uint32_t inputs, uint32_t width, uint32_t depth, uint32_t outputs) {
  sb::Net net;
  net.view_version = sb::kNetViewVersion;
  net.inputs = inputs;
  ge::core::Rng rng = ge::core::make_rng(7);
  uint32_t in = inputs;
  for (uint32_t k = 0; k <= depth; k++) {
    sb::NetLayer layer;
    layer.inputs = in;
    layer.outputs = k == depth ? outputs : width;
    layer.relu = k != depth;
    layer.weights.resize(static_cast<size_t>(layer.inputs) * layer.outputs);
    for (float& w : layer.weights) w = static_cast<float>(ge::core::next(rng) - 0.5) * 0.1f;
    layer.biases.assign(layer.outputs, 0.01f);
    in = layer.outputs;
    net.layers.push_back(std::move(layer));
  }
  return net;
}

void run(ge::lab::Lab& lab) {
  const uint32_t bots = static_cast<uint32_t>(lab.arg_num("bots"));
  const double rate = lab.arg_num("rate");
  const int runs = static_cast<int>(lab.arg_num("runs"));
  const uint32_t inputs = static_cast<uint32_t>(sb::kNetInputs);
  uint32_t outputs = 0;
  for (const int h : sb::kNetHeadSizes) outputs += static_cast<uint32_t>(h);
  std::stringstream sizes(lab.arg("sizes"));
  std::string line = "size\tweights\tKB\tus/run\tcore % (" + std::to_string(bots) + " bots, " +
                     std::to_string(static_cast<int>(rate)) + "/s)\tcore % (every command)\n";
  for (std::string size; std::getline(sizes, size, ',');) {
    const size_t x = size.find('x');
    if (x == std::string::npos) {
      lab.fail("se-botnet-cost: the size " + size + " is not <width>x<depth>",
               "next: pass --sizes=256x3,768x4");
      return;
    }
    const uint32_t width = static_cast<uint32_t>(std::stoul(size.substr(0, x)));
    const uint32_t depth = static_cast<uint32_t>(std::stoul(size.substr(x + 1)));
    const sb::Net net = make_net(inputs, width, depth, outputs);
    sb::NetScratch scratch;
    sb::net_prepare(net, scratch);
    std::vector<float> in(inputs, 0.25f), out(outputs);
    float sink = 0;
    for (int i = 0; i < runs / 10 + 1; i++) sb::net_run(net, in, out, scratch);  // warm the cache
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < runs; i++) {
      in[static_cast<size_t>(i) % inputs] = static_cast<float>(i & 7) * 0.1f;
      sb::net_run(net, in, out, scratch);
      sink += out[0];
    }
    const double us =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
        runs;
    const double share = us * 1e-6 * bots * rate * 100;
    const double every = us * 1e-6 * bots * kCommandsPerSecond * 100;
    const std::string key = "net." + size;
    lab.metric(key + ".weights", static_cast<double>(net.weights()), "count");
    lab.metric(key + ".us_per_run", us, "us", Det::measured);
    lab.metric(key + ".core_share", share, "%", Det::measured);
    lab.metric(key + ".core_share_every_command", every, "%", Det::measured);
    std::ostringstream row;
    row << size << '\t' << net.weights() << '\t' << net.weights() * 4 / 1024 << '\t' << us << '\t'
        << share << '\t' << every << (sink == 12345.f ? " " : "") << '\n';
    line += row.str();
  }
  lab.note(line);
}

const ge::lab::LabSpec kSpec{
    "se-botnet-cost",
    ge::lab::LabKind::bench,
    "game:shooters_edge",
    "kits/shooterbots/net.hpp",
    "perf",
    "How much of a core do a match's bots take to run the bots' net at each size?",
    {{"sizes", "256x3,512x4,768x4,1024x4", "nets to time, <width>x<hidden layers>"},
     {"bots", "7", "bots in the match"},
     {"rate", "10", "the net's picks a second for each bot"},
     {"runs", "2000", "runs timed for each size"}},
    "--sizes=256x3,768x4 --runs=50",
    run,
};
GE_LAB(kSpec);

}  // namespace
