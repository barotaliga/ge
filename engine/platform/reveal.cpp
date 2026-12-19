// A file shown in the system's file manager, the steps run as processes (reveal.hpp).
//
// ge:summary The reveal steps run by SDL's processes, and the console's `reveal`
// ge:keywords reveal sdl-process add_reveal_command
// ge:skill platform
#include "platform/reveal.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "capture/reveal.hpp"
#include "console/cfg.hpp"

namespace ge::platform {

namespace {

// Starts one step; for a judged one waits for its answer (dbus-send gives up after 2 s).
bool run_step(const capture::RevealStep& step, std::string* why) {
  std::vector<const char*> args;
  args.reserve(step.argv.size() + 1);
  for (const std::string& a : step.argv) args.push_back(a.c_str());
  args.push_back(nullptr);
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                         reinterpret_cast<void*>(const_cast<char**>(args.data())));
  if (!step.line.empty())
    SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_CMDLINE_STRING, step.line.c_str());
  if (step.judged) {
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
  } else {
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
  }
  SDL_Process* process = SDL_CreateProcessWithProperties(props);
  SDL_DestroyProperties(props);
  if (process == nullptr) {
    if (why) *why = step.argv[0] + " did not start (" + SDL_GetError() + ")";
    return false;
  }
  bool ok = true;
  if (step.judged) {
    int code = 0;
    SDL_WaitProcess(process, true, &code);
    ok = code == 0;
    if (!ok && why) *why = step.argv[0] + " answered " + std::to_string(code);
  }
  SDL_DestroyProcess(process);
  return ok;
}

}  // namespace

bool reveal(std::string_view path, bool folder, std::string* why) {
  const std::vector<capture::RevealStep> steps =
      capture::reveal_steps(capture::this_desktop(), path, folder);
  std::string last = "no path was given";
  for (const capture::RevealStep& s : steps)
    if (run_step(s, &last)) return true;
  if (why) *why = last;
  return false;
}

bool open_file(std::string_view path, std::string* why) {
  const std::vector<capture::RevealStep> steps = capture::open_steps(capture::this_desktop(), path);
  std::string last = "no path was given";
  for (const capture::RevealStep& s : steps)
    if (run_step(s, &last)) return true;
  if (why) *why = last;
  return false;
}

std::vector<std::filesystem::path> console_config_files(const console::Console& console,
                                                        std::string_view name) {
  const std::filesystem::path dir =
      console.search_path().empty() ? std::filesystem::path(".") : console.search_path()[0];
  if (name.empty() && !console.config_file().empty()) return {console.config_file()};
  return {dir / console::cfg_file_name(name.empty() ? console::kConfigFile : name)};
}

void add_config_open_commands(console::Console& console, ConfigFiles where) {
  if (!where)
    where = [&console](std::string_view name) { return console_config_files(console, name); };
  const auto run = [where](console::Console& c, const console::Args& a, bool folder) {
    if (a.source == console::Source::server) return;  // never a line a server sent
    const std::string name = a.size() > 1 ? a[1] : std::string();
    const std::vector<std::filesystem::path> places = where(name);
    std::error_code ec;
    std::filesystem::path found;
    for (const std::filesystem::path& p : places)
      if (found.empty() && std::filesystem::is_regular_file(p, ec))
        found = std::filesystem::absolute(p, ec);
    if (found.empty()) {
      const std::string at = places.empty() ? std::string("its folder")
                                            : std::filesystem::absolute(places[0], ec).string();
      if (!folder || places.empty() ||
          !std::filesystem::is_directory(std::filesystem::absolute(places[0], ec).parent_path(),
                                         ec)) {
        c.print("There is no config at " + at + " yet: cfg_save" +
                (name.empty() ? std::string() : " " + name) + " writes it.");
        return;
      }
      // No file yet, but its folder is there: open the folder.
      const std::filesystem::path dir = std::filesystem::absolute(places[0], ec).parent_path();
      std::string why;
      if (!reveal(dir.string(), true, &why))
        c.print("The file manager could not be opened on " + dir.string() + ": " + why + ".");
      else
        c.print("Opened " + dir.string() + " (no config written there yet).");
      return;
    }
    std::string why;
    const bool ok = folder ? reveal(found.string(), false, &why) : open_file(found.string(), &why);
    if (!ok) {
      c.print("Couldn't open " + found.string() + ": " + why + ".");
      return;
    }
    c.print((folder ? "Showing " : "Opened ") + found.string() + ".");
  };
  console.add_command(
      "cfg_open",
      "cfg_open [<name>]: Opens your config in the program your computer opens .cfg files with, "
      "or the config you saved as <name>.",
      [run](console::Console& c, const console::Args& a) { run(c, a, false); });
  console.add_command(
      "cfg_open_dir",
      "cfg_open_dir [<name>]: Shows your config, or the one you saved as <name>, in its folder.",
      [run](console::Console& c, const console::Args& a) { run(c, a, true); });
  console.set_command_related("cfg_open", "cfg_open_dir cfg_save cfg_load");
  console.set_command_related("cfg_open_dir", "cfg_open cfg_save reveal");
}

void add_reveal_command(console::Console& console) {
  console.add_command(
      "reveal",
      "reveal <path>: Shows the file selected in its folder in your file manager; a folder's path "
      "opens the folder.",
      [](console::Console& c, const console::Args& a) {
        if (a.source == console::Source::server) return;  // never a line a server sent
        if (a.size() < 2) {
          c.print("Say which file to show: reveal <path>.");
          return;
        }
        std::error_code ec;
        const std::filesystem::path p = std::filesystem::absolute(a[1], ec);
        if (ec || !std::filesystem::exists(p, ec)) {
          c.print("There is no file at " + a[1] + " to show.");
          return;
        }
        const bool folder = std::filesystem::is_directory(p, ec);
        std::string why;
        if (!reveal(p.string(), folder, &why))
          c.print("The file manager could not be opened on " + p.string() + ": " + why + ".");
      });
  console.set_command_related("reveal", "scr_folder");
}

}  // namespace ge::platform
