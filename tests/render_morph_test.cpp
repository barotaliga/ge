// Morph meshes (engine/render/morph.hpp), their CPU twins: two frames blend linearly with the
// normals renormalised and frames past the last clamped, a tinted texel takes its instance's
// ramp at its step in either region while a plain one keeps its sRGB colour decoded and a
// glowing one says so, a ramp runs from light to dark through its colour, and the atlas packs
// skins without overlap or fails when they cannot fit; a warp at its whole share leaves the draw
// alone, gone it draws nothing and pinches the figure toward its upright line, and as its share
// rises it only ever adds fragments, the head before the feet; along another axis its near end
// goes first, and with no pinch or shimmer no point moves. On a device, models read again into
// the same pipeline set keep its pipelines (no shader made again) and draw the same pixels.
//
// ge:summary Tests for morph meshes' CPU twins: frame blending, tinted texels, ramps, the atlas
// ge:keywords test morph pose_morph morph_texel tint ramp ramp_from atlas pack_morph_atlas glow
// ge:keywords warp warp_vertex warp_cut dissolve
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/morph.hpp"
#include "render/sky.hpp"

namespace {

using namespace ge::render;

MorphModel two_frames() {
  MorphModel m;
  m.positions = {{0, 0, 0, 1, 0, 0}, {2, 0, 0, 1, 4, 0}};
  m.normals = {{1, 0, 0, 0, 1, 0}, {0, 1, 0, 0, 1, 0}};
  m.uv = {0, 0, 1, 1};
  return m;
}

}  // namespace

TEST(a_slot_holds_its_skin_stretched_by_the_nearest_texel_with_the_marks) {
  MorphSkin skin;
  skin.width = 2;
  skin.height = 1;
  skin.rgba = {10, 20, 30, 255, 40, 50, 60, 255};
  skin.marks = {kMarkPlain, 7};
  const std::vector<uint8_t> t = slot_texels(skin);
  CHECK(t.size() == size_t{kMorphSlotSize} * kMorphSlotSize * 4);
  CHECK(t[0] == 10 && t[2] == 30 && t[3] == kMarkPlain);
  const size_t right = (size_t{kMorphSlotSize} * (kMorphSlotSize - 1) + kMorphSlotSize - 1) * 4;
  CHECK(t[right] == 40 && t[right + 3] == 7);
  const size_t mid = size_t{kMorphSlotSize / 2} * 4;  // the second texel starts half way
  CHECK(t[mid] == 40 && t[mid - 4] == 10);
  CHECK(slot_texels(MorphSkin{})[0] == 0);  // an empty skin: a clear slot
}

TEST(the_self_shadow_tiles_go_to_the_nearest_that_ask) {
  const auto asking = [](double z) {
    MorphDraw d;
    d.now.position[2] = z;
    d.shade[0] = 1;
    d.self_shadow = 1;
    return d;
  };
  std::vector<MorphDraw> draws = {asking(5), asking(2), asking(9), MorphDraw{}};
  draws[3].now.position[2] = 1;  // nearest, but asks for none
  const double eye[3] = {0, 0, 0};
  std::vector<int32_t> tiles;
  deal_self_shadows(draws, eye, MorphSeeThrough::dither, tiles);
  CHECK(tiles.size() == 4 && tiles[1] == 0 && tiles[0] == 1 && tiles[2] == 2 && tiles[3] == -1);
  // No shade, a shadow, a shell, a blended draw and a gone one ask for none.
  std::vector<MorphDraw> none(5, asking(3));
  none[0].shade[0] = 0;
  none[1].flat = true;
  none[2].shell_push = 0.01f;
  none[3].alpha = 0.5f;
  none[4].alpha = 0;
  deal_self_shadows(none, eye, MorphSeeThrough::blend, tiles);
  CHECK(std::all_of(tiles.begin(), tiles.end(), [](int32_t t) { return t == -1; }));
  // A dithered see-through draw is drawn solid: it asks.
  deal_self_shadows(std::span(none).subspan(3, 1), eye, MorphSeeThrough::dither, tiles);
  CHECK(tiles[0] == 0);
  // Past kMaxSelfShadows the farthest go without.
  std::vector<MorphDraw> crowd;
  for (uint32_t i = 0; i < kMaxSelfShadows + 6; ++i) crowd.push_back(asking(100.0 - i));
  deal_self_shadows(crowd, eye, MorphSeeThrough::dither, tiles);
  for (uint32_t i = 0; i < 6; ++i) CHECK(tiles[i] == -1);
  CHECK(tiles[kMaxSelfShadows + 5] == 0 && tiles[6] == static_cast<int32_t>(kMaxSelfShadows) - 1);
}

