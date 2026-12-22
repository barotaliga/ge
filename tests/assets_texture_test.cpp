// engine/assets/image.hpp and the glTF loader's base colour textures:
//
//   * THE PNG READER takes a palette image at a packed bit depth with its transparency, and
//     refuses a broken checksum.
//   * THE TEXEL is the nearest one, repeating outside 0..1; sRGB's transfer holds its ends.
//   * THE BAKE: a quad of two triangles sharing two vertices, each triangle's middle on another
//     swatch of a colour atlas, loads as two baked parts (each the texel's colour, linear, times
//     the base colour factor), the shared vertices split so every triangle is one part.
//   * A TEXTURE IT CANNOT READ (not a PNG) leaves the base colour factor and says so.
//
// ge:summary Tests for the PNG reader, the nearest texel and the loader's texture bake
// ge:keywords test assets image png palette trns texel srgb base-colour-texture bake atlas
// ge:skill assets testing
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/gltf.hpp"
#include "assets/image.hpp"
#include "assets/jpeg.hpp"
#include "check.hpp"
#include "core/deflate.hpp"

namespace {

namespace a = ge::assets;

void put32(std::vector<uint8_t>& out, uint32_t v) {
  for (int s = 24; s >= 0; s -= 8) out.push_back(static_cast<uint8_t>(v >> s));
}

void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
  put32(out, static_cast<uint32_t>(data.size()));
  const size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  put32(out, a::crc32(&out[start], out.size() - start));
}

// A palette PNG of one row (`depth` bits an index, filter 0), its colours and transparencies.
std::vector<uint8_t> palette_png(int width, int depth, const std::vector<uint8_t>& indices,
                                 const std::vector<uint8_t>& rgb,
                                 const std::vector<uint8_t>& alpha) {
  std::vector<uint8_t> raw{0};
  uint8_t byte = 0;
  int used = 0;
  for (uint8_t i : indices) {
    byte = static_cast<uint8_t>(byte | (i << (8 - depth - used)));
    used += depth;
    if (used == 8) raw.push_back(byte), byte = 0, used = 0;
  }
  if (used) raw.push_back(byte);
  std::vector<uint8_t> z{
      0x78, 0x01, 1, static_cast<uint8_t>(raw.size()), 0, static_cast<uint8_t>(~raw.size()), 0xff};
  z.insert(z.end(), raw.begin(), raw.end());
  uint32_t s1 = 1, s2 = 0;
  for (uint8_t b : raw) s1 = (s1 + b) % 65521, s2 = (s2 + s1) % 65521;
  put32(z, (s2 << 16) | s1);
  std::vector<uint8_t> out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  std::vector<uint8_t> ihdr;
  put32(ihdr, static_cast<uint32_t>(width));
  put32(ihdr, 1);
  ihdr.insert(ihdr.end(), {static_cast<uint8_t>(depth), 3, 0, 0, 0});
  chunk(out, "IHDR", ihdr);
  chunk(out, "PLTE", rgb);
  if (!alpha.empty()) chunk(out, "tRNS", alpha);
  chunk(out, "IDAT", z);
  chunk(out, "IEND", {});
  return out;
}

std::string base64(const std::vector<uint8_t>& b) {
  static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string s;
  for (size_t i = 0; i < b.size(); i += 3) {
    const uint32_t n = (uint32_t{b[i]} << 16) | (i + 1 < b.size() ? uint32_t{b[i + 1]} << 8 : 0) |
                       (i + 2 < b.size() ? b[i + 2] : 0);
    s += k[(n >> 18) & 63];
    s += k[(n >> 12) & 63];
    s += i + 1 < b.size() ? k[(n >> 6) & 63] : '=';
    s += i + 2 < b.size() ? k[n & 63] : '=';
  }
  return s;
}

void put(std::vector<uint8_t>& b, std::initializer_list<float> v) {
  for (float f : v) {
    uint8_t x[4];
    std::memcpy(x, &f, 4);
    b.insert(b.end(), x, x + 4);
  }
}

