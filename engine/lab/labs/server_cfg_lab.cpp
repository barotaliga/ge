// LAB `server-cfg`: a server's settings in layers (engine/server/config.hpp) on one fixture: a
// base game, two mods over it (each with its own server.cfg), a profile in the base and the lower
// mod, the command line and a line typed at the server's console. It answers which layer each
// value comes from, the file and line that set it and what it overrode (the server's `--explain`),
// and draws every cvar across the layers: each cell the value a layer set, the winner marked. The
// network's cvars ride along with their meta-cvar, `sv_modern`, switched on by a mod over a base
// that set `sv_fps` itself: the switch fills only what no layer set (console/cvar.hpp §
// META-CVARS). Each port's own file comes after the profile (`servers/<port>.cfg`, the base's then
// each mod's), and a second picture sets two servers of one process (`--ports=27500,27501`) side
// by side: what each port's file changed over the folder they share.
//
// ge:summary Lab: server.cfg in layers: base, mods, a profile, the command line, the console
// ge:keywords lab server-cfg layers base mod profile command-line explain override picture
// ge:keywords meta-cvar sv_modern implied explicit port-cfg servers-folder ports many-servers
// ge:skill net labs
// ge:test tests/server_cfg_test.cpp
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "lab/lab.hpp"
#include "net/net_cvars.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/sample.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gs = ge::server;
namespace gu = ge::ui;

using Files = std::map<std::string, std::string>;

// The fixture: what an owner might keep beside the binary.
const Files kFiles = {
    {"base/server.cfg",
     "// the base game's\n"
     "sv_hostname \"Edge Base\"\n"
     "sv_maxclients 16\n"
     "sv_description \"the base game\"\n"
     "sv_motd \"welcome\"\n"
     "sv_admin \"owner on the forum\"\n"
     "sv_fps 77\n"},
    {"base/duel.cfg", "sv_maxclients 4\n"},
    {"arena/server.cfg", "sv_hostname \"Arena Night\"\nsv_map dm3\nsv_modern 1\n"},
    {"arena/duel.cfg", "sv_maxclients 2\nsv_description \"one on one\"\n"},
    {"ctf/server.cfg", "sv_maxclients 16\nsv_maprotation \"ctf1 ctf2\"\nsv_map ctf1\n"},
    // Two servers from one folder: each port's own changes over the shared files.
    {"base/servers/27500.cfg", "sv_hostname \"Edge Duel #1\"\nsv_motd \"duels on 27500\"\n"},
    {"arena/servers/27500.cfg", "sv_map aerowalk\n"},
    {"base/servers/27501.cfg", "sv_hostname \"Edge FFA #2\"\nsv_maxclients 12\n"},
    {"ctf/servers/27501.cfg", "sv_maprotation \"ctf2 ctf3\"\n"},
};

// The fixture served to a console.
void serve_files(ge::console::Console& con) {
  con.set_files(
      [](std::string_view name, std::string& out) {
        const auto it = kFiles.find(std::string(name));
        if (it == kFiles.end()) return false;
        out = it->second;
        return true;
      },
      [](std::string_view, std::string_view) { return false; });
}

// A column of the picture: a layer and, for a file layer, the file's directory.
struct Column {
  std::string head;
  gs::Layer layer;
  std::string dir;    // "" any
  bool meta = false;  // the values a meta-cvar's level set
};

bool in_column(const Column& col, const gs::ValueSource& v) {
  if (v.layer != col.layer) return false;
  return col.dir.empty() || v.file.compare(0, col.dir.size() + 1, col.dir + "/") == 0;
}

