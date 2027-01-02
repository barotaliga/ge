// A mod's own Quake III Arena menus in the window (q3_hosted_menus.hpp): the module started at
// the window's size, the frame's input turned into the game's keys and pointer, its pages drawn.
//
// ge:summary A mod's own Quake III Arena menus in the window: input mapped, pages drawn
// ge:keywords q3 ui hosted-menus mod-menu window key-mapping pointer console-lines menu-sounds
// ge:skill ui quakec shooter
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#include "shooters_edge/games/q3/client/q3_hosted_menus.hpp"

#include <cctype>
#include <cmath>
#include <ctime>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "console/binds.hpp"
#include "gen3/keys.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_draw.hpp"
#include "shooters_edge/games/q3/client/q3_hud_figures.hpp"
#include "shooters_edge/games/q3/client/q3_menu_match.hpp"
#include "shooters_edge/games/q3/client/q3_ui_host.hpp"
#include "shooters_edge/games/q3/menu/q3_error_box.hpp"

namespace shooters_edge::client {

namespace {

namespace content = ge::classic::content;

struct Menus {
  const content::SearchPath* files = nullptr;
  ge::console::Console* console = nullptr;
  std::vector<uint8_t> module;
  content::MaterialSet materials;
  Q3HudArt art;
  Q3HudFigures figures;
  Q3Ui ui;
  Q3CgameFrame frame;
  int width = 0, height = 0;       // the size it was started at
  bool in_level = false;           // the page asked for last is the one over a level
  std::vector<std::string> told;   // by the match drawn last (q3_hosted_menus_match)
  int32_t client = 0;              // the player's number in it
  bool placed = false;             // its cursor is where it was last told to be: `told_x`, `told_y`
  int32_t told_x = 0, told_y = 0;  // on its 640 by 480 screen
  bool stretched = false;          // its pages fill a wide window, not a 4:3 screen in the middle
  int32_t clock_ms = 0;
  std::vector<std::string> sounds;  // started and not yet taken: names in the sound folder
};

// The menus started last, while they live (vminfo and vmprofile read their module).
std::weak_ptr<Menus> running;

void say(Menus& m, const std::string& line) { m.console->print(line); }

// What the module printed and the console lines it ran, handed to the player's console (the lines
// queued, so a line that changes the game runs after the module's call is over).
void hand_over(Menus& m) {
  if (const Q3ScreenModule* module = q3_ui_module(m.ui); module != nullptr) {
    for (const Q3CgameSound& s : m.frame.sounds) {
      std::string_view name = q3screen::name_of(*module, Q3CgameName::sound, s.sound);
      // Named from the game's folder: the menu's player reads under its sound folder.
      if (name.size() > 6 && ge::gen3::same_text(name.substr(0, 6), "sound/"))
        name.remove_prefix(6);
      if (!name.empty()) m.sounds.emplace_back(name);
    }
  }
  size_t from = 0;
  for (size_t end; (end = m.frame.printed.find('\n', from)) != std::string::npos; from = end + 1)
    if (end > from) m.console->print(m.frame.printed.substr(from, end - from));
  // A match it starts is played on the game's own server: the settings it wrote that a server
  // reads go with the map (q3_menu_match.hpp), with the window's choice of the pack's own rules.
  std::string text;
  bool servers = false;
  for (const std::string& line : m.frame.console) {
    // Servers looked for (its JOIN page opened): in our own browser, which finds and joins them.
    // The page itself lists none.
    if (line.starts_with("localservers") || line.starts_with("globalservers"))
      servers = true;
    else
      text.append(line).append("\n");
  }
  if (servers) m.console->append("menu_servers\n");
  if (!text.empty()) {
    std::vector<std::pair<std::string, std::string>> rules;
    for (const std::string& name : q3_ui_written(m.ui))
      if (const ge::console::Cvar* c = m.console->cvars().find(name);
          c != nullptr && q3_menu_rule_name(name))
        rules.emplace_back(name, c->value);
    if (const ge::console::Cvar* c = m.console->cvars().find("sv_packrules");
        c != nullptr && c->value != c->fallback)
      rules.emplace_back("sv_packrules", c->value);
    m.console->append(q3_menu_match_text(text, rules));
  }
  m.frame.clear();
}

// The player's bind of the game's key number `key` (its name as the console spells it).
std::string console_key(int32_t key) {
  std::string name = ge::gen3::key_name(key), spelled;
  if (ge::console::normalize_key(name, spelled)) return spelled;
  for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return name;
}

// The module loaded and started at `width` by `height`, then the page asked for opened.
bool begin(Menus& m, int width, int height) {
  Q3UiHost host;
  if (m.in_level && !m.told.empty()) host.told = &m.told, host.client = m.client;
  host.core.cvars = &m.console->cvars();
  host.core.read = content::file_reader(*m.files);
  host.core.folder = m.files->own.empty() ? m.files->folder : m.files->own;
  const content::SearchPath* files = m.files;
  host.core.list = [files](std::string_view dir, std::string_view ext) {
    std::string folder(dir);
    while (!folder.empty() && (folder.back() == '/' || folder.back() == '\\')) folder.pop_back();
    if (ext == "/") return content::folders_in(*files, folder + "/");
    std::vector<std::string> names = content::files_in(*files, folder + "/", ext);
    for (std::string& name : names) name.erase(0, folder.size() + 1);
    return names;
  };
  host.core.date_seconds = static_cast<int32_t>(std::time(nullptr));
  host.width = width, host.height = height;
  host.has = [files](std::string_view name) {
    std::vector<uint8_t> scratch;
    return !content::peek_file(*files, name, scratch).empty();
  };
  host.bounds = [&m](std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) {
    return q3_figure_bounds(m.figures, m.art, model, lo, hi);
  };
  ge::console::Console* con = m.console;
  host.binding = [con](int32_t key) {
    return con->binds().get(ge::console::BindMode::game, console_key(key));
  };
  host.bind = [con](int32_t key, std::string_view command) {
    if (command.empty())
      con->binds().remove(ge::console::BindMode::game, console_key(key));
    else
      con->binds().set(ge::console::BindMode::game, console_key(key), command);
  };
  m.ui = Q3Ui{};
  m.frame.clear();
  std::string error;
  if (!q3_ui_load(m.ui, m.module, std::move(host), error)) {
    say(m, "The mod's own menus do not load: " + error);
    return false;
  }
  if (!q3_ui_start(m.ui, m.clock_ms, m.frame) ||
      !q3_ui_open(m.ui, m.in_level ? Q3UiMenu::in_game : Q3UiMenu::main, m.frame)) {
    say(m, "The mod's own menus stopped: " + m.ui.fault);
    return false;
  }
  m.width = width, m.height = height;
  m.placed = false;
  hand_over(m);
  return true;
}

std::shared_ptr<void> start(const menu::HostedMenusStart& s) {
  if (s.files == nullptr || s.console == nullptr) return nullptr;
  auto m = std::make_shared<Menus>();
  if (!content::mod_file(*s.files, "vm/ui.qvm", "baseq3", m->module)) return nullptr;
  m->files = s.files;
  m->console = s.console;
  m->materials = content::open_materials(*s.files);
  m->art.files = s.files;
  m->art.materials = &m->materials.book;
  if (!begin(*m, 640, 480)) return nullptr;  // the reason told: our own pages show
  say(*m, "The mod's own menus are shown.");
  running = m;
  return m;
}

void open(void* menus, bool in_level) {
  Menus& m = *static_cast<Menus*>(menus);
  m.in_level = in_level;
  m.placed = false;
  if (!m.ui.fault.empty()) return;
  q3_ui_match(m.ui, in_level && !m.told.empty() ? &m.told : nullptr, m.client);
  q3_ui_open(m.ui, in_level ? Q3UiMenu::in_game : Q3UiMenu::main, m.frame);
  hand_over(m);
  // Why the last game was left, over the mod's main page until a key is pressed: our own box, as
  // not every mod's menus have one (OSP's have none).
  if (!in_level && !menu::q3_error_kept(*m.console).empty()) m.console->insert("menu_own error\n");
}

void press(Menus& m, int32_t key) {
  q3_ui_key(m.ui, key, true, m.frame);
  q3_ui_key(m.ui, key, false, m.frame);
}

// Its cursor put where the window's pointer is. It is told motion only, so the first time after its
// menu opens the cursor is first run into its screen's top left corner, where it stops.
void point_at(Menus& m, float x, float y) {
  if (m.width <= 0 || m.height <= 0) return;
  const auto width = static_cast<float>(m.width), height = static_cast<float>(m.height);
  const float unit = height / 480.0F, side = std::max(0.0F, 0.5F * (width - 640.0F * unit));
  const float across = m.stretched ? x * 640.0F / width : (x - side) / unit;
  const auto to_x = static_cast<int32_t>(std::lround(std::clamp(across, 0.0F, 640.0F)));
  const auto to_y = static_cast<int32_t>(std::lround(std::clamp(y / unit, 0.0F, 480.0F)));
  if (!m.placed) {
    q3_ui_mouse(m.ui, -4096, -4096, m.frame);
    m.told_x = m.told_y = 0;
    m.placed = true;
  }
  if (to_x != m.told_x || to_y != m.told_y)
    q3_ui_mouse(m.ui, to_x - m.told_x, to_y - m.told_y, m.frame);
  m.told_x = to_x, m.told_y = to_y;
}

// Whether the frame's pages were stretched over a wide window: the last picture drawn is the
// cursor, square on a 4:3 screen, so one wider than high was stretched with the rest.
void read_stretch(Menus& m) {
  if (m.frame.pictures.empty() || 3 * m.width <= 4 * m.height) return;
  const Q3CgamePicture& cursor = m.frame.pictures.back();
  const bool stretched = cursor.h > 0 && cursor.w > 1.02F * cursor.h;
  if (stretched != m.stretched) m.placed = false;
  m.stretched = stretched;
}

bool update(void* menus, const ge::ui::MenuInput& in, double dt) {
  Menus& m = *static_cast<Menus*>(menus);
  m.clock_ms += static_cast<int32_t>(std::lround(dt * 1000));
  if (!m.ui.fault.empty()) return false;
  namespace k = ge::classic;
  if (in.pointer_moved || in.click) point_at(m, in.pointer_x, in.pointer_y);
  if (in.up) press(m, ge::gen3::kKeyyUp);
  if (in.down) press(m, ge::gen3::kKeyyDown);
  if (in.left) press(m, ge::gen3::kKeyyLeft);
  if (in.right) press(m, ge::gen3::kKeyyRight);
  for (int n = in.erase; n > 0; n--) press(m, ge::gen3::kKeyyBackspace);
  if (in.del) press(m, ge::gen3::key_number("DEL"));
  for (const char c : in.typed)
    if (static_cast<unsigned char>(c) >= 32 && static_cast<unsigned char>(c) < 127)
      q3_ui_char(m.ui, c, m.frame);
  if (in.click) press(m, ge::gen3::kKeyyMouse1);
  if (in.accept) press(m, ge::gen3::kKeyyEnter);
  if (in.back) press(m, ge::gen3::kKeyyEscape);
  hand_over(m);
  return m.ui.fault.empty() && (m.ui.catcher & 2) != 0;
}

void draw(void* menus, ge::ui::DrawList& list, int width, int height, double t) {
  Menus& m = *static_cast<Menus*>(menus);
  if (!m.ui.fault.empty() || width <= 0 || height <= 0) return;
  // Started again at the window's own size, so its pages are laid out for it (its own margins on
  // a wide window); the page asked for opened again.
  if ((width != m.width || height != m.height) && !begin(m, width, height)) return;
  (void)t;
  m.frame.clear();
  if (!q3_ui_refresh(m.ui, m.clock_ms, m.frame)) {
    say(m, "The mod's own menus stopped: " + m.ui.fault);
    return;
  }
  read_stretch(m);
  m.art.seconds = 0.001 * m.clock_ms;  // the menus' pictures move on their own clock
  draw_q3_cgame_frame(list, m.figures, m.art, q3_ui_module(m.ui), m.frame);
  hand_over(m);
}

void take_sounds(void* menus, std::vector<std::string>& names) {
  Menus& m = *static_cast<Menus*>(menus);
  names = std::move(m.sounds);
  m.sounds.clear();
}

}  // namespace

void q3_hosted_menus_match(const net::Q3GameState& game) {
  const std::shared_ptr<Menus> m = running.lock();
  if (m == nullptr) return;
  if (m->told != game.strings) m->told = game.strings;
  m->client = game.client;
}

server::Q3ModuleCore* q3_hosted_menus_core() {
  const std::shared_ptr<Menus> m = running.lock();
  if (m == nullptr || !m->ui.fault.empty()) return nullptr;
  return q3_ui_module(m->ui);
}

const menu::HostedMenus& q3_hosted_menus() {
  static const menu::HostedMenus hooks{start, open, update, draw, take_sounds};
  return hooks;
}

}  // namespace shooters_edge::client
