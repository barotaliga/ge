// What every system knows of ProRes: its names, sizes and the planes it takes; and the encoder's
// answer where there is none (prores.hpp).
//
// ge:summary ProRes names, sizes, drawn pictures as 10-bit planes; the refusal off a Mac
// ge:keywords prores ten_bit_planes bt709 four-cc refusal
// ge:skill replay movie
// ge:test tests/capture_prores_test.cpp
#include "capture/prores.hpp"

#include <algorithm>
#include <cmath>

namespace ge::capture {
namespace {

// 10-bit video range out of 8-bit red, green and blue, in 16.16.
struct Weights {
  int64_t r, g, b;
};
constexpr double kRed = 0.2126, kBlue = 0.0722, kGreen = 1 - kRed - kBlue;
constexpr double kLight = 876.0 / 255 * 65536, kColour = 896.0 / 255 * 65536;
constexpr int64_t fixed(double v) { return static_cast<int64_t>(v < 0 ? v - 0.5 : v + 0.5); }
constexpr Weights kY{fixed(kRed * kLight), fixed(kGreen* kLight), fixed(kBlue* kLight)};
constexpr double kU = kColour / 2 / (1 - kBlue), kV = kColour / 2 / (1 - kRed);
// Grey is exactly no colour: each row's weights add up to 0.
constexpr Weights kCb{fixed(-kRed * kU), -fixed((1 - kBlue) * kU) - fixed(-kRed* kU),
                      fixed((1 - kBlue) * kU)};
constexpr Weights kCr{fixed((1 - kRed) * kV), -fixed((1 - kRed) * kV) - fixed(-kBlue* kV),
                      fixed(-kBlue* kV)};

int64_t weighed(const Weights& w, const uint8_t* p) { return w.r * p[0] + w.g * p[1] + w.b * p[2]; }

// `sum` holds `parts` pixels' worth.
uint16_t value(int64_t sum, int64_t parts, int zero, int most) {
  const int64_t whole = parts << 16;
  const int64_t v = zero + ((sum + whole / 2) >> (parts == 4 ? 18 : 16));
  return static_cast<uint16_t>(std::clamp<int64_t>(v, 64, most) << 6);
}

}  // namespace

const char* prores_four_cc(ProRes kind) {
  return kind == ProRes::k422 ? "apcn" : kind == ProRes::k422Hq ? "apch" : "ap4h";
}

std::string_view prores_title(ProRes kind) {
  return kind == ProRes::k422     ? "Apple ProRes 422"
         : kind == ProRes::k422Hq ? "Apple ProRes 422 HQ"
                                  : "Apple ProRes 4444";
}

int64_t prores_picture_bytes(ProRes kind, int width, int height) {
  // Apple's own target rates at 1920x1080: 147, 220 and 330 Mbit/s at 29.97 pictures.
  const double rate = kind == ProRes::k422 ? 147e6 : kind == ProRes::k422Hq ? 220e6 : 330e6;
  return static_cast<int64_t>(rate / 29.97 / 8 * double(width) * height / (1920.0 * 1080));
}

void ten_bit_planes(const lab::Picture& p, bool half, uint16_t* light, size_t light_stride,
                    uint16_t* colour, size_t colour_stride) {
  for (int y = 0; y < p.height; y++) {
    const uint8_t* row = p.rgba.data() + size_t(y) * size_t(p.width) * 4;
    const auto pixel = [&](int at) { return row + size_t(at) * 4; };
    uint16_t* l = light + size_t(y) * light_stride;
    uint16_t* c = colour + size_t(y) * colour_stride;
    for (int x = 0; x < p.width; x++) l[x] = value(weighed(kY, pixel(x)), 1, 64, 940);
    if (!half) {
      for (int x = 0; x < p.width; x++) {
        c[size_t(x) * 2] = value(weighed(kCb, pixel(x)), 1, 512, 960);
        c[size_t(x) * 2 + 1] = value(weighed(kCr, pixel(x)), 1, 512, 960);
      }
      continue;
    }
    for (int x = 0; x < p.width; x += 2) {
      const uint8_t *at = pixel(x), *left = pixel(std::max(0, x - 1)),
                    *right = pixel(std::min(p.width - 1, x + 1));
      const auto mixed = [&](const Weights& w) {
        return weighed(w, left) + 2 * weighed(w, at) + weighed(w, right);
      };
      c[x] = value(mixed(kCb), 4, 512, 960);
      c[x + 1] = value(mixed(kCr), 4, 512, 960);
    }
  }
}

#if !(defined(__APPLE__) && GE_ENCODERS)

std::string_view prores_encoder_name() { return ""; }

struct ProResEncoder::Impl {};
ProResEncoder::ProResEncoder() = default;
ProResEncoder::~ProResEncoder() = default;
bool ProResEncoder::open(ProRes, int, int, double, std::string& error) {
  error = "ProRes can only be made on a Mac: save it lossless, which every editor reads too";
  return false;
}
bool ProResEncoder::encode(const lab::Picture&, std::vector<uint8_t>&, std::string& error) {
  error = "the ProRes encoder is not open";
  return false;
}

#endif

}  // namespace ge::capture