gl::Picture layers_picture(const ge::console::Console& con, const gs::ServerCfg& cfg,
                           const std::vector<Column>& cols, const std::vector<std::string>& names) {
  const int cell_w = 200, name_w = 210, row_h = 46, top = 132;
  const int kW = 48 + name_w + cell_w * static_cast<int>(cols.size());
  const int kH = top + row_h * static_cast<int>(names.size()) + 60;
  gu::Image img = gu::make_image(kW, kH, {0.07f, 0.09f, 0.13f, 1});
  gu::DrawList dl;
  dl.begin(kW, kH);
  const gu::Font& bold = gu::ui_font(gu::Weight::semibold);
  const gu::Font& body = gu::ui_font(gu::Weight::medium);
  const gu::Color ink{0.93f, 0.95f, 0.98f, 1}, dim{0.50f, 0.57f, 0.67f, 1};
  const gu::Color win{0.36f, 0.70f, 1.0f, 1}, lost{0.62f, 0.66f, 0.74f, 1};
  dl.text(bold, 30, 24, 46, "SERVER.CFG IN LAYERS", ink);
  dl.text(body, 18, 24, 74, "left to right, each layer over the one before: the blue value wins",
          dim);
  const float x0 = 24 + static_cast<float>(name_w);
  for (size_t c = 0; c < cols.size(); c++)
    dl.text(bold, 16, x0 + static_cast<float>(c) * cell_w + 8, top - 18, cols[c].head, dim);
  for (size_t r = 0; r < names.size(); r++) {
    const float y = static_cast<float>(top) + static_cast<float>(r) * row_h;
    if (r % 2 == 0)
      dl.rect({16, y, static_cast<float>(kW - 32), static_cast<float>(row_h)},
              {0.11f, 0.14f, 0.19f, 1}, 6);
    dl.text(bold, 18, 28, y + 29, names[r], ink);
    const auto it = cfg.history.find(names[r]);
    const ge::console::Cvar* v = con.cvars().find(names[r]);
    for (size_t c = 0; c < cols.size(); c++) {
      const float x = x0 + static_cast<float>(c) * cell_w + 8;
      std::string value;
      bool set_here = false, winner = false;
      const bool implied = v != nullptr && !v->implied_by.empty();
      if (cols[c].meta) {
        if (implied) {
          value = v->has_latched ? v->latched : v->value;
          set_here = winner = true;
        }
      } else if (cols[c].layer == gs::Layer::fallback) {
        value = v ? v->fallback : "";
        set_here = true;
        winner = it == cfg.history.end() && !implied;
      } else if (it != cfg.history.end()) {
        for (size_t k = 0; k < it->second.size(); k++) {
          if (!in_column(cols[c], it->second[k])) continue;
          value = it->second[k].value;
          set_here = true;
          winner = k + 1 == it->second.size() && !implied;
        }
      }
      if (!set_here) {
        dl.text(body, 17, x, y + 29, "-", dim);
        continue;
      }
      if (winner)
        dl.rect({x - 6, y + 6, static_cast<float>(cell_w - 8), static_cast<float>(row_h - 12)},
                {0.13f, 0.27f, 0.45f, 1}, 6);
      std::string shown = "\"" + value + "\"";
      if (shown.size() > 18) shown = shown.substr(0, 16) + "..";
      dl.text(body, 17, x, y + 29, shown, winner ? win : lost);
    }
  }
  gu::render(dl, img);
  gl::Picture pic;
  pic.width = img.width;
  pic.height = img.height;
  pic.rgba = std::move(img.rgba);
  return pic;
}

// One server of a `--ports` host: the folder's layers with `--port=<port>` added, as host_main
// starts each one.
struct PortServer {
  ge::console::Console con{true};
  ge::net::ReplicateConfig replicate;
  ge::net::NetCvars net{&replicate};
  gs::ServerConfig config;
  gs::ServerCfg cfg;
};

