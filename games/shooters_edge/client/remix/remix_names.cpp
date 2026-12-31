// Another game's names and pictures in Quake's rules and bar (remix_names.hpp).
//
// ge:summary Another game's names and bar pictures in Quake's pickup words and status bar
// ge:keywords worn_name_lines own_name_line dress_bar localinfo pickup-words bar-icons
// ge:skill classic ui
// ge:test tests/shooters_edge_thing_labels_test.cpp
#include "shooters_edge/client/remix/remix_names.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>

#include "shooters_edge/classic/thing_picture.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/own_remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/profiles/thing_labels.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace {

// The class each of Quake's slots lies on a map as, by slot from 1 (the first two never do).
constexpr std::array<std::string_view, 8> kSlotClass = {"",
                                                        "",
                                                        "weapon_supershotgun",
                                                        "weapon_nailgun",
                                                        "weapon_supernailgun",
                                                        "weapon_grenadelauncher",
                                                        "weapon_rocketlauncher",
                                                        "weapon_lightning"};
constexpr std::array<std::string_view, 3> kArmourClass = {"item_armor1", "item_armor2",
                                                          "item_armorInv"};
// The items a look's setting stands for.
struct LookClass {
  std::string_view setting, class_name;
};
constexpr LookClass kLookClass[] = {
    {"arsenal_ammo1", "item_shells"},
    {"arsenal_ammo2", "item_spikes"},
    {"arsenal_ammo3", "item_rockets"},
    {"arsenal_ammo4", "item_cells"},
    {"arsenal_power1", "item_artifact_super_damage"},
    {"arsenal_power2", "item_artifact_invulnerability"},
    {"arsenal_power4", "item_artifact_envirosuit"},
};

void put(std::vector<std::string>& out, std::string_view class_name, std::string_view name) {
  if (class_name.empty() || name.empty()) return;
  out.push_back("localinfo " + std::string(class_name) + " \"" + std::string(name) + "\"");
}

// `name` in capitals, as the bar's own words stand.
std::string bar_word(std::string_view name) {
  std::string out(name);
  for (char& c : out)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return out;
}

// The ammunition `name` as the word under its count: what is counted, not the box it lies in
// ("7.92mm Box" is "7.92MM").
std::string ammo_word(std::string_view name) {
  std::string out = bar_word(name);
  if (constexpr std::string_view kBox = " BOX"; out.ends_with(kBox))
    out.resize(out.size() - kBox.size());
  return out;
}

// `icon` in `to`'s space, `share` of its light; `to` as it was when the files hold no such file.
void swap_picture(const SearchPath& files, std::string_view icon, ge::ui::Image& to,
                  float share = 1) {
  if (to.empty()) return;
  const std::optional<ge::ui::Image> read = ge::classic::thing_picture(files, icon);
  if (!read) return;
  to = ge::classic::fitted(*read, to.width, to.height);
  if (share >= 1) return;
  for (size_t i = 0; i < to.rgba.size(); i++)
    if (i % 4 != 3) to.rgba[i] = static_cast<uint8_t>(static_cast<float>(to.rgba[i]) * share);
}

}  // namespace

std::vector<std::string> worn_name_lines(const RemixFiles& r) {
  std::vector<std::string> out;
  if (r.played != "q1") return out;
  if (r.ours != nullptr && r.ours->drawn) return out;  // the pack's program says its own
  if (r.ours != nullptr) {
    static_assert(std::size(ge::classic::kOwnArms) >=
                  kSlotClass.size());  // the slots' first, in order
    for (size_t k = 0; k < kSlotClass.size(); k++)
      put(out, kSlotClass[k], profiles::own_title(ge::classic::kOwnArms[k].name));
    return out;
  }
  if (r.worn == nullptr) return out;
  const ge::classic::LentThings* lent = server::lent_things(r.worn->items);
  const profiles::Arsenal& a = r.worn->arsenal;
  for (const profiles::WeaponRow& w : a.weapons)
    if (w.slot >= 1 && w.slot <= int32_t(kSlotClass.size()))
      put(out, kSlotClass[size_t(w.slot - 1)], profiles::thing_label(w.view, 0, lent).name);
  for (const profiles::ArmourRow& w : a.armour)
    if (w.slot >= 1 && w.slot <= int32_t(kArmourClass.size()))
      put(out, kArmourClass[size_t(w.slot - 1)], profiles::thing_label(w.model, w.skin, lent).name);
  for (const profiles::ItemLook& l : a.looks)
    for (const LookClass& c : kLookClass)
      if (l.setting == c.setting)
        put(out, c.class_name, profiles::thing_label(l.model, 0, lent).name);
  return out;
}

std::string own_name_line(std::string_view class_name) {
  std::string_view name;
  if (const profiles::GameProfile* game = profiles::find_game("q1"); game != nullptr)
    for (const ge::shooterbots::ItemName& n : game->tables.names)
      if (n.class_name == class_name) name = n.name;
  return "localinfo " + std::string(class_name) + " \"" + std::string(name) + "\"";
}

void dress_bar(const RemixFiles& r, hud::HudArt& art) {
  if (r.played != "q1" || r.worn == nullptr || r.worn->items == "q2" || art.bar.empty()) return;
  constexpr float kCarried = 0.6f;  // a gun carried and not in the hand, of its light
  const ge::classic::LentThings* lent = server::lent_things(r.worn->items);
  const profiles::Arsenal& a = r.worn->arsenal;
  for (const profiles::WeaponRow& w : a.weapons) {
    if (w.slot == 1) art.melee_word = bar_word(profiles::thing_label(w.view, 0, lent).name);
    const int k = w.slot - 2;  // the inventory bar begins with the second slot's
    if (k < 0 || k >= hud::kGuns) continue;
    const auto at = static_cast<size_t>(k);
    const std::string_view icon = profiles::thing_label(w.view, 0, lent).icon;
    swap_picture(r.files, icon, art.gun[at], kCarried);
    swap_picture(r.files, icon, art.gun_lit[at]);
    for (size_t f = 0; f < art.gun_flash[at].size(); f++)  // found: lit and dark by turns
      swap_picture(r.files, icon, art.gun_flash[at][f], f % 2 == 0 ? 1.0f : kCarried);
  }
  for (const profiles::ArmourRow& w : a.armour)
    if (w.slot >= 1 && w.slot <= int32_t(art.armour.size()))
      swap_picture(r.files, profiles::thing_label(w.model, w.skin, lent).icon,
                   art.armour[size_t(w.slot - 1)]);
  for (const profiles::ItemLook& l : a.looks)
    for (size_t k = 0; k < art.ammo.size(); k++)
      if (l.setting == kLookClass[k].setting) {
        const profiles::ThingLabel label = profiles::thing_label(l.model, 0, lent);
        art.ammo_word[k] = ammo_word(label.name);
        swap_picture(r.files, label.icon, art.ammo[k]);
      }
}

}  // namespace shooters_edge::client