TEST(two_frames_blend_and_the_normals_stay_unit) {
  const MorphModel m = two_frames();
  std::vector<float> p, n;
  pose_morph(m, 0, 1, 0.5f, p, n);
  CHECK(p[0] == 1 && p[3] == 1 && p[4] == 2);
  CHECK(n[0] > 0.7071f && n[0] < 0.7072f && n[1] > 0.7071f && n[1] < 0.7072f);
  CHECK(n[4] == 1);
  pose_morph(m, 0, 9, 1.0f, p, n);  // a frame past the last is the last
  CHECK(p[0] == 2 && p[4] == 4);
}

TEST(a_tinted_texel_takes_its_ramp_and_a_plain_one_its_colour) {
  TintRamps ramps;
  const float red[3] = {0.6f, 0.05f, 0.04f}, blue[3] = {0.05f, 0.1f, 0.7f};
  CHECK(ramp_from(ramps, red) == 0 && ramp_from(ramps, blue) == 1 && ramps.rows() == 2);
  MorphSkin skin;
  skin.width = 4;
  skin.height = 1;
  skin.rgba = {255, 255, 255, 255, 0, 0, 0, 255, 188, 188, 188, 255, 0, 0, 0, 255};
  skin.marks = {kMarkPlain, static_cast<uint8_t>(kMarkTintA | 7), kMarkGlow,
                static_cast<uint8_t>(kMarkTintB | 15)};
  const uint32_t tint[2] = {1, 0};  // region A blue, B red
  float rgb[3], glow = -1;
  morph_texel(skin, ramps, tint, 0, 0, rgb, &glow);
  CHECK(rgb[0] == 1 && rgb[1] == 1 && rgb[2] == 1 && glow == 0);
  morph_texel(skin, ramps, tint, 1, 0, rgb, &glow);
  const float* step7 = &ramps.rgb[(size_t{1} * kTintSteps + 7) * 3];
  CHECK(rgb[0] == step7[0] && rgb[1] == step7[1] && rgb[2] == step7[2] && glow == 0);
  CHECK(rgb[2] > rgb[0]);  // blue
  morph_texel(skin, ramps, tint, 2, 0, rgb, &glow);
  CHECK(glow == 1 && rgb[0] > 0.49f && rgb[0] < 0.51f);  // sRGB 188 is about half in linear
  morph_texel(skin, ramps, tint, 3, 0, rgb, &glow);
  CHECK(rgb[0] == ramps.rgb[size_t{15} * 3] && rgb[0] > rgb[2]);  // red's darkest
}

TEST(a_ramp_runs_from_light_to_dark_through_its_colour) {
  TintRamps ramps;
  const float green[3] = {0.1f, 0.5f, 0.1f};
  ramp_from(ramps, green);
  float last = 2;
  for (size_t s = 0; s < kTintSteps; ++s) {
    const float g = ramps.rgb[s * 3 + 1];
    CHECK_MSG(g < last, "step " + std::to_string(s) + " is no darker than the one before");
    CHECK(ramps.rgb[s * 3 + 1] > ramps.rgb[s * 3] && ramps.rgb[s * 3 + 1] <= 1);
    last = g;
  }
  CHECK(ramps.rgb[1] > 0.5f && ramps.rgb[(size_t{kTintSteps} - 1) * 3 + 1] < 0.05f);
}

