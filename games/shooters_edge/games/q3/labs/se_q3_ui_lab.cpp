// The se-q3-ui lab: a Quake III Arena menu module hosted (games/q3/client/q3_ui_host.hpp) as the
// window would host a mod's: the module (`--module`, or the packs' own `vm/ui.qvm`) starts, opens
// its main menu and is handed keys one at a time (`--keys`, the game's key names); after each it is
// refreshed half a second on and its page drawn with the packs' pictures (q3_cgame_draw.hpp), the
// figures it turns among them. The table says what each page asked for and what it ran.
//
// Without packs there is no module to run: the lab says so and draws nothing.
//
// ge:summary The se-q3-ui lab: a Quake III Arena menu module hosted, keys in, its pages drawn
// ge:keywords lab se-q3-ui q3 ui ui-host mod-menu hosted-module key-event set-active-menu
// ge:skill labs quakec ui
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/keys.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_draw.hpp"
#include "shooters_edge/games/q3/client/q3_ui_host.hpp"
#include "ui/raster.hpp"

namespace {

namespace cl = ge::classic;
namespace gl = ge::lab;
namespace client = shooters_edge::client;
namespace ui = ge::ui;

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

std::vector<std::string> words_of(const std::string& list, char cut = ',') {
  std::vector<std::string> out;
  for (size_t at = 0; at < list.size();) {
    const size_t comma = std::min(list.find(cut, at), list.size());
    if (comma > at) out.push_back(list.substr(at, comma - at));
    at = comma + 1;
  }
  return out;
}

gl::Picture draw(client::Q3HudArt& art, client::Q3HudFigures& figures, const client::Q3Ui& u,
                 const client::Q3CgameFrame& frame, int w, int h, int& missing) {
  ui::Image target = ui::make_image(w, h, ui::Color{0.02F, 0.02F, 0.03F, 1});
  ui::DrawList dl;
  dl.begin(w, h);
  missing += client::draw_q3_cgame_frame(dl, figures, art, client::q3_ui_module(u), frame);
  ui::render(dl, target);
  gl::Picture pic;
  pic.width = target.width, pic.height = target.height, pic.rgba = std::move(target.rgba);
  return pic;
}

void run(gl::Lab& lab) {
  cl::content::SearchPath files;
  bool have_pack = false;
  for (const std::string& path : words_of(lab.arg("pack"))) {
    std::vector<uint8_t> bytes;
    std::string error;
    if (!read_whole(path, bytes) ||
        !cl::content::add_archive(files, path, std::move(bytes), error)) {
      lab.fail("se-q3-ui: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<the game's pak0.pk3,...>");
      return;
    }
    have_pack = true;
  }
  gl::LabTable table{
      "What each page of the hosted menus asked for",
      {"step", "key", "pictures", "no picture", "views", "things", "sounds heard", "lines run"},
      {}};
  if (!have_pack) {
    lab.note("No packs given (--pack): there is no menu module to host.");
    lab.table(std::move(table), gl::Det::deterministic);
    return;
  }
  std::vector<uint8_t> module_bytes;
  if (const std::string path = lab.arg("module"); !path.empty()) {
    if (!read_whole(path, module_bytes)) {
      lab.fail("se-q3-ui: the module " + path + " does not read", "next: pass a .qvm file");
      return;
    }
  } else {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> found = cl::content::find_file(files, "vm/ui.qvm", store);
    module_bytes.assign(found.begin(), found.end());
  }
  if (module_bytes.empty()) {
    lab.fail("se-q3-ui: the packs hold no menu module", "next: pass --module=<ui.qvm>");
    return;
  }
  cl::content::MaterialSet materials = cl::content::open_materials(files);
  client::Q3HudArt art;
  client::Q3HudFigures figures;
  art.files = &files;
  art.materials = &materials.book;

  ge::console::Cvars cvars(false);
  std::map<int32_t, std::string> binds = {{'w', "+forward"}, {ge::gen3::kKeyyMouse1, "+attack"}};
  client::Q3UiHost host;
  host.core.cvars = &cvars;
  host.core.read = cl::content::file_reader(files);
  host.core.list = [&files](std::string_view dir, std::string_view ext) {
    std::string folder(dir);
    while (!folder.empty() && (folder.back() == '/' || folder.back() == '\\')) folder.pop_back();
    if (ext == "/") return cl::content::folders_in(files, folder + "/");
    std::vector<std::string> names = cl::content::files_in(files, folder + "/", ext);
    for (std::string& name : names) name.erase(0, folder.size() + 1);
    return names;
  };
  host.core.date_seconds = 1733400000;
  host.width = 640, host.height = 480;
  host.bounds = [&figures, &art](std::string_view model, ge::shooter::Vec3f& lo,
                                 ge::shooter::Vec3f& hi) {
    return client::q3_figure_bounds(figures, art, model, lo, hi);
  };
  host.has = [&files](std::string_view name) {
    std::vector<uint8_t> scratch;
    return !cl::content::peek_file(files, name, scratch).empty();
  };
  host.binding = [&binds](int32_t key) {
    const auto it = binds.find(key);
    return it == binds.end() ? std::string() : it->second;
  };
  host.bind = [&binds](int32_t key, std::string_view command) {
    binds[key] = std::string(command);
  };
  client::Q3Ui u;
  std::string error;
  if (!client::q3_ui_load(u, module_bytes, std::move(host), error)) {
    lab.fail("se-q3-ui: the module does not load: " + error, "next: pass a ui.qvm");
    return;
  }
  client::Q3CgameFrame frame;
  int32_t now = 1000;
  if (!client::q3_ui_start(u, now, frame) ||
      !client::q3_ui_open(u, client::Q3UiMenu::main, frame)) {
    lab.fail("se-q3-ui: the module stopped while starting: " + u.fault,
             "next: read the call it names in q3_ui_host.cpp");
    return;
  }
  lab.metric("start.printed_lines",
             static_cast<double>(std::count(frame.printed.begin(), frame.printed.end(), '\n')),
             "count");
  std::vector<std::string> keys = {""};
  for (const std::string& k : words_of(lab.arg("keys"))) keys.push_back(k);
  std::vector<std::string> ran;
  int shot = 0;
  for (const std::string& key : keys) {
    frame.clear();
    if (key.starts_with("at:")) {  // the pointer put at x:y of the 640x480 screen
      const std::vector<std::string> xy = words_of(key.substr(3), ':');
      if (xy.size() != 2) {
        lab.fail("se-q3-ui: " + key + " is not at:<x>:<y>", "next: pass at:320:95");
        return;
      }
      client::q3_ui_mouse(u, -4000, -4000, frame);  // to the corner first, where it stops
      client::q3_ui_mouse(u, std::atoi(xy[0].c_str()), std::atoi(xy[1].c_str()), frame);
    } else if (!key.empty()) {
      const int32_t n = ge::gen3::key_number(key);
      if (n < 0) {
        lab.fail("se-q3-ui: no key is named " + key, "next: pass the game's key names");
        return;
      }
      client::q3_ui_key(u, n, true, frame);
      client::q3_ui_key(u, n, false, frame);
    }
    now += 500;
    if (!client::q3_ui_refresh(u, now, frame)) {
      lab.fail("se-q3-ui: the module stopped: " + u.fault,
               "next: read the call it names in q3_ui_host.cpp");
      return;
    }
    int missing = 0;
    art.seconds = 0.001 * now;
    const gl::Picture pic = draw(art, figures, u, frame, 640, 480, missing);
    size_t things = 0;
    for (const client::Q3CgameScene& s : frame.scenes) things += s.things.size();
    // The sounds it started, by name: what the window plays (hosted_menus.hpp's take_sounds).
    std::string heard;
    for (const client::Q3CgameSound& s : frame.sounds) {
      const client::Q3ScreenModule* module = client::q3_ui_module(u);
      const std::string_view name =
          module != nullptr
              ? client::q3screen::name_of(*module, client::Q3CgameName::sound, s.sound)
              : std::string_view();
      heard += (heard.empty() ? "" : " ") + std::string(name.empty() ? "?" : name);
    }
    const std::string id = "page-" + std::to_string(++shot);
    const std::string after = key.empty() ? "opened" : "after " + key;
    lab.shot({id,
              "THE HOSTED MENUS, " + (key.empty() ? std::string("OPENED") : key),
              "The menu module's own page " + after +
                  ", drawn with the packs' pictures and the figures it turns.",
              "The game's own menu: its banner, its items, the one under the cursor lit.",
              {{"keys", lab.arg("keys")}}},
             pic, gl::Det::measured);
    table.rows.push_back({id, key.empty() ? "(opened)" : key, std::to_string(frame.pictures.size()),
                          std::to_string(missing), std::to_string(frame.scenes.size()),
                          std::to_string(things), heard.empty() ? "-" : heard,
                          std::to_string(frame.console.size())});
    for (const std::string& line : frame.console) ran.push_back(line);
  }
  lab.table(std::move(table), gl::Det::measured);
  std::string list;
  for (const std::string& line : ran) list += (list.empty() ? "" : " | ") + line;
  lab.note("Console lines the menus ran: " + (list.empty() ? std::string("none") : list));
}

const gl::LabSpec kSpec{
    "se-q3-ui",
    gl::LabKind::picture,
    "game:shooters_edge",
    "A Quake III Arena menu module hosted (games/q3/client/q3_ui_host.hpp), keys handed in",
    "ui",
    "Does a menu module (a mod's, or the game's own) start, open its main menu, take keys and draw "
    "its own pages with the packs' pictures?",
    {{"pack", "", "the game's packs (comma-separated paths to .pk3 files)"},
     {"module", "", "a ui.qvm to host; the packs' own when empty"},
     {"keys", "DOWNARROW,DOWNARROW,ENTER",
      "keys pressed one by one, a page drawn after each; at:<x>:<y> puts the pointer there"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
