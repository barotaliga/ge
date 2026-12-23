// Tests: a material's stages played over a frame that keeps light (kits/brush/app/
// material_over.hpp, material_scene.hpp's `over_parts`). A stage's blend becomes one draw or two:
// an add or an alpha blend is light, a multiply a factor, a blend whose destination reads the
// source's colour while the source adds light is the frame multiplied first and the light added
// after, and a factor that reads the frame's alpha reads 1. The frame's projection takes a point
// in map units from the eye to the same clip place the frame's own surfaces reach. A scene built
// for marked stages holds only the marked textures' surfaces, each material cut down to its
// marked stages. The view through a mirror puts a point where its image lies in the frame. The
// frame's flat fog takes each draw by its blend: laid over turns toward the fog, added light and
// a lift fade, a multiply turns toward one.
//
// ge:summary Test: stages played over a light-keeping frame: blend parts, clip rows, stage masks
// ge:keywords test brush material over over_parts frame_clip_rows stage-mask only played-over
// ge:keywords portal_frame mirror flat_fade flat-fog
// ge:skill brush testing
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/app/material_draw_internal.hpp"
#include "brush/app/material_over.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material_face.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

br::MaterialBook book_of(const std::string& text) {
  const br::ScriptFile file{"scripts/test.shader", text};
  return br::read_materials({&file, 1}, {}, {});
}

// One stage with the blend `blend` (the words after blendFunc; empty: none).
br::Stage stage_with(const std::string& blend) {
  std::string text = "textures/t/one\n{\n\t{\n\t\tmap textures/t/one.tga\n";
  if (!blend.empty()) text += "\t\tblendFunc " + blend + "\n";
  text += "\t}\n}\n";
  const br::MaterialBook book = book_of(text);
  const br::Material* m = book.find("textures/t/one");
  CHECK(m != nullptr && m->drawn() == 1);
  return m != nullptr && m->drawn() == 1 ? m->stages[0] : br::Stage{};
}

struct Parts {
  int count = 0;
  ba::OverPart part[2];
};
Parts parts_of(const std::string& blend) {
  Parts p;
  p.count = ba::over_parts(stage_with(blend), p.part);
  return p;
}

bool is(const ba::OverPart& p, br::Factor src, br::Factor dst, ba::OverColour colour) {
  return p.src == src && p.dst == dst && p.colour == colour;
}

TEST(a_stage_that_paints_or_adds_is_light) {
  using ba::OverColour;
  using br::Factor;
  // No blend: the stage's colour replaces what is there, as light.
  Parts p = parts_of("");
  CHECK(p.count == 1 && is(p.part[0], Factor::one, Factor::zero, OverColour::light));
  p = parts_of("GL_ONE GL_ONE");
  CHECK(p.count == 2 && is(p.part[0], Factor::dst_colour, Factor::one, OverColour::lift) &&
        is(p.part[1], Factor::one, Factor::one, OverColour::light));
  p = parts_of("GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA");
  CHECK(p.count == 1 &&
        is(p.part[0], Factor::src_alpha, Factor::one_minus_src_alpha, OverColour::light));
  p = parts_of("GL_SRC_ALPHA GL_ONE");
  CHECK(p.count == 2 && is(p.part[0], Factor::dst_colour, Factor::one, OverColour::lift_alpha) &&
        is(p.part[1], Factor::src_alpha, Factor::one, OverColour::light));
}

TEST(a_stage_that_multiplies_the_frame_is_a_factor) {
  using ba::OverColour;
  using br::Factor;
  // The frame times the colour, either way the script writes it.
  Parts p = parts_of("GL_DST_COLOR GL_ZERO");
  CHECK(p.count == 1 && is(p.part[0], Factor::dst_colour, Factor::zero, OverColour::factor));
  p = parts_of("GL_ZERO GL_SRC_COLOR");
  CHECK(p.count == 1 && is(p.part[0], Factor::zero, Factor::src_colour, OverColour::factor));
  // The frame times what the colour leaves of one: the factor is made from what is left.
  p = parts_of("GL_ZERO GL_ONE_MINUS_SRC_COLOR");
  CHECK(p.count == 1 &&
        is(p.part[0], Factor::zero, Factor::one_minus_src_colour, OverColour::factor_left));
  // Twice the product: still one draw, the colour a factor on both sides.
  p = parts_of("GL_DST_COLOR GL_SRC_COLOR");
  CHECK(p.count == 1 && is(p.part[0], Factor::dst_colour, Factor::src_colour, OverColour::factor));
}

