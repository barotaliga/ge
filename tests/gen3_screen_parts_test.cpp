// The shared screen pieces (kits/gen3/screen_parts.hpp): the crosshair marks read in order until
// the first missing or empty one and their density, a picture sampled between texels and wrapping,
// and the console's colours with the foot handed in.
//
// ge:summary Tests: the kit's screen pieces: crosshair marks, a picture sampled, console colours
// ge:keywords test gen3 crosshair_marks sample_picture console_style
// ge:skill gen3 testing
#include <map>
#include <optional>
#include <string>

#include "check.hpp"
#include "gen3/screen_parts.hpp"

namespace g3 = ge::gen3;

namespace {

const std::string kLook = "; read kits/gen3/screen_parts.cpp (skill: gen3)";

ge::ui::Image square(int side, uint8_t v) {
  ge::ui::Image img;
  img.width = img.height = side;
  img.rgba.assign(size_t(side) * size_t(side) * 4, v);
  return img;
}

}  // namespace

TEST(crosshair_marks_stop_at_the_first_missing_or_empty) {
  std::map<std::string, ge::ui::Image> pack{{"gfx/2d/crosshaira.tga", square(32, 1)},
                                            {"gfx/2d/crosshairb.tga", square(16, 2)},
                                            {"gfx/2d/crosshairc.tga", ge::ui::Image{}},
                                            {"gfx/2d/crosshaird.tga", square(8, 4)}};
  const g3::OpenPicture open = [&](const std::string& path) -> std::optional<ge::ui::Image> {
    auto it = pack.find(path);
    if (it == pack.end()) return std::nullopt;
    return it->second;
  };
  g3::CrosshairSet set;
  CHECK(g3::crosshair_marks(open, 48, set));
  CHECK_MSG(set.marks.size() == 2, "an empty mark ends the set" + kLook);
  CHECK_MSG(set.density == 32.0f / 48.0f,
            "density: the first mark's width over the drawn size" + kLook);
  pack.erase("gfx/2d/crosshaira.tga");
  g3::CrosshairSet none;
  CHECK_MSG(!g3::crosshair_marks(open, 24, none) && none.marks.empty(),
            "no first mark: no set" + kLook);
}

TEST(a_picture_is_sampled_between_texels_and_wraps) {
  ge::ui::Image img;
  img.width = 2;
  img.height = 1;
  img.rgba = {0, 0, 0, 255, 100, 0, 0, 255};
  // Texel centres at s 0.25 and 0.75: exact there, halfway between, and wrapping at the edges.
  CHECK(g3::sample_picture(img, 0.25, 0.5, 0) == 0.0f);
  CHECK(g3::sample_picture(img, 0.75, 0.5, 0) == 100.0f);
  CHECK_MSG(g3::sample_picture(img, 0.5, 0.5, 0) == 50.0f, "halfway between two texels" + kLook);
  CHECK_MSG(g3::sample_picture(img, 0.0, 0.5, 0) == 50.0f,
            "the left edge blends the right" + kLook);
  CHECK_MSG(g3::sample_picture(img, 1.25, 0.5, 0) == 0.0f, "a repeat past the edge" + kLook);
  CHECK_MSG(g3::sample_picture(img, -0.75, 0.5, 0) == 0.0f, "a repeat before the edge" + kLook);
  CHECK(g3::sample_picture(img, 0.6, 0.5, 3) == 255.0f);
}

TEST(the_console_colours_take_the_foot_from_the_game) {
  const ge::ui::Color foot = ge::ui::hex(0x000000, 0.6f);
  const ge::ui::ConsoleStyle st = g3::console_style(foot);
  CHECK_MSG(st.edge.r == foot.r && st.edge.a == foot.a && st.edge_px == 2, "the foot" + kLook);
  CHECK(st.kinds[2].g == 1.0f && st.kinds[2].r == 0.0f);  // chat green
  CHECK(st.kinds[3].b == 1.0f && st.kinds[3].r == 0.0f);  // a team's cyan
  CHECK(st.kinds[4].r == 1.0f && st.kinds[4].g == 0.0f);  // a whisper magenta
  CHECK(st.kinds[7].r == 1.0f && st.kinds[7].b == 0.0f);  // the last kind yellow
  CHECK(st.notify_band.a == 0.0f && st.cursor_glyph == 11 && st.image_focus_y == 0.0f);
  CHECK(g3::kConsoleGlyphWidth == 0.5f);
}
