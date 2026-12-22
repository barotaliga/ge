// Pictures by name for a screen (kits/gen3/picture_book.hpp): a script's material before a file,
// what each script does with the caller's colour, added light, layers, and each name asked once.
//
// ge:summary Tests pictures by name: scripts before files, the caller's colour, layers, asked once
// ge:keywords test gen3 named_picture draw_named_picture rgbgen identity vertex white-gain
// ge:keywords adds layered
// ge:skill gen3 ui testing
#include "gen3/picture_book.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace gn = ge::gen3;
namespace ui = ge::ui;

constexpr const char* kScripts = R"(
gfx/white { { map gfx/a.tga blendfunc blend rgbGen identity } }
gfx/plain { { map gfx/a.tga blendfunc blend } }
gfx/tinted { { map gfx/a.tga blendfunc blend rgbGen vertex } }
gfx/faded { { map gfx/a.tga blendfunc blend rgbGen identity alphaGen vertex } }
gfx/glow { { map gfx/a.tga blendfunc add rgbGen vertex } }
gfx/two { { map gfx/a.tga } { map gfx/b.tga blendfunc add } }
gfx/lost { { map gfx/nowhere.tga rgbGen identity } }
)";

struct Book {
  br::MaterialBook materials;
  std::map<std::string, int> asked;
  gn::PictureBook art;
  Book() {
    const std::vector<br::ScriptFile> files{{"scripts/a.shader", kScripts}};
    materials = br::read_materials(files);
    art.materials = &materials;
    art.open = [this](const std::string& name) -> std::optional<ui::Image> {
      ++asked[name];
      if (name == "gfx/a.tga" || name == "gfx/lost") return ui::make_image(8, 4, {1, 1, 1, 1});
      if (name == "gfx/b.tga" || name == "gfx/loose") return ui::make_image(16, 16, {1, 1, 1, 1});
      return std::nullopt;
    };
  }
  // What is drawn for `name` in half-clear red.
  std::vector<ui::Box> drawn(const char* name) {
    ui::DrawList dl;
    dl.begin(640, 480);
    if (const gn::NamedPicture* p = gn::named_picture(art, name))
      gn::draw_named_picture(dl, art, *p, {10, 20, 30, 40}, 0.5F, 0, 1, 1, {1, 0, 0, 0.5F});
    std::vector<ui::Box> out;
    for (const ui::Cmd& c : dl.cmds()) out.push_back(c.box);
    return out;
  }
};

bool lit(const ui::Box& b, float r, float g, float a) {
  const ui::Color c = b.fill.stops[0].color;
  return c.r == r && c.g == g && c.a == a;
}

}  // namespace

TEST(a_script_says_whether_a_picture_takes_the_caller_s_colour) {
  Book b;
  CHECK(lit(b.drawn("gfx/loose").at(0), 1, 0, 0.5F));   // a file
  CHECK(lit(b.drawn("gfx/tinted").at(0), 1, 0, 0.5F));  // rgbGen vertex, its fade with it
  CHECK(lit(b.drawn("gfx/white").at(0), 2, 2, 1));      // white by the script
  CHECK(lit(b.drawn("gfx/plain").at(0), 1, 1, 1));      // nothing said: the default light
  CHECK(lit(b.drawn("gfx/faded").at(0), 2, 2, 0.5F));   // white, the caller's fade alone
  const ui::Box cut = b.drawn("gfx/tinted").at(0);
  CHECK(cut.rect.x == 10 && cut.rect.h == 40 && cut.uv.x == 4 && cut.uv.w == 4 && cut.uv.h == 4);
}

TEST(added_light_and_layers_are_drawn_as_their_script_says) {
  Book b;
  CHECK(b.drawn("gfx/glow").at(0).blend == ui::Blend::add);
  const std::vector<ui::Box> two = b.drawn("gfx/two");
  CHECK(two.size() == 2 && two[0].image->width == 8 && two[1].image->width == 16);
}

TEST(a_name_is_asked_once_and_a_script_without_its_picture_falls_to_the_file) {
  Book b;
  CHECK(gn::named_picture(b.art, "gfx/gone") == nullptr);
  CHECK(gn::named_picture(b.art, "gfx/gone") == nullptr);
  CHECK(b.asked["gfx/gone"] == 1);
  CHECK(lit(b.drawn("gfx/lost").at(0), 1, 0, 0.5F));
  CHECK(gn::named_picture(b.art, "gfx/a.tga") == gn::named_picture(b.art, "gfx/a.tga"));
  gn::PictureBook bare;  // nothing to open with
  CHECK(gn::named_picture(bare, "gfx/a.tga") == nullptr);
}