TEST(the_atlas_packs_without_overlap_and_refuses_what_cannot_fit) {
  std::vector<MorphModel> models(40);
  for (size_t i = 0; i < models.size(); ++i) {
    models[i].skin.width = 64 + static_cast<uint32_t>(i * 37 % 200);
    models[i].skin.height = 40 + static_cast<uint32_t>(i * 53 % 160);
  }
  std::vector<AtlasRect> r;
  CHECK(pack_morph_atlas(models, r) && r.size() == models.size());
  for (size_t a = 0; a < r.size(); ++a) {
    CHECK(r[a].w == models[a].skin.width && r[a].h == models[a].skin.height);
    CHECK(r[a].x + r[a].w <= kMorphAtlasSize && r[a].y + r[a].h <= kMorphAtlasSize);
    for (size_t b = a + 1; b < r.size(); ++b) {
      const bool apart = r[a].x + r[a].w <= r[b].x || r[b].x + r[b].w <= r[a].x ||
                         r[a].y + r[a].h <= r[b].y || r[b].y + r[b].h <= r[a].y;
      CHECK_MSG(apart, "skins " + std::to_string(a) + " and " + std::to_string(b) + " overlap");
    }
  }
  // More than the square holds: five skins each over half its side.
  std::vector<MorphModel> huge(5);
  for (MorphModel& m : huge) m.skin.width = m.skin.height = kMorphAtlasSize / 2 + 352;
  CHECK(!pack_morph_atlas(huge, r));
}

// The upload's bytes against one written vertex by vertex and texel by texel, for one worker and
// for many: models of different sizes, one with marks, one with no coordinates, one empty.
TEST(the_models_pack_to_the_same_bytes_with_any_workers) {
  std::vector<MorphModel> models(23);
  for (uint32_t m = 0; m < models.size(); ++m) {
    MorphModel& mm = models[m];
    const uint32_t n = m == 5 ? 0 : 3 + m * 7 % 40;
    for (uint32_t f = 0; f < 1 + m % 6; ++f) {
      std::vector<float> p, q;
      for (uint32_t v = 0; v < n; ++v) {
        const float a = static_cast<float>(m * 31 + f * 7 + v);
        p.insert(p.end(), {a, a * 0.5f, -a});
        const float s = std::sin(a), c = std::cos(a);
        q.insert(q.end(), {s * 0.6f, 0.8f, c * 0.6f});
      }
      mm.positions.push_back(p);
      mm.normals.push_back(q);
    }
    if (m != 4)
      for (uint32_t v = 0; v < n * 2; ++v) mm.uv.push_back(static_cast<float>(v) / 90.0f);
    for (uint32_t v = 0; v + 2 < n; ++v) mm.indices.insert(mm.indices.end(), {v, v + 1, v + 2});
    mm.skin.width = 5 + m * 3;
    mm.skin.height = 4 + m % 7;
    const uint32_t texels = mm.skin.width * mm.skin.height;
    for (uint32_t i = 0; i < texels * 4; ++i)
      mm.skin.rgba.push_back(static_cast<uint8_t>(i * 7 + m));
    if (m % 3 == 0)
      for (uint32_t i = 0; i < texels; ++i) mm.skin.marks.push_back(static_cast<uint8_t>(i * 5));
  }
  std::vector<AtlasRect> rects;
  CHECK(pack_morph_atlas(models, rects));
  std::vector<uint32_t> vertices, indices;
  std::vector<float> uvs;
  uint32_t rows = 1;
  for (const AtlasRect& a : rects) rows = std::max(rows, a.y + a.h);
  std::vector<uint8_t> atlas(size_t{kMorphAtlasSize} * rows * 4, 0);
  for (size_t m = 0; m < models.size(); ++m) {
    const MorphModel& mm = models[m];
    for (size_t f = 0; f < mm.positions.size(); ++f)
      for (size_t v = 0; v < mm.vertex_count(); ++v) {
        uint32_t w[4];
        pack_morph_vertex(&mm.positions[f][v * 3], &mm.normals[f][v * 3], w);
        vertices.insert(vertices.end(), w, w + 4);
      }
    for (size_t v = 0; v < size_t{mm.vertex_count()} * 2; ++v)
      uvs.push_back(mm.uv.empty() ? 0 : mm.uv[v]);
    indices.insert(indices.end(), mm.indices.begin(), mm.indices.end());
    for (size_t i = 0; i < size_t{mm.skin.width} * mm.skin.height; ++i) {
      const size_t x = rects[m].x + i % mm.skin.width, y = rects[m].y + i / mm.skin.width;
      uint8_t* t = &atlas[(y * kMorphAtlasSize + x) * 4];
      std::memcpy(t, &mm.skin.rgba[i * 4], 3);
      t[3] = mm.skin.marks.empty() ? kMarkPlain : mm.skin.marks[i];
    }
  }
  for (const size_t workers : {size_t{1}, size_t{8}}) {
    const MorphPacked got = pack_morph_models(models, rects, workers);
    CHECK(got.vertex_words == vertices.size() && got.atlas_h == rows);
    CHECK(std::memcmp(got.vertices.get(), vertices.data(), vertices.size() * 4) == 0);
    CHECK(got.uvs == uvs && got.indices == indices);
    CHECK(std::memcmp(got.atlas.get(), atlas.data(), atlas.size()) == 0);
    CHECK(got.first[22].vertex * size_t{4} +
              models[22].positions.size() * models[22].vertex_count() * 4 ==
          vertices.size());
  }
}