// A quad in glTF's xy plane, two triangles (0 1 2) and (0 2 3), textured by `image`: the first
// triangle's middle on the atlas's left half, the second's on its right. The file has the picture
// as its images 0, 1 and 2; `more` is written into the material after its colour.
a::LoadResult textured_quad(const std::vector<uint8_t>& image, const std::string& more = "}",
                            const a::LoadOptions& options = {}) {
  std::vector<uint8_t> buf;
  put(buf, {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0});               // 0: four positions
  put(buf, {0.0f, 0.5f, 0.3f, 0.5f, 0.7f, 0.5f, 0.95f, 0.5f});  // 48: four uvs
  for (const uint8_t i : std::vector<uint8_t>{0, 1, 2, 0, 2, 3})
    buf.insert(buf.end(), {i, uint8_t{0}});  // 80: indices
  const size_t at = buf.size();              // 92: the image
  buf.insert(buf.end(), image.begin(), image.end());
  const std::string json =
      R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],
  "nodes":[{"name":"quad","mesh":0}],
  "meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2,
                            "material":0}]}],
  "materials":[{"name":"atlas","pbrMetallicRoughness":{"baseColorFactor":[0.5,1,1,1],
                "baseColorTexture":{"index":0})" +
      more + R"(}],
  "textures":[{"source":0},{"source":1},{"source":2}],
  "images":[{"bufferView":3,"mimeType":"image/png"},{"bufferView":3,"mimeType":"image/png"},
            {"bufferView":3,"mimeType":"image/png"}],
  "buffers":[{"byteLength":)" +
      std::to_string(buf.size()) + R"(,"uri":"data:application/octet-stream;base64,)" +
      base64(buf) + R"("}],
  "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":48},
                 {"buffer":0,"byteOffset":48,"byteLength":32},
                 {"buffer":0,"byteOffset":80,"byteLength":12},
                 {"buffer":0,"byteOffset":)" +
      std::to_string(at) + R"(,"byteLength":)" + std::to_string(image.size()) + R"(}],
  "accessors":[{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3",
                "min":[0,0,0],"max":[1,1,0]},
               {"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"},
               {"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"}]})";
  return a::load_gltf({reinterpret_cast<const uint8_t*>(json.data()), json.size()}, "quad.gltf",
                      options);
}

}  // namespace

TEST(a_palette_png_reads_at_a_packed_depth_with_its_transparency) {
  // Five pixels at 2 bits an index: red, blue, half-clear green, blue, red.
  const auto png =
      palette_png(5, 2, {0, 1, 2, 1, 0}, {255, 0, 0, 0, 0, 255, 0, 255, 0}, {255, 255, 128});
  const auto img = a::decode_png(png);
  CHECK(img.has_value());
  if (!img) return;
  CHECK(img->width == 5 && img->height == 1);
  const uint8_t want[5][4] = {
      {255, 0, 0, 255}, {0, 0, 255, 255}, {0, 255, 0, 128}, {0, 0, 255, 255}, {255, 0, 0, 255}};
  for (int x = 0; x < 5; ++x) CHECK(std::memcmp(&img->rgba[size_t(x) * 4], want[x], 4) == 0);
  // A flipped bit in a chunk fails its checksum.
  auto bad = png;
  bad[bad.size() - 20] ^= 1;
  CHECK(!a::decode_png(bad));
}

TEST(an_rgba_png_reads_under_every_filter_and_in_several_pieces) {
  // Five rows of six pixels, row y under filter y, its zlib stream cut into three IDAT chunks.
  constexpr int kW = 6, kH = 5, kStride = kW * 4;
  std::vector<uint8_t> want(static_cast<size_t>(kStride) * kH);
  for (size_t i = 0; i < want.size(); ++i) want[i] = static_cast<uint8_t>(i * 73 + (i >> 3) * 19);
  std::vector<uint8_t> raw;
  for (int y = 0; y < kH; ++y) {
    raw.push_back(static_cast<uint8_t>(y));
    for (int x = 0; x < kStride; ++x) {
      const auto at = [&](int xx, int yy) {
        return xx < 0 || yy < 0
                   ? 0
                   : int{want[static_cast<size_t>(yy) * kStride + static_cast<size_t>(xx)]};
      };
      const int left = at(x - 4, y), up = at(x, y - 1), corner = at(x - 4, y - 1);
      const int p = left + up - corner;
      const int dl = std::abs(p - left), du = std::abs(p - up), dc = std::abs(p - corner);
      const int paeth = dl <= du && dl <= dc ? left : du <= dc ? up : corner;
      const int guess[5] = {0, left, up, (left + up) / 2, paeth};
      raw.push_back(static_cast<uint8_t>(at(x, y) - guess[y]));
    }
  }
  ge::core::DeflateStream s;
  std::vector<uint8_t> z;
  ge::core::deflate_sync(s, raw, z);
  ge::core::deflate_finish(s, z);
  const auto png = [&](int height) {
    std::vector<uint8_t> out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> ihdr;
    put32(ihdr, kW);
    put32(ihdr, static_cast<uint32_t>(height));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(out, "IHDR", ihdr);
    const auto a_third = static_cast<std::ptrdiff_t>(z.size() / 3);
    chunk(out, "IDAT", {z.begin(), z.begin() + a_third});
    chunk(out, "IDAT", {z.begin() + a_third, z.begin() + 2 * a_third});
    chunk(out, "IDAT", {z.begin() + 2 * a_third, z.end()});
    chunk(out, "IEND", {});
    return out;
  };
  const auto img = a::decode_png(png(kH));
  CHECK(img && img->width == kW && img->height == kH && img->rgba == want);
  // More rows, or fewer, than its header says.
  CHECK(!a::decode_png(png(kH - 1)));
  CHECK(!a::decode_png(png(kH + 1)));
}

