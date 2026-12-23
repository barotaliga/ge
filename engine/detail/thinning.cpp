// What is left of a thinning piece, the two shares it is laid by, and the skins made at load.
//
// ge:summary Defines thin_left, thin_shares and make_thin_book
// ge:keywords detail thin thinning fade shares skin book
// ge:skill detail
// ge:test tests/detail_thinning_test.cpp
#include "detail/thinning.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::detail {
namespace {

double raised(double v, int power) {
  double out = 1;
  while (power-- > 0) out *= v;
  return out;
}

}  // namespace

double thin_left(const ThinLaw& law, double gone_s, double now_s) {
  const double remains = gone_s - now_s;
  if (remains <= 0) return 0;
  return remains < law.over_s ? remains / law.over_s : 1;
}

ThinShares thin_shares(const ThinLaw& law, double left) {
  const double l = std::clamp(left, 0.0, 1.0);
  return {1 - raised(l, law.behind_power), raised(l, law.own_power)};
}

ThinBook make_thin_book(std::span<const std::span<const int32_t>> materials) {
  ThinBook book;
  book.skin_of.assign(materials.size(), kNoSkin);
  for (size_t m = 0; m < materials.size(); ++m) {
    const auto worn = std::ranges::find_if(materials[m], [](int32_t p) { return p >= 0; });
    if (worn == materials[m].end()) continue;
    const auto known = std::ranges::find(book.pictures, *worn);
    book.skin_of[m] = static_cast<int32_t>(known - book.pictures.begin());
    if (known == book.pictures.end()) book.pictures.push_back(*worn);
  }
  return book;
}

}  // namespace ge::detail
