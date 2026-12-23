// The real stars: the table decoded, the field of quads made and uploaded, and the bake's parsing
// and encoding.
//
// ge:summary The real stars: the table, the field drawn, its buffer, the catalogue parsed
// ge:keywords render stars star-catalogue star-field parse encode decode base64 faint-stars
// ge:skill render
// ge:test tests/render_stars_test.cpp
#include "render/stars.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "render/sky_maps.hpp"

namespace ge::render {

extern const char* const kStarTable[];  // render/star_data.cpp: generated, nullptr-ended

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
// B-V where the catalogue gives none: a sun-like star's.
constexpr double kNoColour = 0.65;
// A star's bytes in the table.
constexpr size_t kBytes = 6;

int sextet(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// A fixed-width field (columns `from`..`to`, counted from 1 as the catalogue's description
// counts them) as a number; false when it is blank or not one.
bool field(std::string_view line, size_t from, size_t to, double& out) {
  if (line.size() < to) return false;
  std::string s(line.substr(from - 1, to - from + 1));
  const size_t a = s.find_first_not_of(' ');
  if (a == std::string::npos) return false;
  char* end = nullptr;
  out = std::strtod(s.c_str() + a, &end);
  return end != s.c_str() + a;
}

void put16(std::string& bytes, int v) {
  const auto u = static_cast<uint16_t>(static_cast<int16_t>(v));
  bytes.push_back(static_cast<char>(u & 0xff));
  bytes.push_back(static_cast<char>(u >> 8));
}

int get16(const std::vector<uint8_t>& b, size_t i) {
  return static_cast<int16_t>(static_cast<uint16_t>(b[i] | (b[i + 1] << 8)));
}

}  // namespace

bool parse_catalogue_line(std::string_view line, Star& out) {
  double rh = 0, rm = 0, rs = 0, dd = 0, dm = 0, ds = 0, v = 0, bv = 0;
  if (!field(line, 76, 77, rh) || !field(line, 78, 79, rm) || !field(line, 80, 83, rs) ||
      !field(line, 85, 86, dd) || !field(line, 87, 88, dm) || !field(line, 89, 90, ds) ||
      !field(line, 103, 107, v)) {
    return false;
  }
  const double sign = line[83] == '-' ? -1 : 1;
  out.ra = (rh + rm / 60 + rs / 3600) / 24 * 2 * kPi;
  out.dec = sign * (dd + dm / 60 + ds / 3600) / 180 * kPi;
  out.mag = v;
  out.bv = field(line, 110, 114, bv) ? bv : kNoColour;
  return true;
}

std::string encode_stars(const std::vector<Star>& stars) {
  std::string bytes;
  bytes.reserve(stars.size() * kBytes);
  for (const Star& s : stars) {
    double turn = s.ra / (2 * kPi);
    turn -= std::floor(turn);
    put16(bytes, static_cast<int>(std::lround(turn * 65536)) & 0xffff);
    put16(bytes, static_cast<int>(std::lround(s.dec / (kPi / 2) * 32767)));
    bytes.push_back(static_cast<char>(std::lround(std::clamp(s.mag + 2, 0.0, 12.75) * 20)));
    bytes.push_back(static_cast<char>(std::lround(std::clamp(s.bv + 0.5, 0.0, 3.6) * 70)));
  }
  std::string out;
  for (size_t i = 0; i < bytes.size(); i += 3) {
    const uint32_t a = static_cast<uint8_t>(bytes[i]);
    const uint32_t b = i + 1 < bytes.size() ? static_cast<uint8_t>(bytes[i + 1]) : 0;
    const uint32_t c = i + 2 < bytes.size() ? static_cast<uint8_t>(bytes[i + 2]) : 0;
    const uint32_t n = (a << 16) | (b << 8) | c;
    out.push_back(kAlphabet[(n >> 18) & 63]);
    out.push_back(kAlphabet[(n >> 12) & 63]);
    out.push_back(i + 1 < bytes.size() ? kAlphabet[(n >> 6) & 63] : '=');
    out.push_back(i + 2 < bytes.size() ? kAlphabet[n & 63] : '=');
  }
  return out;
}

bool decode_stars(std::string_view base64, std::vector<Star>& out) {
  std::vector<uint8_t> b;
  b.reserve(base64.size() * 3 / 4);
  uint32_t acc = 0;
  int bits = 0;
  for (char c : base64) {
    if (c == '=') break;
    const int s = sextet(c);
    if (s < 0) return false;
    acc = (acc << 6) | static_cast<uint32_t>(s);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      b.push_back(static_cast<uint8_t>((acc >> bits) & 0xff));
    }
  }
  if (b.size() % kBytes != 0) return false;
  out.clear();
  out.reserve(b.size() / kBytes);
  for (size_t i = 0; i < b.size(); i += kBytes) {
    Star s;
    s.ra = static_cast<uint16_t>(get16(b, i)) / 65536.0 * 2 * kPi;
    s.dec = get16(b, i + 2) / 32767.0 * (kPi / 2);
    s.mag = b[i + 4] / 20.0 - 2;
    s.bv = b[i + 5] / 70.0 - 0.5;
    out.push_back(s);
  }
  return true;
}