TEST(a_whole_warp_leaves_every_point_and_draws_every_fragment) {
  MorphWarp w;  // shown 1
  const float v[3] = {0.2f, 0.7f, -0.1f};
  float o[3];
  warp_vertex(w, 3.5f, v, o);
  for (int k = 0; k < 3; ++k) CHECK_BITS(o[k], v[k]);
  float edge = -1;
  CHECK(warp_cut(w, v, 0.7f, &edge) && edge == 0);
}

TEST(a_gone_warp_draws_nothing_and_pinches_toward_the_upright_line) {
  MorphWarp w;
  w.shown = 0;
  w.pinch = 1;
  w.shimmer = 1;
  w.low = -0.75f;
  w.high = 1.0f;
  for (int i = 0; i < 400; ++i) {
    const float p[3] = {0.01f * float(i % 37) - 0.2f, 0.004f * float(i) - 0.75f,
                        0.013f * float(i % 11) - 0.07f};
    float edge = 0;
    CHECK_MSG(!warp_cut(w, p, p[1], &edge), "fragment " + std::to_string(i) + " drawn at 0");
  }
  const float v[3] = {0.3f, 0.5f, -0.3f};
  float o[3];
  warp_vertex(w, 0, v, o);
  // Pinched to a fifth of its reach (the shimmer adds at most 6 cm), stretched up from the feet.
  CHECK(std::abs(o[0]) < 0.3f * 0.2f + 0.061f && std::abs(o[2]) < 0.3f * 0.2f + 0.061f);
  CHECK(o[1] > v[1]);
}

TEST(more_shown_draws_everything_less_shown_did_and_the_head_comes_first) {
  MorphWarp w;
  w.low = -0.75f;
  w.high = 1.0f;
  w.seed = 3.7f;
  int head[5] = {}, feet[5] = {};
  const float shares[5] = {0.1f, 0.3f, 0.5f, 0.7f, 0.9f};
  for (int i = 0; i < 2000; ++i) {
    const float p[3] = {0.0071f * float(i % 53) - 0.19f, -0.75f + 1.75f * float(i % 97) / 96.0f,
                        0.0093f * float(i % 29) - 0.13f};
    bool was = false;
    for (int s = 0; s < 5; ++s) {
      w.shown = shares[s];
      float edge = 0;
      const bool drawn = warp_cut(w, p, p[1], &edge);
      CHECK_MSG(!was || drawn, "point " + std::to_string(i) + " lost as the share rose");
      CHECK(edge >= 0 && edge <= 1);
      was = drawn;
      if (drawn && p[1] > 0.6f) head[s]++;
      if (drawn && p[1] < -0.4f) feet[s]++;
    }
  }
  CHECK_MSG(head[2] > feet[2], "half shown, the head should lead: head " + std::to_string(head[2]) +
                                   " feet " + std::to_string(feet[2]));
}