TEST(the_texel_is_the_nearest_and_repeats) {
  const auto read = a::decode_png(palette_png(2, 8, {0, 1}, {10, 20, 30, 40, 50, 60}, {}));
  CHECK(read.has_value());
  if (!read) return;
  const a::Image& img = *read;
  CHECK(a::texel(img, 0.2f, 0.5f)[0] == 10);
  CHECK(a::texel(img, 0.7f, 0.5f)[0] == 40);
  CHECK(a::texel(img, 1.2f, 0.5f)[0] == 10);
  CHECK(a::texel(img, -0.3f, 0.5f)[0] == 40);
  CHECK(a::srgb_to_linear(0) == 0.0f);
  CHECK(std::fabs(a::srgb_to_linear(255) - 1.0f) < 1e-6f);
  CHECK(std::fabs(a::srgb_to_linear(188) - 0.5f) < 0.01f);
}

TEST(a_colour_atlas_is_baked_into_parts_and_shared_vertices_split) {
  const a::LoadResult r = textured_quad(palette_png(2, 8, {0, 1}, {255, 0, 0, 0, 0, 255}, {}));
  CHECK(r.ok);
  const a::Mesh& m = r.model.meshes[0];
  // The atlas's own material, then a part a colour: red, then blue.
  CHECK(r.model.materials.size() == 3);
  CHECK(r.model.materials[1].name == "atlas#ff0000");
  CHECK(r.model.materials[2].name == "atlas#0000ff");
  CHECK(std::fabs(r.model.materials[1].rgb[0] - 0.5f) < 1e-6f);  // times the factor's 0.5
  CHECK(r.model.materials[1].rgb[1] == 0.0f && r.model.materials[2].rgb[2] == 1.0f);
  // Two vertices shared by both triangles are copied: six vertices, each triangle one part.
  CHECK(m.vertex_count() == 6 && m.indices.size() == 6);
  for (size_t t = 0; t < 6; t += 3) {
    const uint8_t p = m.parts[m.indices[t]];
    CHECK(p == m.parts[m.indices[t + 1]] && p == m.parts[m.indices[t + 2]]);
  }
  CHECK(m.parts[m.indices[0]] == 1 && m.parts[m.indices[3]] == 2);
  CHECK(m.positions.size() == 18 && m.normals.size() == 18 && m.joints.size() == 24 &&
        m.weights.size() == 24);
}

TEST(a_texture_it_cannot_read_keeps_the_factor_and_says_so) {
  const a::LoadResult r = textured_quad({0xff, 0xd8, 0xff, 0xe0, 1, 2, 3, 4});  // a JPEG's start
  CHECK(r.ok);
  CHECK(r.model.materials.size() == 1 && r.model.materials[0].rgb[0] == 0.5f);
  bool said = false;
  for (const auto& n : r.notes) said |= n.find("neither an 8-bit PNG") != std::string::npos;
  CHECK(said);
}

namespace {

std::vector<uint8_t> unhex(std::string_view hex) {
  const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2)
    out.push_back(static_cast<uint8_t>(digit(hex[i]) * 16 + digit(hex[i + 1])));
  return out;
}