const std::vector<Star>& star_catalogue() {
  static const std::vector<Star> stars = [] {
    std::string table;
    for (const char* const* line = kStarTable; *line != nullptr; ++line) table += *line;
    std::vector<Star> s;
    decode_stars(table, s);
    return s;
  }();
  return stars;
}

void star_direction(const Star& s, double out[3]) {
  const double cd = core::libm::cos(s.dec);
  out[0] = cd * core::libm::cos(s.ra);
  out[1] = cd * core::libm::sin(s.ra);
  out[2] = core::libm::sin(s.dec);
}

float pack_star(double mag, double bv) {
  const double m = std::floor(std::clamp((mag + 2) * 64, 0.0, 1023.0));
  return static_cast<float>(m + std::clamp((bv + 0.5) / 4, 0.0, 0.99));
}

void unpack_star(float packed, double* mag, double* bv) {
  const double whole = std::floor(static_cast<double>(packed));
  *mag = whole / 64 - 2;
  *bv = (static_cast<double>(packed) - whole) * 4 - 0.5;
}

namespace {

// The faint stars, dealt: a place anywhere on the sphere, kept as often as the galaxy is bright
// there; twice and a half as many a magnitude fainter; colours round a sun-like star's.
void deal_faint(std::vector<float>& out) {
  const std::vector<uint8_t> galaxy = galaxy_map();
  core::Rng rng = core::make_rng(20190425);
  int dealt = 0;
  while (dealt < kFaintStars) {
    const double z = core::next(rng) * 2 - 1, ra = core::next(rng) * 2 * kPi,
                 keep = core::next(rng);
    if (!galaxy.empty()) {
      const double dec = core::libm::asin(z);
      const double u = 0.5 - ra / (2 * kPi), v = 0.5 - dec / kPi;
      const int x = static_cast<int>((u - std::floor(u)) * kGalaxyWidth) % kGalaxyWidth;
      const int y = std::min(static_cast<int>(v * kGalaxyHeight), kGalaxyHeight - 1);
      // The byte is the light's root: the count goes as it, so the band is thick with stars and
      // the poles are not empty.
      const double l =
          galaxy[(static_cast<size_t>(y) * kGalaxyWidth + static_cast<size_t>(x)) * 3 + 1];
      if (keep > 0.12 + l / 150) continue;
    } else if (keep > 0.4) {
      continue;
    }
    const double r = std::sqrt(std::max(1 - z * z, 0.0));
    const double mag = kFaintestDealt + 1.0857362 * core::libm::log(std::max(core::next(rng), 0.2));
    const double bv = 0.55 + 0.9 * (core::next(rng) + core::next(rng) - 1);
    out.push_back(static_cast<float>(r * core::libm::cos(ra)));
    out.push_back(static_cast<float>(r * core::libm::sin(ra)));
    out.push_back(static_cast<float>(z));
    out.push_back(pack_star(mag, bv));
    ++dealt;
  }
}

}  // namespace

const std::vector<float>& star_field() {
  static const std::vector<float> field = [] {
    std::vector<float> f;
    f.reserve((star_catalogue().size() + kFaintStars) * 4);
    for (const Star& s : star_catalogue()) {
      double d[3];
      star_direction(s, d);
      for (const double v : d) f.push_back(static_cast<float>(v));
      f.push_back(pack_star(s.mag, s.bv));
    }
    deal_faint(f);
    return f;
  }();
  return field;
}

wgpu::Buffer create_star_buffer(gpu::Device& device) {
  const std::vector<float>& field = star_field();
  wgpu::BufferDescriptor d{};
  d.label = "sky.stars";
  d.size = field.size() * sizeof(float);
  d.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
  wgpu::Buffer b = device.device.CreateBuffer(&d);
  device.queue.WriteBuffer(b, 0, field.data(), static_cast<size_t>(d.size));
  return b;
}

}  // namespace ge::render