TEST(light_added_while_the_frame_is_scaled_by_the_colour_is_two_draws) {
  using ba::OverColour;
  using br::Factor;
  // The colour is a factor on the frame and light on top of it: the frame first, then the light.
  Parts p = parts_of("GL_ONE GL_ONE_MINUS_SRC_COLOR");
  CHECK(p.count == 2);
  CHECK(is(p.part[0], Factor::zero, Factor::one_minus_src_colour, OverColour::factor_left));
  CHECK(is(p.part[1], Factor::one, Factor::one, OverColour::light));
  p = parts_of("GL_SRC_ALPHA GL_SRC_COLOR");
  CHECK(p.count == 2);
  CHECK(is(p.part[0], Factor::zero, Factor::src_colour, OverColour::factor));
  CHECK(is(p.part[1], Factor::src_alpha, Factor::one, OverColour::light));
}

// A picture laid down before its lightmap multiplies it is not held to white first; one nothing
// multiplies after is, and a detail stage does not count.
TEST(a_stage_a_later_one_multiplies_keeps_its_light_past_white) {
  const br::MaterialBook book = book_of(R"(textures/t/fire
{
	{
		map textures/t/fire.tga
	}
	{
		map textures/t/ring.tga
		blendFunc blend
	}
	{
		map textures/t/shade.tga
		blendFunc GL_DST_COLOR GL_ONE_MINUS_DST_ALPHA
	}
	{
		map textures/t/glow.tga
		blendFunc add
	}
}
)");
  const br::Material* m = book.find("textures/t/fire");
  CHECK(m != nullptr && m->drawn() == 4);
  if (m == nullptr || m->drawn() != 4) return;
  CHECK(ba::dimmed_after(*m, 0));
  CHECK(ba::dimmed_after(*m, 1));
  CHECK(!ba::dimmed_after(*m, 2));
  CHECK(!ba::dimmed_after(*m, 3));
}

TEST(a_stack_of_added_layers_is_held_to_white_by_its_last) {
  // A torch's two flames and its ball come to more than white together: held to it, the orange
  // goes yellow as a display's clamp makes it, not pale pink. One layer alone holds nothing; a
  // cut-out's lightmap (equal depth) dims nothing round it, a lightmap over the whole face does.
  const br::MaterialBook book = book_of(R"(textures/t/torch
{
	{
		map textures/t/one.tga
		blendFunc add
	}
	{
		map textures/t/two.tga
		blendFunc add
	}
}
textures/t/lamp
{
	{
		map textures/t/glow.tga
		blendFunc add
	}
}
textures/t/ring
{
	{
		map textures/t/one.tga
		blendFunc add
	}
	{
		map textures/t/two.tga
		blendFunc add
	}
	{
		map textures/t/cut.tga
		alphaFunc GE128
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		depthFunc equal
	}
}
textures/t/dimmed
{
	{
		map textures/t/one.tga
		blendFunc add
	}
	{
		map textures/t/two.tga
		blendFunc add
	}
	{
		map textures/t/shade.tga
		blendFunc GL_DST_COLOR GL_ZERO
	}
}
)");
  const br::Material* torch = book.find("textures/t/torch");
  const br::Material* lamp = book.find("textures/t/lamp");
  const br::Material* ring = book.find("textures/t/ring");
  const br::Material* dimmed = book.find("textures/t/dimmed");
  CHECK(torch && lamp && ring && dimmed);
  if (!torch || !lamp || !ring || !dimmed) return;
  CHECK(!ba::held_after(*torch, 0) && ba::held_after(*torch, 1));
  CHECK(!ba::held_after(*lamp, 0));
  CHECK(!ba::held_after(*ring, 0) && ba::held_after(*ring, 1) && !ba::held_after(*ring, 2));
  CHECK(!ba::held_after(*dimmed, 1) && ba::dimmed_after(*dimmed, 1));
}

