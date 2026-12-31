// The adapter's choice per game and the console's commands on it (game_adapter.hpp).
//
// ge:summary Picks a game row's adapter, says which forms run, adds mods, maps, demos, game cfgs
// ge:keywords game-adapter adapter_of runs_form add_adapter_commands mods maps demos console
// ge:keywords read_configs_from exec config-file com_maplist path dir fdir whereis
// ge:skill shooter console
// ge:test tests/shooters_edge_game_adapter_test.cpp
#include "shooters_edge/client/module/game_adapter.hpp"

#include <cstdlib>

#include "shooters_edge/client/module/client_module.hpp"
#include "vfs/search.hpp"
#include "vfs/search_commands.hpp"

namespace shooters_edge::client {

const GameAdapter& adapter_of(const profiles::GameProfile& game) { return adapter_of(game.id); }

const GameAdapter& adapter_of(std::string_view game_id) {
  for (const ClientModule* m : client_modules())
    if (m->adapter != nullptr && game_id == m->adapter().game->id) return m->adapter();
  return home_adapter();
}

const GameAdapter& home_adapter() {
  for (const ClientModule* m : client_modules())
    if (m->adapter != nullptr) return m->adapter();
  std::abort();  // every game module has an adapter: a build with none has no game
}

bool runs_form(profiles::ProgramForm form) { return form == profiles::ProgramForm::qc; }

void add_adapter_commands(ge::console::Console& con, const GameAdapter& adapter,
                          const SearchPath& files, const std::string& basedir) {
  using Args = ge::console::Args;
  using Con = ge::console::Console;
  con.add_command("mods", "mods: Lists the mod folders beside the base game.",
                  // A callback held in a std::function: what it throws (a string out of memory)
                  // reaches its caller, as any call's does.
                  // NOLINTNEXTLINE(bugprone-exception-escape)
                  [&adapter, basedir](Con& c, const Args&) {
                    const std::vector<ModFolder> mods = adapter.list_mods(adapter, basedir);
                    if (mods.empty()) c.print("mods: no mod folders in " + basedir);
                    for (const ModFolder& m : mods) {
                      std::string line = m.folder;
                      line += ": " + std::to_string(m.archives) +
                              (m.archives == 1 ? " archive" : " archives");
                      for (const std::string& p : m.programs) line += ", " + p;
                      c.print(line);
                    }
                  });
  con.set_command_related("mods", "gamedir");
  con.add_command("maps", "maps: Lists the maps in the game's files, with their titles.",
                  [&adapter, &files](Con& c, const Args&) {
                    for (const std::string& name : adapter.list_maps(adapter, files)) {
                      MapInfo info;
                      std::string line = name, why;
                      if (!adapter.map_info(adapter, files, name, info, why))
                        line += ": " + why;
                      else if (!info.title.empty())
                        line += ": " + info.title;
                      c.print(line);
                    }
                  });
  con.set_command_related("maps", "mapgroup");
  ge::vfs::add_search_commands(con, files.vfs);  // path, dir, fdir, whereis
  // $com_maplist: every map the files hold, by name, a space between.
  con.add_macro(
      "com_maplist",
      [&adapter, &files] {
        std::string all;
        for (const std::string& name : adapter.list_maps(adapter, files))
          all += (all.empty() ? "" : " ") + name;
        return all;
      },
      ge::console::MacroKind::plain, "Every map the game's files hold, by name, a space between.");
  con.add_command("demos", "demos: Lists the recordings in the game's files, for playdemo.",
                  [&adapter, &files](Con& c, const Args&) {
                    const std::vector<std::string> demos = adapter.list_demos(adapter, files);
                    if (demos.empty()) c.print("demos: none in the game's files");
                    for (const std::string& d : demos) c.print(d);
                  });
  con.set_command_related("demos", "playdemo timedemo");
  // A demo's name completes after the words that play one: relative to the game's own folder of
  // recordings where it has one (Quake II's `demos/`), as `find_demo` takes it.
  const Con::ArgValues demo_names = [&adapter, &files] {
    std::vector<std::string> out = adapter.list_demos(adapter, files);
    const std::string_view folder = adapter.game->demo_folder;
    for (std::string& d : out)
      if (!folder.empty() && d.starts_with(folder)) d.erase(0, folder.size());
    return out;
  };
  for (const char* word : {"playdemo", "timedemo"}) con.set_arg_values(word, demo_names);
}

void read_configs_from(ge::console::Console& con, const GameAdapter& adapter,
                       const SearchPath& files) {
  con.set_fallback_reader([&adapter, &files](std::string_view name, std::string& text) {
    return adapter.find_config(adapter, files, name, text);
  });
  // Where that file lies, for `cfg_trace`: the folder's, or the pack's with the name in it.
  con.set_file_paths([&files](std::string_view name) {
    const ge::vfs::FileRef* f = ge::vfs::find(files.vfs, name);
    if (f == nullptr) return std::string();
    const ge::vfs::Source& from = files.vfs.sources[f->source];
    return from.path + (from.kind == ge::vfs::SourceKind::directory ? "/" : ": ") +
           std::string(name);
  });
}

}  // namespace shooters_edge::client
