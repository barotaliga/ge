// The where head's view and pick (where.hpp).
//
// ge:summary The where head's input view filled from WhereSeen, and the kind its net picks
// ge:keywords where_view where_pick where_kind where-head
// ge:skill shooterbots bots
// ge:test tests/shooterbots_where_test.cpp
#include "shooterbots/where.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <vector>

#include "core/libm/libm.hpp"

// The shipped where head's bytes (kits/shooterbots/CMakeLists.txt, cmake/EmbedBinary.cmake).
extern const unsigned char shooterbots_where_net[];
extern const std::size_t shooterbots_where_net_size;

namespace ge::shooterbots {

std::span<const uint8_t> where_net_shipped() {
  return {shooterbots_where_net, shooterbots_where_net_size};
}

int where_kind(std::string_view call) {
  for (int i = 0; i < kWhereKinds; i++)
    if (call == kWhereKindNames[i]) return i;
  return kWhereRoam;
}

void where_view(const WhereSeen& seen, std::span<float, kWhereInputs> out) {
  std::fill(out.begin(), out.end(), 0.f);
  size_t i = 0;
  for (int k = 0; k < kWhereKinds; k++) {
    const auto kk = static_cast<size_t>(k);
    out[i++] = seen.distance[kk] < 0 ? 2.f : seen.distance[kk] / 2048.f;
    out[i++] = static_cast<float>(seen.mates[kk]) / 4.f;
    out[i++] = seen.within[kk] ? 1.f : 0.f;
  }
  const auto one = [&](int v, int n) {
    out[i + static_cast<size_t>(std::clamp(v, 0, n - 1))] = 1.f;
    i += static_cast<size_t>(n);
  };
  one(seen.held, kWhereKinds + 1);
  one(seen.plan, 3);
  one(seen.plan_kind, kWhereKinds + 1);
}

bool where_net_fits(const Net& net) {
  return net.view_version == kWhereViewVersion &&
         net.inputs == static_cast<uint32_t>(kWhereInputs) &&
         net.outputs() == static_cast<uint32_t>(kWhereOutputs);
}

std::shared_ptr<const Net> where_net_load(const std::string& path, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
  auto net = std::make_shared<Net>();
  std::string why;
  if (bytes.empty())
    why = "it does not open";
  else if (!read_net(bytes, *net, why))
    why = "damaged: " + why;
  else if (!where_net_fits(*net))
    why = "not a where head of this view";
  if (why.empty()) return net;
  error = path;
  error.append(" is not a where head we can use (").append(why).append(")");
  return nullptr;
}

int where_pick(const Net& net, const WhereSeen& seen, NetScratch& scratch, float* share) {
  std::array<float, kWhereInputs> in{};
  std::array<float, kWhereOutputs> scores{};
  where_view(seen, in);
  net_prepare(net, scratch);
  net_run(net, in, scores, scratch);
  int best = 0;
  for (int k = 1; k < kWhereOutputs; k++)
    if (scores[static_cast<size_t>(k)] > scores[static_cast<size_t>(best)]) best = k;
  if (share != nullptr) {
    double sum = 0;
    for (const float s : scores)
      sum += ge::core::libm::exp(static_cast<double>(s - scores[static_cast<size_t>(best)]));
    *share = static_cast<float>(1.0 / sum);
  }
  return best;
}

}  // namespace ge::shooterbots