TEST(the_near_end_of_the_axis_goes_first_and_without_pinch_the_points_stay) {
  // Swept along +x: the -x side is the near end, under the cut last as the share falls.
  MorphWarp w;
  w.axis[0] = 1;
  w.axis[1] = 0;
  w.low = -0.3f;
  w.high = 0.3f;
  double near = 0, far = 0;
  for (int i = 0; i < 500; ++i) {
    const float y = 0.004f * float(i) - 1, z = 0.0007f * float(i % 41);
    const float a[3] = {-0.25f, y, z}, b[3] = {0.25f, y, z};
    near += warp_field(w, a, a[0]);
    far += warp_field(w, b, b[0]);
  }
  CHECK_MSG(near > far, "the near end's field should stand above the far end's");
  w.shown = 0.3f;
  const float v[3] = {0.2f, 0.4f, -0.1f};
  float o[3];
  warp_vertex(w, 1.25f, v, o);
  for (int k = 0; k < 3; ++k) CHECK_BITS(o[k], v[k]);
}

TEST(a_wound_soaks_round_itself_and_its_blood_runs_down_as_far_as_it_has_got) {
  MorphWound w;
  w.at[0] = 0, w.at[1] = 1.2f, w.at[2] = 0;
  w.size = 0.08f;
  w.run = 0;
  const float at[3] = {0, 1.2f, 0}, near[3] = {0.02f, 1.21f, 0}, far[3] = {0.3f, 1.2f, 0};
  const float below[3] = {0, 1.0f, 0}, above[3] = {0, 1.45f, 0};
  CHECK(wound_cover(w, at) == 1 && wound_cover(w, near) == 1);
  CHECK(wound_cover(w, far) == 0 && wound_cover(w, above) == 0);
  CHECK(wound_cover(w, below) == 0);  // nothing has run yet
  // Run 0.3 m down: blood somewhere across its line 0.2 m below, none past its bead, none above.
  w.run = 0.3f;
  float across = 0;
  for (int i = -20; i <= 20; ++i) {
    const float p[3] = {static_cast<float>(i) * 0.004f, 1.0f, 0};
    across = std::max(across, wound_cover(w, p));
  }
  CHECK(across > 0.9f);
  const float past[3] = {0, 1.2f - 0.3f - 0.08f, 0};
  CHECK(wound_cover(w, past) == 0 && wound_cover(w, above) == 0);
  // No wound: no blood.
  MorphWound none;
  CHECK(wound_cover(none, at) == 0);
}

TEST(a_normal_folded_into_one_word_unfolds_within_1e4_of_itself) {
  float worst = 0;
  int tried = 0;
  for (int i = -12; i <= 12; ++i) {
    for (int j = 0; j < 48; ++j) {  // a sphere of directions, the poles and the axes among them
      const double lat = i * (3.14159265358979 / 24), lon = j * (3.14159265358979 / 24);
      const float n[3] = {static_cast<float>(std::cos(lat) * std::cos(lon)),
                          static_cast<float>(std::cos(lat) * std::sin(lon)),
                          static_cast<float>(std::sin(lat))};
      float back[3];
      unfold_normal(fold_normal(n), back);
      for (int k = 0; k < 3; ++k) worst = std::max(worst, std::fabs(back[k] - n[k]));
      ++tried;
    }
  }
  CHECK_MSG(worst <= 1e-4f, "the worst component off by " + std::to_string(worst));
  CHECK(tried == 25 * 48);
  const float pos[3] = {1.5f, -2.25f, 1e6f}, up[3] = {0, 0, 1};
  uint32_t w[4];
  pack_morph_vertex(pos, up, w);
  float p[3];
  std::memcpy(p, w, sizeof p);
  CHECK(p[0] == 1.5f && p[1] == -2.25f && p[2] == 1e6f);  // the position's bits kept
  CHECK(w[3] == 0);  // straight up folds to the middle of the square
}

// A see-through draw's alpha under each mode: the dither blends nothing, blend keeps it, thirds
// steps it; 0 or less is never drawn and 1 or more is solid.
TEST(a_see_through_alpha_is_kept_or_stepped_by_the_mode) {
  using M = MorphSeeThrough;
  CHECK(morph_blend_alpha(M::dither, 0.4f) == 1.0f);
  CHECK(morph_blend_alpha(M::blend, 0.4f) == 0.4f);
  CHECK(morph_blend_alpha(M::thirds, 0.9f) == 1.0f);
  CHECK(morph_blend_alpha(M::thirds, 0.5f) == 2.0f / 3.0f);
  CHECK(morph_blend_alpha(M::thirds, 0.2f) == 1.0f / 3.0f);
  for (M m : {M::dither, M::blend, M::thirds}) {
    CHECK(morph_blend_alpha(m, 0.0f) == 0.0f);
    CHECK(morph_blend_alpha(m, -1.0f) == 0.0f);
    CHECK(morph_blend_alpha(m, 1.0f) == 1.0f);
  }
}