// One unlit picture laid by its alpha is a mist; a lightmap in it, a cut, light added or a second
// stage is not.
TEST(a_mist_is_one_unlit_picture_laid_by_its_alpha) {
  const auto mist = [](const std::string& stages) {
    const br::MaterialBook book = book_of("textures/t/one\n{\n" + stages + "}\n");
    const br::Material* m = book.find("textures/t/one");
    CHECK(m != nullptr);
    return m != nullptr && ba::is_mist(*m);
  };
  const std::string bank =
      "\t{\n\t\tmap textures/t/haze.tga\n\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n"
      "\t\trgbGen identity\n\t}\n";
  CHECK(mist(bank));
  CHECK(!mist(bank + bank));
  CHECK(!mist("\t{\n\t\tmap textures/t/haze.tga\n\t\tblendFunc GL_ONE GL_ONE\n\t}\n"));
  CHECK(!mist("\t{\n\t\tmap textures/t/haze.tga\n\t}\n"));
  CHECK(
      !mist("\t{\n\t\tmap textures/t/haze.tga\n\t\tblendFunc blend\n"
            "\t\talphaFunc GE128\n\t}\n"));
  CHECK(!mist("\t{\n\t\tmap $lightmap\n\t\tblendFunc blend\n\t}\n"));
}

// The glow on a far land's horizon: the same, added by its alpha.
TEST(a_haze_is_one_unlit_picture_added_by_its_alpha) {
  const auto haze = [](const std::string& blend) {
    const br::MaterialBook book =
        book_of("textures/t/one\n{\n\t{\n\t\tmap textures/t/haze.tga\n\t\tblendFunc " + blend +
                "\n\t}\n}\n");
    const br::Material* m = book.find("textures/t/one");
    CHECK(m != nullptr);
    return m != nullptr && ba::is_haze(*m) && !ba::is_mist(*m);
  };
  CHECK(haze("GL_SRC_ALPHA GL_ONE"));
  CHECK(!haze("GL_ONE GL_ONE"));
  CHECK(!haze("blend"));
}

// The skies whose two layers are drawn as the display shows them: one that covers, one laid over
// it.
TEST(thin_clouds_over_a_sky_are_two_layers) {
  const auto clouds = [](const std::string& stages, const std::string& words) {
    const br::MaterialBook book = book_of("textures/t/one\n{\n" + words + stages + "}\n");
    const br::Material* m = book.find("textures/t/one");
    CHECK(m != nullptr);
    return m != nullptr && ba::clouds_over_sky(*m);
  };
  const std::string sky = "\tskyparms - 200 -\n";
  const std::string stars = "\t{\n\t\tmap textures/t/stars.tga\n\t\tdepthWrite\n\t}\n";
  const std::string thin = "\t{\n\t\tmap textures/t/thin.tga\n\t\tblendFunc blend\n\t}\n";
  const std::string added = "\t{\n\t\tmap textures/t/thin.tga\n\t\tblendFunc add\n\t}\n";
  CHECK(clouds(stars + thin, sky));
  CHECK(!clouds(stars + thin, ""));
  CHECK(!clouds(stars, sky));
  CHECK(!clouds(stars + added, sky));
  CHECK(!clouds(added + thin, sky));
  CHECK(!clouds(stars + thin + thin, sky));
}

// A frame's records: a mesh by the widest material but a sky's (no mesh is drawn by one), and
// never more than the device binds at once, or its buffer is refused and nothing is drawn.
TEST(a_frames_records_fit_what_the_device_binds) {
  using namespace ba::detail::material_draw;
  ba::MaterialScene scene;
  scene.materials.resize(2);
  scene.materials[0].material.stages.resize(1);
  scene.materials[1].material.stages.resize(4);
  scene.materials[1].material.sky = true;
  scene.runs.resize(1);
  ba::MeshRoom meshes;
  const size_t none = records_of_view(scene, meshes, true);
  meshes.meshes = 1000;
  const size_t each = records_of(scene.materials[0], true);
  const size_t view = records_of_view(scene, meshes, true);
  CHECK(view == none + 1000 * each);
  CHECK(records_held(view, 2, uint64_t(1) << 32) == 2 * view);
  CHECK(records_held(view, 2, 100 * sizeof(ba::StageRecord) + 7) == 100);
}

