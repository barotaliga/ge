// The loan's snapshot, its hold on saving, and the way back (settings_loan.hpp).
//
// ge:summary Takes, sets and gives back a player's settings, binds and aliases
// ge:keywords settings-loan snapshot restore cfg_save_auto save-hold
// ge:skill console
// ge:test tests/console_settings_loan_test.cpp
#include "console/settings_loan.hpp"

#include <array>
#include <utility>

#include "console/auto_save.hpp"

namespace ge::console {
namespace {

constexpr std::string_view kOwner = "borrowed settings";
constexpr std::array<std::string_view, 3> kSaves = {"cfg_save", "cfg_save_game", "writeconfig"};

std::string value_of(const Cvar& v) { return v.has_latched ? v.latched : v.value; }

}  // namespace

void SettingsLoan::take(Console& c) {
  if (out_) return;
  out_ = true;
  values_.clear();
  touched_.clear();
  for (const Cvar* v : c.cvars().sorted())
    if (!(v->flags & kReadOnly)) values_[v->name] = value_of(*v);
  binds_ = c.binds();
  aliases_ = c.aliases();
  CvarLock hold;
  hold.owner = kOwner;
  hold.why = "Nothing is saved while someone else's settings are on.";
  hold.value = "0";
  c.cvars().lock(kAutoSaveName, std::move(hold));
  for (const std::string_view name : kSaves)
    if (c.has_command(name) && c.gate_of(name) == nullptr)
      c.gate_command(name, {.owner = std::string(kOwner),
                            .why = "Your settings can't be saved while someone else's are on."});
}

bool SettingsLoan::set(Console& c, std::string_view name, std::string_view value) {
  Cvar* v = c.cvars().find(name);
  if (!out_ || v == nullptr || (v->flags & kReadOnly) || v->lock) return false;
  touched_.insert(v->name);
  const SetResult r = c.cvars().set(*v, value, Source::code);
  return r == SetResult::changed || r == SetResult::same || r == SetResult::latched;
}

void SettingsLoan::lent(const Console& c) {
  lent_values_.clear();
  for (const Cvar* v : c.cvars().sorted())
    if (v->flags & kArchive) lent_values_[v->name] = value_of(*v);
  lent_binds_ = c.binds();
  lent_aliases_ = {c.aliases().begin(), c.aliases().end()};
}

void SettingsLoan::renew(const Console& c) {
  if (!out_) return;
  for (const Cvar* v : c.cvars().sorted()) {
    if (!(v->flags & kArchive) || (v->flags & kReadOnly) || v->lock) continue;
    const auto was = lent_values_.find(v->name);
    if (was == lent_values_.end() || was->second != value_of(*v)) values_[v->name] = value_of(*v);
  }
  for (int m = 0; m < kBindModes; m++) {
    const auto mode = static_cast<BindMode>(m);
    const auto &now = c.binds().table(mode), &was = lent_binds_.table(mode);
    for (const auto& [key, command] : now)
      if (lent_binds_.get(mode, key) != command) binds_.set(mode, key, command);
    for (const auto& [key, command] : was)
      if (c.binds().get(mode, key).empty()) binds_.remove(mode, key);
  }
  for (const auto& [name, alias] : c.aliases()) {
    const auto was = lent_aliases_.find(name);
    if (was == lent_aliases_.end() || was->second.body != alias.body) aliases_[name] = alias;
  }
}

void SettingsLoan::give_back(Console& c) {
  if (!out_) return;
  out_ = false;
  c.cvars().unlock(kOwner);
  c.ungate(kOwner);
  for (const auto& [name, value] : values_) {
    Cvar* v = c.cvars().find(name);
    if (v == nullptr || (!(v->flags & kArchive) && !touched_.contains(name))) continue;
    if (v->value != value || v->has_latched) c.cvars().set(*v, value, Source::code);
  }
  c.binds() = binds_;
  c.clear_aliases();
  for (const auto& [name, alias] : aliases_) c.set_alias(name, alias.body, alias.temp);
}

}  // namespace ge::console