namespace {

// One square model, a triangle pair facing the eye, grey with no tint.
MorphModel square() {
  MorphModel m;
  m.positions = {{-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0}};
  m.normals = {{0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1}};
  m.uv = {0, 1, 1, 1, 1, 0, 0, 0};
  m.indices = {0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2};
  m.skin.width = m.skin.height = 2;
  m.skin.rgba.assign(16, 160);
  return m;
}

// The square drawn alone into targets of its own (depth kept from another draw would hide it), lit
// from every side, or by a lamp at the eye's side alone.
std::vector<uint8_t> draw_square(ge::gpu::Device& d, const ge::gpu::PipelineSet& set, Morph& morph,
                                 const wgpu::BindGroup& frame, bool material = true,
                                 bool lamp = false) {
  const FrameTargets targets = create_targets(d, "test.morph", 32, 32);
  FrameView v;
  v.eye[2] = -4;
  MorphDraw draw;
  for (int k = 0; k < 3; k++) (lamp ? draw.shade : draw.ambient)[k] = 1;
  if (lamp) draw.shade_dir[1] = 0, draw.shade_dir[2] = -1;
  draw.light_in_white = true;
  draw.material = material;
  const MorphDraw draws[1] = {draw};
  prepare_morph(d, morph, draws, v);
  FrameRecorder rec;
  rec.init(d, "test.morph.timer", 2);
  rec.begin_frame(d);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  encode_morph(morph, set, rec, e, targets, frame);
  rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  rec.after_submit(d);
  // The HDR target's half floats, 32 x 32 x 8 bytes: a row is 256, the copy's alignment.
  wgpu::BufferDescriptor bd{};
  bd.size = uint64_t{32} * 32 * 8;
  bd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  const wgpu::Buffer rb = d.device.CreateBuffer(&bd);
  wgpu::CommandEncoder copy = d.device.CreateCommandEncoder();
  wgpu::TexelCopyTextureInfo src{};
  src.texture = targets.hdr;
  wgpu::TexelCopyBufferInfo dst{};
  dst.buffer = rb;
  dst.layout.bytesPerRow = 256;
  dst.layout.rowsPerImage = 32;
  const wgpu::Extent3D size{32, 32, 1};
  copy.CopyTextureToBuffer(&src, &dst, &size);
  const wgpu::CommandBuffer cc = copy.Finish();
  d.queue.Submit(1, &cc);
  ge::gpu::wait(d, rb.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                               [](wgpu::MapAsyncStatus, wgpu::StringView) {}));
  std::vector<uint8_t> out(bd.size);
  if (const void* p = rb.GetConstMappedRange(0, bd.size)) std::memcpy(out.data(), p, out.size());
  rb.Unmap();
  return out;
}

}  // namespace

// A model read again into the same set takes the pipelines the first read made: none added, no
// error, and its draw gives the first one's pixels.
TEST(models_read_again_keep_the_sets_pipelines) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet set;
  const wgpu::BindGroupLayout layout = frame_layout(d);
  const wgpu::Buffer uniforms =
      make_buffer(d, "test.morph.uniforms", sizeof(FrameUniforms), wgpu::BufferUsage::Uniform);
  Sky sky;
  create_sky(d, set, sky, uniforms, layout);
  const MorphModel models[1] = {square()};
  const TintRamps ramps;
  Morph first, again;
  CHECK(create_morph(d, set, first, layout, models, ramps));
  const size_t made = set.size();
  CHECK(create_morph(d, set, again, layout, models, ramps));
  CHECK(set.size() == made && again.p_draw == first.p_draw && again.p_blend == first.p_blend);
  CHECK(set.finish(d));
  const FrameGroup frame = frame_group(d, layout, uniforms, sky);
  FrameUniforms staged{};
  FrameView v;
  v.eye[2] = -4;
  fill_uniforms(staged, v, 32, 32);
  d.queue.WriteBuffer(uniforms, 0, &staged, sizeof staged);
  const std::vector<uint8_t> a = draw_square(d, set, first, frame.all);
  const std::vector<uint8_t> b = draw_square(d, set, again, frame.all);
  CHECK(!a.empty() && a == b);
  CHECK(std::any_of(a.begin(), a.end(), [](uint8_t x) { return x != 0; }));
  CHECK(d.errors.load() == 0);
}