// How each draw of a stage gives way to the frame's flat fog (material_draw_internal.hpp's
// `flat_fade`), by the blend its part draws with.
uint32_t flat_of(const ba::OverPart& part) {
  const ba::MaterialDraw::State state{uint8_t(part.src), uint8_t(part.dst), false,
                                      uint8_t(1),        uint8_t(0),        false};
  return ba::detail::material_draw::flat_fade(state);
}

TEST(the_flat_fog_takes_each_draw_by_its_blend) {
  // Laid over (painted, alpha blended): toward the fog's colour.
  Parts p = parts_of("");
  CHECK(flat_of(p.part[0]) == 1);
  p = parts_of("GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA");
  CHECK(flat_of(p.part[0]) == 1);
  // Premultiplied: toward the fog's colour times the alpha.
  p = parts_of("GL_ONE GL_ONE_MINUS_SRC_ALPHA");
  CHECK(p.count >= 1 && flat_of(p.part[p.count - 1]) == 2);
  // Added light and the lift before it: both fade.
  p = parts_of("GL_ONE GL_ONE");
  CHECK(p.count == 2 && flat_of(p.part[0]) == 3 && flat_of(p.part[1]) == 3);
  // A multiply of the frame: toward one; what the colour leaves of one: toward nothing.
  p = parts_of("GL_DST_COLOR GL_ZERO");
  CHECK(flat_of(p.part[0]) == 4);
  p = parts_of("GL_ZERO GL_SRC_COLOR");
  CHECK(flat_of(p.part[0]) == 4);
  p = parts_of("GL_ZERO GL_ONE_MINUS_SRC_COLOR");
  CHECK(flat_of(p.part[0]) == 3);
  // The sky box (no blend given) is laid over.
  CHECK(ba::detail::material_draw::flat_fade(ba::detail::material_draw::kSkyBoxState) == 1);
}

TEST(the_frame_keeps_no_alpha_so_a_factor_reading_it_reads_one) {
  using ba::OverColour;
  using br::Factor;
  Parts p = parts_of("GL_ONE GL_DST_ALPHA");
  CHECK(p.count == 2 && is(p.part[0], Factor::dst_colour, Factor::one, OverColour::lift) &&
        is(p.part[1], Factor::one, Factor::one, OverColour::light));
  p = parts_of("GL_ONE GL_ONE_MINUS_DST_ALPHA");
  CHECK(p.count == 1 && is(p.part[0], Factor::one, Factor::zero, OverColour::light));
  p = parts_of("GL_DST_ALPHA GL_ONE");
  CHECK(p.count == 2 && is(p.part[0], Factor::dst_colour, Factor::one, OverColour::lift) &&
        is(p.part[1], Factor::one, Factor::one, OverColour::light));
  p = parts_of("GL_ONE_MINUS_DST_ALPHA GL_ONE");
  CHECK(p.count == 1 && is(p.part[0], Factor::zero, Factor::one, OverColour::factor));
}

TEST(the_frames_projection_places_a_point_in_map_units_from_the_eye) {
  // Any matrix, column by column: the frame's own route is the point turned to the engine's
  // axes (x, z, y) in metres and multiplied; the rows give the same clip place.
  float vp[16];
  for (int i = 0; i < 16; ++i) vp[i] = 0.25f + 0.37f * float(i) - 0.011f * float(i * i);
  float rows[4][4];
  ba::frame_clip_rows(vp, rows);
  const float from_eye[3] = {120.0f, -40.0f, 16.5f};  // map units
  const auto u = float(br::kUnitM);
  const float metres[4] = {from_eye[0] * u, from_eye[2] * u, from_eye[1] * u, 1.0f};
  for (int r = 0; r < 4; ++r) {
    float frame = 0;
    for (int c = 0; c < 4; ++c) frame += vp[c * 4 + r] * metres[c];
    const float ours =
        rows[r][0] * from_eye[0] + rows[r][1] * from_eye[1] + rows[r][2] * from_eye[2] + rows[r][3];
    CHECK(std::fabs(frame - ours) <= 1e-4f * (1.0f + std::fabs(frame)));
  }
}

