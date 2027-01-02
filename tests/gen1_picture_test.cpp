// Column pictures (kits/gen1/picture.hpp) written by write.hpp and read back: gaps stay open, the
// origin is kept, a run past the bottom is cut; every truncation and a wild column place is
// refused by name; floors take 4096 bytes and no fewer.
//
// ge:summary Tests column pictures and floors: runs, gaps, the origin, refused damage
// ge:keywords test gen1 picture column post flat flatten truncated refuse
// ge:skill gen1 testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen1/picture.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;

namespace {

// 3 by 4: a full column, one with a gap in the middle, an empty one.
g1::Pixels gapped() {
  g1::Pixels p{3, 4, {}, {}};
  p.index = {1, 5, 0, 2, 0, 0, 3, 0, 0, 4, 8, 0};
  p.solid = {1, 1, 0, 1, 0, 0, 1, 0, 0, 1, 1, 0};
  return p;
}

}  // namespace

TEST(a_picture_reads_back_with_its_gaps_and_origin) {
  const g1::Pixels in = gapped();
  g1::Picture p;
  std::string error;
  CHECK_MSG(g1::read_picture(g1::write_picture(in, 7, -2), "PIC", &p, &error), error);
  CHECK(p.width == 3 && p.height == 4 && p.left == 7 && p.top == -2);
  CHECK(p.column(0).size() == 1 && p.column(1).size() == 2 && p.column(2).empty());
  CHECK(p.column(1)[1].top == 3 && p.column(1)[1].length == 1);
  const g1::Pixels out = g1::flatten(p);
  CHECK(out.index == in.index && out.solid == in.solid);
}

TEST(a_run_below_the_picture_is_cut) {
  std::vector<uint8_t> bytes = g1::write_picture(gapped(), 0, 0);
  bytes[2] = 2;  // the height: 4 rows of runs in a picture of 2
  g1::Picture p;
  std::string error;
  CHECK_MSG(g1::read_picture(bytes, "PIC", &p, &error), error);
  const g1::Pixels out = g1::flatten(p);
  CHECK(out.height == 2 && out.index == std::vector<uint8_t>({1, 5, 0, 2, 0, 0}));
}

TEST(a_damaged_picture_is_refused) {
  const std::vector<uint8_t> whole = g1::write_picture(gapped(), 0, 0);
  for (size_t n = 0; n < whole.size(); n++) {
    g1::Picture p;
    std::string error;
    CHECK(!g1::read_picture(g1::Bytes(whole).first(n), "PIC", &p, &error));
    CHECK(error.rfind("PIC: ", 0) == 0 && error.find("next:") != std::string::npos);
  }
  std::vector<uint8_t> wild = whole;
  wild[8 + 4 + 3] = 0x7f;  // column 1's place, far past the end
  g1::Picture p;
  std::string error;
  CHECK(!g1::read_picture(wild, "PIC", &p, &error));
  CHECK_MSG(error.find("column 1") != std::string::npos, error);
  wild = whole;
  wild[0] = 0;  // no width
  CHECK(!g1::read_picture(wild, "PIC", &p, &error));
}

TEST(a_floor_is_its_first_4096_bytes) {
  std::vector<uint8_t> bytes(4200, 9);
  bytes[0] = 1;
  bytes[4095] = 2;
  g1::Flat flat;
  std::string error;
  CHECK(g1::read_flat(bytes, "FLOOR", &flat, &error));
  CHECK(flat[0] == 1 && flat[1] == 9 && flat[4095] == 2);
  CHECK(!g1::read_flat(g1::Bytes(bytes).first(4095), "FLOOR", &flat, &error));
}