// A skin with a surface picture is drawn as a material by pipelines of its own, kept when the
// models are read again; asked for by its colour alone it gives the very pixels a skin without one
// does.
TEST(a_material_draws_by_its_own_pipelines_and_by_colour_alone_as_before) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet set;
  const wgpu::BindGroupLayout layout = frame_layout(d);
  const wgpu::Buffer uniforms =
      make_buffer(d, "test.morph.uniforms", sizeof(FrameUniforms), wgpu::BufferUsage::Uniform);
  Sky sky;
  create_sky(d, set, sky, uniforms, layout);
  const MorphModel plain[1] = {square()};
  MorphModel steel[1] = {square()};
  steel[0].skin.surface.width = steel[0].skin.surface.height = 1;
  steel[0].skin.surface.rgba = {255, 60, 255, 255};
  steel[0].skin.emissive.width = steel[0].skin.emissive.height = 1;
  steel[0].skin.emissive.rgba = {255, 255, 255, 255};  // the test's sky is dark: seen by its glow
  const TintRamps ramps;
  MorphModel dull[1] = {steel[0]};
  dull[0].skin.reflects = 0;
  // Black paint, no glow: a lamp shows on it by its highlight alone.
  MorphModel black[1] = {steel[0]}, painted[1];
  black[0].skin.emissive = {};
  black[0].skin.surface.rgba = {255, 60, 0, 255};
  for (size_t i = 0; i < black[0].skin.rgba.size(); i++)
    black[0].skin.rgba[i] = i % 4 == 3 ? 255 : 0;
  painted[0] = black[0];
  painted[0].skin.reflects = 0;
  Morph first, made, again, less, lacquer, paint;
  CHECK(create_morph(d, set, first, layout, plain, ramps));
  const size_t before = set.size();
  CHECK(create_morph(d, set, made, layout, steel, ramps));
  CHECK(set.size() == before + 2);
  CHECK(create_morph(d, set, again, layout, steel, ramps));
  CHECK(set.size() == before + 2 && again.p_material == made.p_material);
  CHECK(create_morph(d, set, less, layout, dull, ramps));
  CHECK(create_morph(d, set, lacquer, layout, black, ramps));
  CHECK(create_morph(d, set, paint, layout, painted, ramps));
  CHECK(set.finish(d));
  const FrameGroup frame = frame_group(d, layout, uniforms, sky);
  FrameUniforms staged{};
  FrameView v;
  v.eye[2] = -4;
  v.lamp_lux = 1000;  // an eye that sees: the room is shown in its white
  fill_uniforms(staged, v, 32, 32);
  d.queue.WriteBuffer(uniforms, 0, &staged, sizeof staged);
  const std::vector<uint8_t> colour = draw_square(d, set, first, frame.all);
  CHECK(colour == draw_square(d, set, made, frame.all, false));
  const std::vector<uint8_t> lit = draw_square(d, set, made, frame.all);
  CHECK(lit != colour);
  CHECK(lit == draw_square(d, set, again, frame.all));
  // The red of the picture's middle: the room's light in it goes with `reflects`, its glow stays.
  auto middle = [](const std::vector<uint8_t>& p) {
    uint16_t half = 0;
    std::memcpy(&half, p.data() + size_t{(16 * 32 + 16) * 8}, 2);
    return ge::render::half_to_float(half);
  };
  const std::vector<uint8_t> bare = draw_square(d, set, less, frame.all);
  CHECK(middle(bare) > 0 && middle(bare) < middle(lit));
  CHECK(middle(draw_square(d, set, lacquer, frame.all, true, true)) > 0);
  CHECK(middle(draw_square(d, set, paint, frame.all, true, true)) == 0);
  CHECK(d.errors.load() == 0);
}