// TWO SERVERS FROM ONE FOLDER: the same flags and files, one process, ports 27500 and 27501; each
// value each server runs with and the file it came from, the ones a port's own file set marked.
void ports_shot(gl::Lab& lab) {
  const std::vector<int> ports = {27500, 27501};
  std::vector<std::unique_ptr<PortServer>> servers;
  for (const int port : ports) {
    auto ps = std::make_unique<PortServer>();
    ps->replicate.tick_hz = 72;
    ge::net::add_net_cvars(ps->con.cvars(), ps->net);
    serve_files(ps->con);
    std::string error;
    if (!gs::server_configure(ps->con,
                              {"--mod=" + lab.arg("mods"), "--port=" + std::to_string(port)},
                              ps->config, ps->cfg, gs::sample_game(), error)) {
      lab.fail(error, "Check servers/<port>.cfg in the fixture; skill: net.");
      return;
    }
    servers.push_back(std::move(ps));
  }
  // The rows: every server value some server's files set.
  std::vector<std::string> names;
  for (const auto& ps : servers)
    for (const auto& [name, h] : ps->cfg.history)
      if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
  std::sort(names.begin(), names.end());
  gl::LabTable table{"two servers of one process (--ports=27500,27501): each value and its source",
                     {"cvar", "27500", "set at", "27501", "set at"},
                     {}};
  int own = 0;
  const int cell_w = 330, name_w = 200, row_h = 46, top = 132;
  const int kW = 48 + name_w + cell_w * static_cast<int>(ports.size());
  const int kH = top + row_h * static_cast<int>(names.size()) + 40;
  gu::Image img = gu::make_image(kW, kH, {0.07f, 0.09f, 0.13f, 1});
  gu::DrawList dl;
  dl.begin(kW, kH);
  const gu::Font& bold = gu::ui_font(gu::Weight::semibold);
  const gu::Font& body = gu::ui_font(gu::Weight::medium);
  const gu::Color ink{0.93f, 0.95f, 0.98f, 1}, dim{0.50f, 0.57f, 0.67f, 1};
  const gu::Color mine{1.0f, 0.74f, 0.32f, 1}, shared{0.62f, 0.66f, 0.74f, 1};
  dl.text(bold, 30, 24, 46, "ONE PROCESS, TWO SERVERS", ink);
  dl.text(body, 18, 24, 74,
          "--ports=27500,27501 over one folder: orange is what the port's own servers/<port>.cfg "
          "set",
          dim);
  const float x0 = 24 + static_cast<float>(name_w);
  for (size_t c = 0; c < ports.size(); c++)
    dl.text(bold, 18, x0 + static_cast<float>(c) * cell_w + 8, top - 18,
            "PORT " + std::to_string(ports[c]), dim);
  for (size_t r = 0; r < names.size(); r++) {
    const float y = static_cast<float>(top) + static_cast<float>(r) * row_h;
    if (r % 2 == 0)
      dl.rect({16, y, static_cast<float>(kW - 32), static_cast<float>(row_h)},
              {0.11f, 0.14f, 0.19f, 1}, 6);
    dl.text(bold, 18, 28, y + 29, names[r], ink);
    std::vector<std::string> row{names[r]};
    for (size_t c = 0; c < servers.size(); c++) {
      const ge::console::Cvar* v = servers[c]->con.cvars().find(names[r]);
      const auto it = servers[c]->cfg.history.find(names[r]);
      const std::string value = v ? (v->has_latched ? v->latched : v->value) : "";
      const std::string where =
          it == servers[c]->cfg.history.end() ? "fallback" : gs::where_text(it->second.back());
      const bool by_port =
          it != servers[c]->cfg.history.end() && it->second.back().layer == gs::Layer::port;
      own += by_port ? 1 : 0;
      row.push_back("\"" + value + "\"");
      row.push_back(where);
      const float x = x0 + static_cast<float>(c) * cell_w + 8;
      if (by_port)
        dl.rect({x - 6, y + 6, static_cast<float>(cell_w - 8), static_cast<float>(row_h - 12)},
                {0.36f, 0.24f, 0.08f, 1}, 6);
      std::string shown = "\"" + value + "\"";
      if (shown.size() > 16) shown = shown.substr(0, 14) + "..";
      dl.text(body, 17, x, y + 21, shown, by_port ? mine : shared);
      dl.text(body, 12, x, y + 38, where, dim);
    }
    table.rows.push_back(std::move(row));
  }
  gu::render(dl, img);
  gl::Picture pic;
  pic.width = img.width;
  pic.height = img.height;
  pic.rgba = std::move(img.rgba);
  lab.table(std::move(table));
  lab.metric("set_by_a_ports_own_file", own, "values");
  if (servers[0]->config.hostname == servers[1]->config.hostname)
    lab.fail("the two ports run under one name: servers/<port>.cfg was not read",
             "Read load_server_cfg's port layer in engine/server/config.cpp; skill: net.");
  lab.shot({"ports",
            "ONE PROCESS, TWO SERVERS",
            "Two servers a `--ports=27500,27501` host starts from one folder and one command line "
            "(the mods arena and ctf): each value each runs with and the file that set it. Orange: "
            "what the port's own servers/<port>.cfg set over the shared server.cfg files.",
            "each port changes only what its own file sets (name, message, slots, map, rotation) "
            "and shares the rest; a mod's servers/<port>.cfg is read after the base game's.",
            {{"ports", "27500,27501"}, {"mods", lab.arg("mods")}}},
           pic);
}

