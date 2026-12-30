// LAB `se-loading`: SHOOTER'S EDGE'S LOADING SCREEN AND ITS CONSOLE, drawn on the CPU as the window
// draws them: the start with no game, a game loading by its name, a tall phone, and the console of
// Shooter's Edge itself over its own plate.
//
// ge:summary Lab: Shooter's Edge's loading screen and console background over its metal plate
// ge:keywords lab se-loading loading-screen progress logo plate console-background
// ge:skill ui labs
#include <string>
#include <utility>

#include "console/console.hpp"
#include "console/view.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/menu/loading_page.hpp"
#include "shooters_edge/menu/shell_logo.hpp"
#include "shooters_edge/menu/shell_plate.hpp"
#include "ui/console.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace ui = ge::ui;
namespace sm = shooters_edge::menu;

gl::Picture drawn(const ui::DrawList& dl) {
  ui::Image img = ui::make_image(dl.width(), dl.height(), ui::hex(0x000000));
  ui::render(dl, img);
  gl::Picture p;
  p.width = img.width, p.height = img.height, p.rgba = std::move(img.rgba);
  return p;
}

void run(gl::Lab& lab) {
  struct Shot {
    const char* id;
    int w, h;
    sm::LoadingWork work;
  };
  const Shot shots[] = {
      {"start", 1920, 1080, {"", "Starting up", 0.22f}},
      {"game", 1920, 1080, {"Quake II", "Loading base1", 0.64f}},
      {"phone", 390, 844, {"Quake III Arena", "Loading the weapons", 0.41f}},
  };
  const ui::Image plate = sm::bake_plate(1920, 1080);
  for (const Shot& s : shots) {
    ui::DrawList dl;
    dl.begin(s.w, s.h);
    sm::draw_loading_page(dl, s.work, s.work.done, &plate, s.w, s.h);
    lab.shot({s.id,
              std::string("LOADING, ") + s.id,
              "The loading screen over the metal plate.",
              "the logo whole, the bar at its share, the words under it, all inside the screen",
              {{"done", std::to_string(static_cast<int>(s.work.done * 100)) + "%"}}},
             drawn(dl));
  }
  ge::console::Console con;
  ge::console::ConsoleView view{con};
  for (const char* line : {"Shooter's Edge", "Quake, Quake II and Quake III Arena found.",
                           "Type help for the commands, or press Escape for the menu."})
    con.print(line);
  view.toggle();
  for (int i = 0; i < 60; ++i) view.frame(1.0 / 30);
  ui::DrawList dl;
  dl.begin(1280, 720);
  dl.rect({0, 0, 1280, 720}, ui::hex(0x241a18));
  ui::ConsoleStyle style;
  style.edge = sm::kShellAccent;
  ui::draw_console(dl, view, style, &plate, 0);
  lab.shot({"console",
            "THE CONSOLE",
            "Shooter's Edge's own console over the metal plate.",
            "the lines easy to read over the plate",
            {}},
           drawn(dl));
}

const gl::LabSpec kSpec{
    "se-loading",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/menu/loading_page, shell_logo and shell_plate: the loading screen, the "
    "logo and the plate behind it and the console",
    "ui",
    "Does the loading screen show the logo, the bar and its words whole at every size, and can the "
    "console be read over the plate?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
