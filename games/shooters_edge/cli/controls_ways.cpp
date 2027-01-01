// The two rows run over the player's installs (controls_ways.hpp).
//
// ge:summary Runs the toolkit's controls rows with readers that load a demo's map from the install
// ge:keywords secli controls-find controls-cut demo-endings map-of-demo
// ge:skill agent-interface input
// ge:test tests/shooters_edge_demo_controls_test.cpp
#include "shooters_edge/cli/controls_ways.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include "cli/toolkit/call.hpp"
#include "cli/toolkit/outcome.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/demos/demo_controls.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::cli {
namespace {

namespace tk = ge::toolkit;

constexpr std::array<std::string_view, 2> kRows = {"controls cut", "controls find"};
// Packed recordings' endings: what is inside says which it is.
constexpr auto kPacked =
    std::to_array<std::string_view>({".mvdz", ".gz", ".xz", ".bz2", ".zst", ".zip"});

// The maps of a demo's levels off the installs `ctx` names, each game's opened once.
class Maps {
 public:
  explicit Maps(const gc::Ctx& ctx) : ctx_(ctx) {}
  std::unique_ptr<cl::LoadedMap> of(const cl::DemoState& s, std::string& folder) {
    if (s.module == nullptr) return nullptr;
    const std::string id(s.module->id);
    std::string error;
    auto [it, fresh] = installs_.try_emplace(id);
    if (fresh) {
      it->second = std::make_unique<Install>();
      it->second->there = game_files(ctx_, id, it->second->files, error);
    }
    Install& in = *it->second;
    if (!in.there) return nullptr;
    std::vector<std::string> say;
    const std::string dir = detail::spec::base_game(ctx_).dir(id);
    const std::string opened = ctx_.has("game")
                                   ? ctx_.flag("game")
                                   : cl::game_of(dir, *ge::classic::content::find_profile(id));
    const cl::SearchPath& files = cl::demo_folder(in.folder, dir, opened, s, in.files, say);
    folder = in.folder.path != nullptr ? in.folder.game : ctx_.flag("game");
    return cl::load_named_map(files, s.map, error);
  }

 private:
  struct Install {
    bool there = false;
    cl::SearchPath files;
    cl::DemoFolder folder;  // a mod's, where the demo's server ran one
  };
  const gc::Ctx& ctx_;
  std::map<std::string, std::unique_ptr<Install>> installs_;
};

int run(gc::Ctx& ctx) {
  const tk::Row* const row = tk::find_row(ctx.command);
  tk::Call call;
  call.program = ctx.spec.cli;
  call.words = ctx.words;
  if (!call.words.empty())
    if (const fs::path file = detail::spec::find_demo_file(ctx, call.words[0]); !file.empty())
      call.words[0] = file.string();
  for (const tk::Flag& f : row->flags)
    if (ctx.has(f.name)) call.flags.emplace_back(std::string(f.name), ctx.flag(f.name));
  Maps maps(ctx);
  const auto read = [&maps](const std::string& path, ge::input::ControlsDemo& demo,
                            const ge::input::ControlsMoment& moment, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!detail::spec::read_bytes(path, bytes)) {
      error = "there is no such file";
      return false;
    }
    return cl::read_demo_controls(
        std::move(bytes),
        [&maps](const cl::DemoState& s, std::string& folder) { return maps.of(s, folder); }, demo,
        moment, error);
  };
  std::vector<ge::input::ControlsDemoReader> readers;
  for (const std::string_view ending : controls_demo_endings()) readers.push_back({ending, read});
  call.controls_readers = readers;
  const tk::Outcome o = tk::run_row(*row, call);
  std::ostringstream out;
  const int code = tk::emit(std::string(ctx.spec.cli) + " " + ctx.command, o, ctx.json, out);
  ctx.out += out.str();
  return code;
}

}  // namespace

std::vector<std::string_view> controls_demo_endings() {
  std::vector<std::string_view> out;
  for (const profiles::GameProfile& g : profiles::kGameProfiles)
    for (const std::string_view e : g.demo_extensions)
      if (std::ranges::find(out, e) == out.end()) out.push_back(e);
  out.insert(out.end(), kPacked.begin(), kPacked.end());
  return out;
}

// The rows' words are literals, so their views end in a NUL and stand as the table's strings.
std::vector<gc::Command> controls_ways_commands() {
  std::vector<gc::Command> out;
  for (const std::string_view name : kRows)
    if (const tk::Row* const r = tk::find_row(name))
      out.push_back({r->name.data(), r->args.data(), r->summary.data(), r->example.data(),
                     "shooters_edge", run});
  return out;
}

}  // namespace shooters_edge::cli