void run(gl::Lab& lab) {
  ge::console::Console con(true);
  // The network's cvars and their meta-cvar, sv_modern, as a game's server registers them.
  ge::net::ReplicateConfig replicate;
  replicate.tick_hz = 72;
  ge::net::NetCvars net{&replicate};
  ge::net::add_net_cvars(con.cvars(), net);
  serve_files(con);
  gs::ServerConfig config;
  gs::ServerCfg cfg;
  std::string error;
  std::vector<std::string> args = {"--mod=" + lab.arg("mods"), "--name=" + lab.arg("name"),
                                   "--port=" + lab.arg("port")};
  if (!lab.arg("profile").empty()) args.push_back("--cfg=" + lab.arg("profile"));
  if (!gs::server_configure(con, args, config, cfg, gs::sample_game(), error)) {
    lab.fail(error, "Check the flags against the fixture's files; skill: net.");
    return;
  }
  // The owner changes the message at the server's console once it runs.
  con.execute("sv_motd \"tonight: duels\"");

  gl::LabTable read{"the files read, in order", {"#", "file", "layer"}, {}};
  for (size_t i = 0; i < cfg.read.size(); i++) {
    const std::string& f = cfg.read[i];
    const std::string dir = f.substr(0, f.find('/'));
    const bool server_cfg = f.size() > 10 && f.compare(f.size() - 10, 10, "server.cfg") == 0;
    const bool port_cfg = f.find("/servers/") != std::string::npos;
    read.rows.push_back({std::to_string(i + 1), f,
                         port_cfg      ? "port"
                         : !server_cfg ? "profile"
                                       : (dir == cfg.base ? "base" : "mod")});
  }
  lab.table(std::move(read));

  gl::LabTable ex{"--explain: each server value, where it was set, what it overrode",
                  {"cvar", "value", "set at", "layer", "overrode"},
                  {}};
  std::vector<std::string> names;
  int from_mods = 0, from_profile = 0, from_port = 0, overridden = 0, implied = 0;
  for (const ge::console::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & ge::console::kServer) == 0) continue;
    const auto it = cfg.history.find(v->name);
    if (!v->implied_by.empty()) {
      // A meta-cvar's level set it: named with the level, over what the layers under it say.
      names.push_back(v->name);
      implied++;
      const ge::console::Cvar* m = con.cvars().find(v->implied_by);
      ex.rows.push_back({v->name, "\"" + (v->has_latched ? v->latched : v->value) + "\"",
                         v->implied_by + " " + (m ? m->value : ""), "meta-cvar",
                         "\"" + v->below + "\" under it"});
      continue;
    }
    if (it == cfg.history.end()) continue;
    names.push_back(v->name);
    const std::vector<gs::ValueSource>& h = it->second;
    const gs::ValueSource& last = h.back();
    std::string over = "-";
    for (size_t k = h.size() - 1; k-- > 0;) {
      if (gs::where_text(h[k]) == gs::where_text(last)) continue;
      over = gs::where_text(h[k]) + " \"" + h[k].value + "\"";
      overridden++;
      break;
    }
    from_mods += last.layer == gs::Layer::mod ? 1 : 0;
    from_profile += last.layer == gs::Layer::profile ? 1 : 0;
    from_port += last.layer == gs::Layer::port ? 1 : 0;
    ex.rows.push_back(
        {v->name, "\"" + v->value + "\"", gs::where_text(last), gs::layer_name(last.layer), over});
  }
  lab.table(std::move(ex));
  lab.metric("files_read", static_cast<double>(cfg.read.size()), "files");
  lab.metric("values_set", static_cast<double>(names.size()), "cvars");
  lab.metric("won_by_a_mod", from_mods, "cvars");
  lab.metric("won_by_the_profile", from_profile, "cvars");
  lab.metric("won_by_the_port", from_port, "cvars");
  lab.metric("overrode_another", overridden, "cvars");
  lab.metric("set_by_a_meta_cvar", implied, "cvars");
  // The cfg's own tick beat the switch's: explicit over implied, whatever the order.
  const ge::console::Cvar* fps = con.cvars().find("sv_fps");
  if (fps == nullptr || !fps->implied_by.empty() ||
      (fps->has_latched ? fps->latched : fps->value) != "77")
    lab.fail("sv_modern 1 overrode the base's sv_fps 77",
             "Read Cvars::apply_meta in engine/console/cvar.cpp; skill: console.");
  const std::string modern = gs::explain(con, cfg, "sv_maxupdaterate");
  lab.note("--explain=sv_maxupdaterate: " + modern.substr(0, modern.find('\n')));
  const std::string hostname = gs::explain(con, cfg, "sv_hostname");
  lab.note("--explain=sv_hostname: " + hostname.substr(0, hostname.find('\n')));

  std::vector<Column> cols = {{"FALLBACK", gs::Layer::fallback, ""},
                              {"META-CVARS", gs::Layer::fallback, "", true},
                              {cfg.base + "/", gs::Layer::base, ""}};
  for (const std::string& m : cfg.mods) cols.push_back({m + "/", gs::Layer::mod, m});
  if (!cfg.profile.empty()) cols.push_back({cfg.profile + ".cfg", gs::Layer::profile, ""});
  cols.push_back({"servers/" + lab.arg("port") + ".cfg", gs::Layer::port, ""});
  cols.push_back({"COMMAND LINE", gs::Layer::command_line, ""});
  cols.push_back({"CONSOLE", gs::Layer::run_time, ""});
  lab.shot(
      {"layers",
       "SERVER.CFG IN LAYERS",
       "Every server cvar the fixture sets, across the layers: the fallback, what a "
       "meta-cvar's level set (sv_modern 1, switched on in arena's server.cfg), the base "
       "game's server.cfg, each mod's (lowest first), the profile's winning copy, the port's "
       "own files (servers/<port>.cfg, the base's then each mod's), the command line and the "
       "server's console. A cell is the value that layer set; the blue one wins.",
       "a mod changes only what it sets; the higher mod over the lower; the profile over "
       "both; the port's file over them; the command line over every file; the console last; "
       "sv_modern fills only what no layer set, so the base's sv_fps 77 stands and its update "
       "rate and rewind come from the switch.",
       {{"mods", lab.arg("mods")}, {"profile", lab.arg("profile")}, {"port", lab.arg("port")}}},
      layers_picture(con, cfg, cols, names));
  ports_shot(lab);
}

const gl::LabSpec kSpec{
    "server-cfg",
    gl::LabKind::sim,
    "engine",
    "engine/server/config (server.cfg in layers, --explain)",
    "net",
    "Does a mod's server.cfg override only what it sets over the base's, a profile and the command "
    "line over both, and does every value name the file and line that set it?",
    {
        {"mods", "arena,ctf", "the mods over the base, lowest first (the fixture has arena, ctf)"},
        {"profile", "duel", "a profile (duel is in base and arena); empty: none"},
        {"name", "Friday", "--name on the command line"},
        {"port", "27500",
         "--port: whose servers/<port>.cfg is read (the fixture has 27500, 27501)"},
    },
    "--mods=arena,ctf",
    run,
};
GE_LAB(kSpec);

}  // namespace