// 16 x 16, the left half {200, 40, 60} and the right {20, 90, 210}, at quality 95 with the chroma
// whole (4:4:4) and halved (4:2:0).
const std::vector<uint8_t> kJpeg444 = unhex(
    "ffd8ffe000104a46494600010100000100010000ffdb004300020101010101020101010202020202040302020202"
    "0504040304060506060605060606070908060709070606080b08090a0a0a0a0a06080b0c0b0a0c090a0a0affdb00"
    "4301020202020202050303050a0706070a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a"
    "0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0affc00011080010001003011100021101031101ffc40015000101"
    "00000000000000000000000000000508ffc40014100100000000000000000000000000000000ffc4001501010100"
    "000000000000000000000000000907ffc40014110100000000000000000000000000000000ffda000c0301000211"
    "0311003f0099d3b2700cb20133826cf6032c804dffd9");
const std::vector<uint8_t> kJpeg420 = unhex(
    "ffd8ffe000104a46494600010100000100010000ffdb004300020101010101020101010202020202040302020202"
    "0504040304060506060605060606070908060709070606080b08090a0a0a0a0a06080b0c0b0a0c090a0a0affdb00"
    "4301020202020202050303050a0706070a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a"
    "0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0affc00011080010001003012200021101031101ffc40015000101"
    "00000000000000000000000000000508ffc40014100100000000000000000000000000000000ffc4001401010000"
    "0000000000000000000000000007ffc40019110002030100000000000000000000000000084584c3c4ffda000c03"
    "010002110311003f0099c19c066e57a5ebec213bf016b98fffd9");

bool close(const uint8_t* t, int r, int g, int b) {
  return std::abs(t[0] - r) <= 3 && std::abs(t[1] - g) <= 3 && std::abs(t[2] - b) <= 3 &&
         t[3] == 255;
}

}  // namespace

TEST(a_jpeg_reads_with_its_chroma_whole_or_halved) {
  for (const std::vector<uint8_t>* file : {&kJpeg444, &kJpeg420}) {
    const std::optional<a::Image> i = a::decode_jpeg(*file);
    CHECK(i && i->width == 16 && i->height == 16 && i->rgba.size() == 1024);
    if (!i) continue;
    CHECK(close(a::texel(*i, 0.1f, 0.1f), 200, 40, 60));
    CHECK(close(a::texel(*i, 0.9f, 0.9f), 20, 90, 210));
  }
  // A model's colour, normal and surface pictures alike.
  const a::LoadResult r =
      textured_quad(kJpeg444,
                    R"(,"metallicRoughnessTexture":{"index":1}},"normalTexture":{"index":2},
    "occlusionTexture":{"index":1})",
                    {.keep_textures = true});
  CHECK(r.ok && r.notes.empty() && r.model.images.size() == 3);
  // Not a JPEG, one cut inside its header, and none at all.
  CHECK(!a::decode_jpeg(std::vector<uint8_t>{1, 2, 3, 4, 5}) && !a::decode_jpeg({}));
  CHECK(!a::decode_jpeg(std::span(kJpeg444).first(100)));
}

TEST(a_material_keeps_its_normal_and_surface_pictures_with_their_factors) {
  const auto png = palette_png(2, 8, {0, 1}, {255, 0, 0, 0, 0, 255}, {});
  const std::string pbr = R"(,"metallicRoughnessTexture":{"index":1},"roughnessFactor":0.5},
    "normalTexture":{"index":2,"scale":0.75},"emissiveTexture":{"index":2},
    "emissiveFactor":[1,0.5,0],
    "extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":4}},
    "occlusionTexture":{"index":)";
  const a::LoadResult r = textured_quad(png, pbr + "1}", {.keep_textures = true});
  CHECK(r.ok && r.notes.empty() && r.model.images.size() == 3 && r.model.materials.size() == 1);
  const a::Material& m = r.model.materials[0];
  CHECK(m.texture == 0 && m.normal >= 0 && m.normal == m.glow && m.surface >= 0);
  CHECK(m.surface != m.normal && m.occlusion);
  CHECK(m.rough == 0.5f && m.metal == 1 && m.normal_scale == 0.75f);
  CHECK(m.glow_rgb[0] == 4 && m.glow_rgb[1] == 2 && m.glow_rgb[2] == 0);
  // An occlusion picture of its own is not read as the surface's red, and the reader is told.
  const a::LoadResult own = textured_quad(png, pbr + "2}", {.keep_textures = true});
  CHECK(own.ok && !own.model.materials[0].occlusion && own.notes.size() == 1);
  // Baked into parts, nothing is kept.
  const a::LoadResult baked = textured_quad(png, pbr + "1}");
  CHECK(baked.ok && baked.model.images.empty() && baked.model.materials[0].normal < 0);
}
