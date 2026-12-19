// Presets: the table read as a grid, the sets, the computed level, the command and the check.
//
// ge:summary Presets' definitions: the grid's words, the sets, the level computed, the command
// ge:keywords preset apply_preset preset_level nearest_level add_preset_command check_preset
// ge:skill console
// ge:test tests/console_preset_test.cpp
#include "console/preset.hpp"

#include <cmath>

#include "console/cfg.hpp"
#include "console/words.hpp"

namespace ge::console {

std::string_view preset_value(const PresetRow& row, int level) {
  const std::string_view v = row.values;
  size_t i = 0;
  for (int at = 0;; ++at) {
    while (i < v.size() && v[i] == ' ') ++i;
    if (i == v.size()) return {};
    size_t end = i;
    while (end < v.size() && v[end] != ' ') ++end;
    if (at == level) return v.substr(i, end - i);
    i = end;
  }
}

int apply_preset(Cvars& cvars, const PresetTable& table, int level, Source source,
                 std::vector<std::string>* refused) {
  if (level < 0 || level >= table.levels) return -1;
  int changed = 0;
  for (const PresetRow& row : table.rows) {
    const SetResult r = cvars.set(row.cvar, preset_value(row, level), source);
    if (r == SetResult::changed) {
      ++changed;
    } else if (r != SetResult::same && refused != nullptr) {
      const Cvar* c = cvars.find(row.cvar);
      refused->push_back(c != nullptr && c->lock != nullptr ? c->lock->why
                                                            : std::string(row.cvar) + " was kept.");
    }
  }
  return changed;
}

bool preset_matches(const Cvars& cvars, std::string_view name, std::string_view value) {
  const Cvar* c = cvars.find(name);
  if (c == nullptr) return false;
  double want = 0;
  if (c->kind != CvarKind::text && parse_number(value, want)) return c->number == want;
  return c->value == value;
}

namespace {

int misses(const Cvars& cvars, const PresetTable& table, int level,
           std::vector<std::string_view>* away) {
  int n = 0;
  for (const PresetRow& row : table.rows) {
    if (preset_matches(cvars, row.cvar, preset_value(row, level))) continue;
    ++n;
    if (away != nullptr) away->push_back(row.cvar);
  }
  return n;
}

}  // namespace

int preset_level(const Cvars& cvars, const PresetTable& table) {
  for (int level = 0; level < table.levels; ++level)
    if (misses(cvars, table, level, nullptr) == 0) return level;
  return -1;
}

int nearest_level(const Cvars& cvars, const PresetTable& table,
                  std::vector<std::string_view>* away) {
  int best = 0, fewest = -1;
  for (int level = 0; level < table.levels; ++level) {
    const int n = misses(cvars, table, level, nullptr);
    if (fewest < 0 || n < fewest) {
      best = level;
      fewest = n;
    }
  }
  if (away != nullptr) misses(cvars, table, best, away);
  return best;
}

std::string preset_now(const Cvars& cvars, const PresetTable& table) {
  const int level = preset_level(cvars, table);
  if (level >= 0) return std::to_string(level);
  return "custom (nearest " + std::to_string(nearest_level(cvars, table)) + ")";
}

void add_preset_command(Console& con, const PresetTable& table, std::string_view help,
                        std::string_view values) {
  con.add_command(table.name, help, [&table](Console& k, const Args& a) {
    const std::string name(table.name);
    const std::string top = std::to_string(table.levels - 1);
    if (a.words.size() < 2) {
      // The level now, then its help and what each level does, the level now marked (the answer
      // a setting's name gives alone: console/words.hpp).
      const int level = preset_level(k.cvars(), table);
      if (level >= 0) {
        k.print(name + " is " + std::to_string(level) + ".");
      } else {
        std::vector<std::string_view> away;
        const int near = nearest_level(k.cvars(), table, &away);
        std::string rows;
        for (size_t i = 0; i < away.size(); ++i)
          rows += (i == 0 ? "" : i + 1 == away.size() ? " and " : ", ") + std::string(away[i]);
        k.print(name + " is custom: nearest is " + std::to_string(near) + ", but for " + rows +
                ".");
      }
      if (const auto it = k.commands().find(name); it != k.commands().end()) {
        const std::vector<std::string> lines = command_answer(
            name, it->second.help, it->second.values,
            level >= 0 ? std::to_string(level) : std::string(),
            related_names(k, name, it->second.related, it->second.help, it->second.values));
        for (size_t i = 1; i < lines.size(); ++i) k.print(lines[i]);  // its usage left out
      }
      return;
    }
    double x = 0;
    if (a.words.size() > 2 || !parse_number(a.words[1], x) || x != std::floor(x) || x < 0 ||
        x >= table.levels) {
      k.print(name + " takes a level from 0 to " + top + ".");
      return;
    }
    std::vector<std::string> refused;
    const int changed = apply_preset(k.cvars(), table, static_cast<int>(x), a.source, &refused);
    for (const std::string& line : refused) k.print(line);
    k.print(name + " " + a.words[1] + ": " + std::to_string(changed) +
            (changed == 1 ? " setting" : " settings") + " changed.");
  });
  if (!values.empty()) con.set_command_values(table.name, values);
  con.note_preset(table);
}

}  // namespace ge::console