TEST(a_mirrors_view_puts_a_point_on_the_pixel_its_image_takes_in_the_frame) {
  // The frame: the engine's own camera for an eye on the map.
  constexpr double kRadians = 3.14159265358979323846 / 180.0;
  ba::MaterialView eye;
  const float stands[3] = {40.0f, -120.0f, 56.0f};
  for (int k = 0; k < 3; ++k) eye.eye[k] = stands[k];
  eye.yaw = 25;
  eye.pitch = 8;
  ge::render::FrameView fv;
  br::to_engine(eye.eye, fv.eye);
  fv.heading = (90.0 - double(eye.yaw)) * kRadians;
  fv.pitch = -double(eye.pitch) * kRadians;
  fv.fov_y = double(eye.fov_y) * kRadians;
  fv.near_m = double(eye.near_units) * br::kUnitM;
  ge::render::FrameUniforms frame{};
  ge::render::fill_uniforms(frame, fv, 640, 480);
  // A mirror in the plane x = 300, facing the eye.
  ba::ScenePortal glass;
  glass.plane[0] = -1;
  glass.plane[3] = -300;
  ba::PortalPlace stood;
  stood.origin[0] = 300;
  const ba::PortalView view = ba::through(glass, stood, ba::eye_of(eye), 0);
  CHECK(view.mirrored);
  float view_proj[16], inverse[16], at[3], plane[4];
  ba::portal_frame(frame, eye, view, view_proj, inverse, at, plane);
  // The view's eye stands as far behind the glass as the eye before it.
  const auto unit = float(br::kUnitM);
  const auto metres = [&](const float map[3], float out[3]) {
    out[0] = map[0] * unit, out[1] = map[2] * unit, out[2] = map[1] * unit;
  };
  const float image_of_eye[3] = {560.0f, -120.0f, 56.0f};
  float want[3];
  metres(image_of_eye, want);
  for (int k = 0; k < 3; ++k) CHECK(std::fabs(at[k] - want[k]) < 1e-4f);
  // A point before the glass lands, in the view, where its image behind the glass lands in the
  // frame: the view's picture laid in the surface texel for pixel is the mirror's.
  const float point[3] = {200.0f, -60.0f, 80.0f}, image[3] = {400.0f, -60.0f, 80.0f};
  float p[3], q[3];
  metres(point, p);
  metres(image, q);
  for (int row = 0; row < 4; ++row) {
    float in_view = view_proj[12 + row], in_frame = frame.view_proj[12 + row];
    for (int k = 0; k < 3; ++k) {
      in_view += view_proj[k * 4 + row] * (p[k] - at[k]);
      in_frame += frame.view_proj[k * 4 + row] * (q[k] - float(frame.eye[k]));
    }
    CHECK(std::fabs(in_view - in_frame) <= 2e-4f * (1.0f + std::fabs(in_frame)));
  }
  // What is before the glass is kept, what is behind it dropped.
  CHECK(plane[0] * p[0] + plane[1] * p[1] + plane[2] * p[2] + plane[3] > 0);
  CHECK(plane[0] * q[0] + plane[1] * q[1] + plane[2] * q[2] + plane[3] < 0);
  // The inverse takes the view's clip space back.
  for (int row = 0; row < 4; ++row) {
    for (int col = 0; col < 4; ++col) {
      float sum = 0;
      for (int k = 0; k < 4; ++k) sum += inverse[k * 4 + row] * view_proj[col * 4 + k];
      CHECK(std::fabs(sum - (row == col ? 1.0f : 0.0f)) < 1e-3f);
    }
  }
}

