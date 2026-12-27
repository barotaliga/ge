// A recording handed on from the recordings page: a copy of its file, byte for byte, under a name
// that says what match it is, in a folder beside the player's own recordings so that it is not
// found as a second one.
//
// ge:summary A recording copied out under a telling name, beside the player's own, and shown
// ge:keywords recordings-page share-a-demo copy shared-folder demo-name whole-ending
// ge:skill ui replay
// ge:test tests/replay_recordings_page_side_test.cpp
#include <chrono>
#include <filesystem>

#include "replay/demo_name.hpp"
#include "replay/recordings_page_state.hpp"
#include "vfs/browse.hpp"

namespace ge::replay {

namespace fs = std::filesystem;

std::string whole_ending(std::string_view name) {
  size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || dot == 0) return {};
  if (vfs::wrapper_extension(name.substr(dot))) {
    const size_t inner = name.substr(0, dot).rfind('.');
    if (inner != std::string_view::npos && inner != 0) dot = inner;
  }
  return std::string(name.substr(dot));
}

std::string shared_name(const RecordingFacts& f, const PlainName& plain,
                        const console::Cvars* cvars) {
  const auto read = [&](const std::string& name) { return plain ? plain(name) : name; };
  DemoNameFacts n;
  n.unix_s = f.when_s();
  n.utc_offset_s = local_utc_offset(n.unix_s);
  n.map = f.map;
  n.game = f.game;
  n.mode = f.mode;
  n.server = read(f.server);
  n.pov = read(f.recorder);
  n.teams = !f.teams.empty();
  for (const RecordedTeam& t : f.teams) {
    DemoSide side{read(t.name), {}};
    bool his = false;
    for (const RecordedPlayer& p : f.players) {
      if (p.spectator || p.team != t.name) continue;
      side.players.push_back(read(p.name));
      his = his || p.name == f.recorder;
    }
    n.sides.insert(his ? n.sides.begin() : n.sides.end(), std::move(side));
  }
  if (f.teams.empty())
    for (const RecordedPlayer& p : f.players) {
      if (p.spectator) continue;
      const bool his = p.name == f.recorder;
      n.sides.insert(his ? n.sides.begin() : n.sides.end(), DemoSide{read(p.name), {read(p.name)}});
    }
  std::string as(f.recorder.empty() ? kDemoNameMultiview : kDemoNamePov);
  if (cvars != nullptr)
    if (const console::Cvar* c =
            cvars->find(f.recorder.empty() ? "demo_name_multiview" : "demo_name_pov");
        c != nullptr && !c->value.empty())
      as = c->value;
  return fill_demo_name(as, n);
}

void RecordingsPage::State::copy_out(const Found& f, const std::string& name) {
  if (copying.valid()) return;
  if (setup.settings == nullptr || setup.settings->own.empty()) {
    note = "There is no folder of your own to copy it to.";
    return;
  }
  const fs::path own(setup.settings->own.front());
  const fs::path into = (own.has_filename() ? own : own.parent_path()).parent_path() / "shared";
  const std::string ending(whole_ending(name));
  const std::string stem = name.substr(0, name.size() - ending.size());
  note = "Copying ...";
  // A long recording takes the disk a while; the page goes on.
  copying =
      std::async(std::launch::async,
                 [from = facts(f).path, into, stem, ending,
                  write = f.in == Found::In::packed ? setup.write_packed : nullptr]() -> Copied {
                   std::error_code bad;
                   fs::create_directories(into, bad);
                   const fs::path to = into / free_demo_name(into, stem, {ending});
                   const fs::path whole = to.string() + ending;
                   std::string why;
                   if (write) {
                     if (write(from, whole.string(), why)) return {whole.string(), ""};
                     if (why.empty()) why = "It could not be written.";
                   } else {
                     fs::copy_file(from, whole, fs::copy_options::none, bad);
                     if (!bad) return {whole.string(), ""};
                     why = "It could not be copied: " + bad.message() + ".";
                   }
                   std::error_code ignored;
                   fs::remove(whole, ignored);
                   return {"", why};
                 });
}

RecordingFilm RecordingsPage::State::film_of(const RecordingFacts& f) const {
  return setup.films.standing ? setup.films.standing(f) : RecordingFilm{};
}

// A recording that can't be played can't be filmed, for the same reason.
void RecordingsPage::State::make_film(const RecordingFacts& f, const Act& a) {
  std::string why;
  if (f.read == ReadState::refused)
    note = f.why.empty() ? "This demo cannot be read." : f.why;
  else if (setup.check && !setup.check(f, why))
    note = why.empty() ? "This demo cannot be played." : why;
  else
    setup.films.make(f, a.from_ms, a.to_ms, a.words, a.eyes);
}

void RecordingsPage::State::take_copied() {
  if (!copying.valid() || copying.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    return;
  const Copied done = copying.get();
  note = done.why.empty() ? "Copied: " + fs::path(done.path).filename().string() : done.why;
  if (done.why.empty() && setup.reveal) setup.reveal(done.path);
}

}  // namespace ge::replay
