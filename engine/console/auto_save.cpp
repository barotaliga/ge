// The setting, the typed change kept at once, and the answer to a save (auto_save.hpp).
//
// ge:summary Registers cfg_save_auto, keeps a change of it in config.cfg, answers where to save
// ge:keywords cfg_save_auto auto-save keep_setting add_auto_save
// ge:skill console
// ge:test tests/console_auto_save_test.cpp
#include "console/auto_save.hpp"

#include <optional>
#include <string>

#include "console/cfg.hpp"
#include "console/cfg_edit.hpp"
#include "console/trace.hpp"

namespace ge::console {
namespace {

// Whether a line from `where` is the player's own hand: typed or from a menu, not a config's, the
// command line's or one sent over the network.
bool by_hand(const Origin& where) {
  return !where.remote && (where.file.empty() || where.file == kTypedLine);
}

// Whether the value `v` holds is one the player gave it this session.
bool chosen_now(const Console& c, const Cvar& v) {
  InForce why = InForce::fallback;
  const int i = in_force(c, v, why);
  if (i < 0) return false;
  const TraceSet& s = (*c.trace().sets(v.name))[static_cast<size_t>(i)];
  return s.source == Source::local && s.how == TraceSet::How::set && by_hand(s.where);
}

}  // namespace

bool keep_setting(Console& c, std::string_view name) {
  const Cvar* v = c.cvars().find(name);
  if (v == nullptr) return false;
  std::string text;
  c.read_file(kConfigFile, text);
  const std::string kept =
      cfg_with(c, text, v->name,
               v->value == v->fallback ? std::nullopt : std::optional<std::string>(v->value));
  if (kept == text) return true;
  if (c.write_file(kConfigFile, kept)) return true;
  c.error("couldn't keep " + v->name + " in " + std::string(kConfigFile),
          "check the directory exists and is writable");
  return false;
}

void add_auto_save(Console& c) {
  c.cvars().add({.name = kAutoSaveName,
                 .fallback = "1",
                 .flags = kArchive | kProgramWide,
                 .help = "Whether your settings are saved for you when you quit or change game. "
                         "The choice holds for every game.",
                 .kind = CvarKind::integer,
                 .min = 0,
                 .max = 2,
                 .values = "0: only cfg_save saves; 1: saved to the config every game reads, or "
                           "to the game's own if it has one (the default); 2: saved to the "
                           "game's own config, so each game keeps its settings to itself",
                 .related = "cfg_save cfg_save_game f_exit"});
  // A typed change, at once. Only a line that names it: a game loading puts every setting back to
  // its default before it reads the config again, and that is no choice of the player's.
  c.cvars().on_change(kAutoSaveName, [&c](const Cvar& v) {
    const Args* line = c.current();
    if (line == nullptr || line->source != Source::local || !by_hand(line->where)) return;
    for (const std::string& word : line->words)
      if (c.cvars().find(word) == &v) {
        keep_setting(c, kAutoSaveName);
        return;
      }
  });
}

SaveTo auto_save(Console& c) {
  const Cvar* v = c.cvars().find(kAutoSaveName);
  if (v == nullptr) return SaveTo::config;
  // Held by a lock (borrowed settings), it is not the player's choice to keep.
  if (!v->lock && chosen_now(c, *v)) keep_setting(c, kAutoSaveName);
  if (v->number < 1) return SaveTo::nothing;
  return v->number > 1 && !c.cvars().scope().empty() ? SaveTo::game_config : SaveTo::config;
}

}  // namespace ge::console
