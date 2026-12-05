// Quake III Arena's bot library settings (q3_bot_settings.hpp): a sorted table of names and their
// text, started from the shipped values written as config lines.
//
// ge:summary Quake III Arena's bot library settings: the sorted table and the shipped values
// ge:keywords q3 bot-settings libvar botlib-settings shipped-values
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_settings.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace shooters_edge::server {
namespace {

// What the library starts from, one setting a line. The movement of a body as the bot map foresees
// it, the server's own moving numbers the bots move by, the weapon jumps, the tables' sizes and the
// bot files.
constexpr std::string_view kShipped = R"(
phys_friction 6
phys_stopspeed 100
phys_gravity 800
phys_waterfriction 1
phys_watergravity 400
phys_maxvelocity 320
phys_maxwalkvelocity 320
phys_maxcrouchvelocity 100
phys_maxswimvelocity 150
phys_walkaccelerate 10
phys_airaccelerate 1
phys_swimaccelerate 4
phys_maxstep 19
phys_maxsteepness 0.7
phys_maxwaterjump 18
phys_maxbarrier 33
phys_jumpvel 270
phys_falldelta5 40
phys_falldelta10 60
sv_step 18
sv_maxbarrier 32
sv_gravity 800
weapindex_rocketlauncher 5
weapindex_bfg10k 9
weapindex_grapple 10
entitytypemissile 3
offhandgrapple 0
cmd_grappleon grappleon
cmd_grappleoff grappleoff
droppedweight 1000
maxclients 128
maxentities 1024
max_aaslinks 6144
max_levelitems 256
max_iteminfo 256
max_weaponinfo 32
max_projectileinfo 32
max_messages 1024
g_gametype 0
nochat 0
itemconfig items.c
weaponconfig weapons.c
synfile syn.c
rndfile rnd.c
matchfile match.c
rchatfile rchat.c
)";

// Where `name` is or would go in the sorted table.
size_t place(const std::vector<Q3BotSetting>& all, std::string_view name) {
  const auto at =
      std::lower_bound(all.begin(), all.end(), name,
                       [](const Q3BotSetting& s, std::string_view n) { return s.name < n; });
  return static_cast<size_t>(at - all.begin());
}
bool holds(const std::vector<Q3BotSetting>& all, size_t i, std::string_view name) {
  return i < all.size() && all[i].name == name;
}

}  // namespace

Q3BotSettings q3_bot_settings() {
  Q3BotSettings s;
  std::string_view rest = kShipped;
  while (!rest.empty()) {
    const size_t end = rest.find('\n');
    const std::string_view line = rest.substr(0, end);
    rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
    const size_t gap = line.find(' ');
    if (gap == std::string_view::npos) continue;
    q3_bot_setting_set(s, line.substr(0, gap), line.substr(gap + 1));
  }
  for (Q3BotSetting& one : s.all) one.changed = false;
  return s;
}

void q3_bot_setting_set(Q3BotSettings& s, std::string_view name, std::string_view text) {
  const size_t i = place(s.all, name);
  if (!holds(s.all, i, name))
    s.all.insert(s.all.begin() + static_cast<std::ptrdiff_t>(i),
                 Q3BotSetting{std::string(name), {}, false});
  s.all[i].text = std::string(text);
  s.all[i].changed = true;
}

std::string q3_bot_setting(const Q3BotSettings& s, std::string_view name) {
  const size_t i = place(s.all, name);
  return holds(s.all, i, name) ? s.all[i].text : std::string{};
}

float q3_bot_setting_number(const Q3BotSettings& s, std::string_view name) {
  const std::string text = q3_bot_setting(s, name);
  return text.empty() ? 0.0f : std::strtof(text.c_str(), nullptr);
}

bool q3_bot_setting_changed(Q3BotSettings& s, std::string_view name) {
  const size_t i = place(s.all, name);
  if (!holds(s.all, i, name)) return false;
  const bool was = s.all[i].changed;
  s.all[i].changed = false;
  return was;
}

}  // namespace shooters_edge::server