const char* kScript = R"(
textures/t/lamp
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/lamp.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
	{
		map textures/t/lamp_glow.tga
		blendFunc GL_ONE GL_ONE
		rgbGen wave sin 0.5 0.5 0 1
	}
}
textures/t/flame
{
	{
		map textures/t/flame.tga
		blendFunc GL_ONE GL_ONE
	}
}
textures/t/wall
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
)";

bool any_picture(std::string_view, ge::assets::Image* out) {
  out->width = 4;
  out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 180);
  return true;
}

// Three faces side by side, one of each texture.
br::Map three_faces() {
  br::Map m;
  m.family = br::Family::v46;
  m.version = 46;
  for (const char* name : {"textures/t/lamp", "textures/t/flame", "textures/t/wall"}) {
    br::Texture t;
    t.name = name;
    m.textures.push_back(t);
  }
  m.lightmaps.push_back({2, 2, 0});
  m.light_rgb.assign(12, 128);
  for (uint32_t t = 0; t < 3; ++t) {
    br::Surface s;
    s.texture = t;
    s.first = uint32_t(m.indices.size());
    s.lightmap = t == 1 ? -1 : 0;
    const auto base = uint32_t(m.vertices.size());
    const float x = 64.0f * float(t);
    const float at[4][3] = {{x, 0, 0}, {x + 64, 0, 0}, {x + 64, 0, 64}, {x, 0, 64}};
    for (const auto& p : at) {
      br::Vertex v;
      for (int k = 0; k < 3; ++k) v.pos[k] = p[k];
      v.nrm[1] = -1;
      m.vertices.push_back(v);
      const uint8_t white[4] = {255, 255, 255, 255};
      m.vertex_rgba.insert(m.vertex_rgba.end(), white, white + 4);
    }
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
    s.count = 6;
    m.surfaces.push_back(s);
  }
  br::Model world;
  world.surface_count = uint32_t(m.surfaces.size());
  for (int k = 0; k < 3; ++k) world.mins[k] = -8, world.maxs[k] = 200;
  m.models.push_back(world);
  return m;
}

TEST(a_scene_for_marked_stages_holds_only_them) {
  const br::Map map = three_faces();
  const br::MaterialBook book = book_of(kScript);
  // Everything: three runs.
  ba::MaterialScene whole;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &whole));
  CHECK(whole.runs.size() == 3);

  // What a renderer of one picture a surface plays over its frame: the lamp's glow alone (the
  // one stage after its picture that adds light), the flame whole, the wall not at all.
  const std::vector<uint32_t> only = br::textures_played_over(map, book);
  CHECK(only.size() == 3);
  if (only.size() != 3) return;
  CHECK(only[0] != 0 && only[0] != ~0u && (only[0] & 1u) == 0);
  CHECK(only[1] == ~0u && only[2] == 0);
  ba::MaterialScene scene;
  std::string why;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &scene, &why, only));
  CHECK(scene.runs.size() == 2);
  bool lamp = false, flame = false;
  for (const ba::SceneRun& run : scene.runs) {
    const br::Material& m = scene.materials[run.material].material;
    CHECK(m.name != "textures/t/wall");
    if (m.name == "textures/t/lamp") {
      lamp = true;
      // Its one stage left is the glow: an add with a wave for its colour, no lightmap.
      CHECK(m.drawn() == 1);
      if (m.drawn() != 1) continue;
      CHECK(m.stages[0].src == br::Factor::one && m.stages[0].dst == br::Factor::one);
      CHECK(m.stages[0].colour == br::ColourFrom::wave);
      CHECK(scene.materials[run.material].pictures.size() == 1);
    }
    if (m.name == "textures/t/flame") {
      flame = true;
      CHECK(m.drawn() == 1);
    }
  }
  CHECK(lamp && flame);
  // The vertices stay in step with the map's, whatever is left out.
  CHECK(scene.vertices.size() == map.vertices.size());

  // No texture marked: a scene with nothing to draw.
  const std::vector<uint32_t> none = {0, 0, 0};
  ba::MaterialScene empty;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &empty, &why, none));
  CHECK(empty.runs.empty());
}

}  // namespace
