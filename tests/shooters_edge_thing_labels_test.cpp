// Tests: what each classic game calls its things and the pictures its bar shows for them
// (profiles/thing_labels.hpp), held to the games' own tables, and where another game wears them:
// Quake's pickup words and bar (client/remix/remix_names.hpp), Quake II's item names and pictures
// (games/q2/server/q2_bar.cpp) and Quake III Arena's weapon bar and pickup line
// (games/q3/client/q3_worn_names.hpp); and the pictures read and fitted
// (classic/thing_picture.hpp).
//
// ge:summary Tests: another game's names and icons in each game's bar and pickup words
// ge:keywords test thing_label own_title worn_name_lines dress_bar q3_worn_names bar-icon cr_items
// ge:keywords thing_picture fitted squared_name
// ge:skill classic ui testing
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/thing_picture.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"
#include "shooters_edge/games/q1/hud/q1_hud_items.hpp"
#include "shooters_edge/games/q2/server/q2_bar.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q3/client/q3_worn_names.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/profiles/own_remix.hpp"
#include "shooters_edge/profiles/thing_labels.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
namespace labs = shooters_edge::labs;
namespace pr = shooters_edge::profiles;
namespace sv = shooters_edge::server;

bool holds(const std::vector<std::string>& lines, std::string_view line) {
  return std::find(lines.begin(), lines.end(), line) != lines.end();
}

// A picture `w` by `h` of palette index `index`, in a set of packs as each game keeps its own:
// Quake's in `gfx.wad`, Quake II's a .pcx.
cl::SearchPath packs() {
  std::vector<uint8_t> palette(768, 0);
  palette[3] = 200, palette[4] = 100, palette[5] = 50;  // colour 1
  const auto picture = [](int w, int h) {
    ge::vfs::IndexedPicture p;
    p.width = w, p.height = h;
    p.indices.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 1);
    p.indices[0] = 255;
    return p;
  };
  std::vector<uint8_t> wad, pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_wad(
                {{"inv_shotgun", ge::vfs::kPictureLump, ge::vfs::write_picture(picture(24, 16))}},
                &wad, &error),
            error);
  ge::assets::IndexedImage pcx;
  pcx.width = 24, pcx.height = 24;
  pcx.indices.assign(size_t{24} * 24, 1);
  pcx.indices[0] = 255;
  pcx.palette = palette;
  CHECK_MSG(ge::vfs::write_pak({{"gfx/palette.lmp", palette},
                                {"gfx.wad", wad},
                                {"pics/w_shotgun.pcx", ge::assets::encode_pcx(pcx)},
                                {"pics/w_sshotgun.pcx", ge::assets::encode_pcx(pcx)}},
                               &pak, &error),
            error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", std::move(pak), error));
  return files;
}

TEST(labels_are_the_games_own) {
  // Quake II's: each item's name and picture as its own bar has them.
  for (const sv::SqItem& it : sv::kSqItems) {
    const pr::ThingLabel label = pr::thing_label(it.model);
    if (label.name.empty() || it.kind == sv::SqKind::health) continue;
    const int n = sv::sq_number_of(it.classname);
    if (n == 0) continue;
    const sv::SqNumbered own = sv::sq_numbered(n);
    CHECK_MSG(label.name == own.name, it.classname);
    CHECK_MSG(label.icon == "pics/" + std::string(own.icon) + ".pcx", it.classname);
  }
  // Quake III Arena's: every weapon, box, armour and health.
  for (const gc::Q3Item& it : gc::q3_items()) {
    if (it.kind != gc::kQ3ItemWeapon && it.kind != gc::kQ3ItemAmmo && it.kind != gc::kQ3ItemArmor &&
        it.kind != gc::kQ3ItemHealth)
      continue;
    const pr::ThingLabel label = pr::thing_label(it.models[0]);
    if (it.class_name.ends_with("grapplinghook")) continue;
    CHECK_MSG(label.name == it.pickup_name, std::string(it.class_name));
    CHECK_MSG(label.icon.substr(0, label.icon.rfind('.')) == it.icon.substr(0, it.icon.rfind('.')),
              std::string(it.class_name));
  }
  // A lender's are asked first; what has no row has no label.
  const gc::LentArm& mp40 = *gc::lent_named(labs::kLentSample.arms, "mp40");
  CHECK((pr::thing_label(mp40.held, 0, &labs::kLentSample) ==
         pr::ThingLabel{"MP40", "icons/iconw_MP40_1.tga"}));
  CHECK(pr::thing_label(mp40.held).name.empty());
  CHECK(pr::thing_label("progs/armor.mdl", 2).name == "Red Armor");
  CHECK(pr::own_title("double_shotgun") == "Double Shotgun");
  CHECK(pr::own_title("armour_light") == "Light Armour");
  CHECK(pr::own_title("shells_small") == "Shells");
  CHECK(pr::own_title("health_small") == "Small Health");
}

TEST(pictures_are_read_and_fitted) {
  const cl::SearchPath files = packs();
  const auto wad = gc::thing_picture(files, "gfx.wad/inv_shotgun");
  CHECK(wad && wad->width == 24 && wad->height == 16);
  if (!wad) return;
  CHECK(wad->rgba[3] == 0 && wad->rgba[4] == 200 && wad->rgba[5] == 100 && wad->rgba[7] == 255);
  const auto pcx = gc::thing_picture(files, "pics/w_shotgun.pcx");
  CHECK(pcx && pcx->width == 24 && pcx->height == 24 && pcx->rgba[3] == 0 && pcx->rgba[7] == 255);
  CHECK(!gc::thing_picture(files, "gfx.wad/none") && !gc::thing_picture(files, ""));
  // In a square: the whole of it, in the middle.
  const std::string name = gc::squared_name("gfx.wad/inv_shotgun");
  CHECK(gc::thing_picture_name(name) && gc::squared_name("").empty());
  const auto square = gc::thing_picture(files, name);
  CHECK(square && square->width == 24 && square->height == 24);
  if (!square) return;
  CHECK(square->rgba[3] == 0 && square->rgba[(size_t{12} * 24 + 12) * 4 + 3] == 255);
  // A picture with a lit twin beside it is read as the twin; one without, as itself.
  const auto png = [](uint8_t level) {
    ge::lab::Picture p;
    p.width = p.height = 4;
    p.rgba.assign(size_t{4} * 4 * 4, level);
    return ge::lab::encode_png(p);
  };
  std::vector<uint8_t> icons;
  std::string error;
  CHECK_MSG(
      ge::vfs::write_pak(
          {{"icons/a.png", png(20)}, {"icons/a_select.png", png(200)}, {"icons/b.png", png(30)}},
          &icons, &error),
      error);
  cl::SearchPath lit;
  CHECK(cl::add_archive(lit, "pak0.pak", std::move(icons), error));
  const auto twin = gc::thing_picture(lit, "icons/a.png");
  const auto alone = gc::thing_picture(lit, "icons/b.png");
  CHECK(twin && twin->rgba[0] == 200);
  CHECK(alone && alone->rgba[0] == 30);
  const ge::ui::Image half = gc::fitted(*wad, 12, 12);
  CHECK(half.width == 12 && half.height == 12 && half.rgba[(size_t{6} * 12 + 6) * 4] == 200);
}

TEST(quakes_rules_name_what_is_worn) {
  cl::RemixFiles r;
  r.played = "q1";
  CHECK(cl::worn_name_lines(r).empty());
  r.worn = pr::remix_arsenal("q1", "q2");
  CHECK(r.worn != nullptr);
  const std::vector<std::string> q2 = cl::worn_name_lines(r);
  CHECK(holds(q2, "localinfo weapon_supershotgun \"Super Shotgun\""));
  CHECK(holds(q2, "localinfo item_armor1 \"Jacket Armor\""));
  r.worn = pr::remix_arsenal("q1", "q3");
  CHECK(holds(cl::worn_name_lines(r), "localinfo weapon_lightning \"Lightning Gun\""));
  r.worn = nullptr;
  r.ours = pr::own_remix("q1");
  CHECK(holds(cl::worn_name_lines(r), "localinfo weapon_supernailgun \"Heavy Nailgun\""));
  // Taken off during a map: Quake's own name again.
  const std::vector<std::string> had = {"localinfo weapon_lightning \"Tesla Gun\""};
  const std::vector<std::string> back =
      cl::changed_lines(had, {}, {}, [](const std::string&) { return std::string(); });
  CHECK(back.size() == 1 && back[0] == cl::own_name_line("weapon_lightning"));
  CHECK(back[0].starts_with("localinfo weapon_lightning \"") && !back[0].ends_with(" \"\""));
}

TEST(quakes_bar_shows_what_is_worn) {
  cl::RemixFiles r;
  r.played = "q1";
  r.files = packs();
  r.worn = pr::remix_arsenal("q1", "q3");
  CHECK(r.worn != nullptr);
  pr::RemixArsenal other = *r.worn;  // its second slot's gun, one the packs here hold
  std::vector<pr::WeaponRow> guns(other.arsenal.weapons.begin(), other.arsenal.weapons.end());
  for (pr::WeaponRow& g : guns)
    if (g.slot == 2) g.view = "models/weapons/v_shotg/tris.md2";
  other.arsenal.weapons = guns;
  r.worn = &other;
  hud::HudArt art;
  const auto grey = [](int w, int h) { return ge::ui::make_image(w, h, {0, 0, 0, 1}); };
  art.bar = grey(320, 24);
  for (auto& g : art.gun) g = grey(24, 16);
  for (auto& g : art.gun_lit) g = grey(24, 16);
  cl::dress_bar(r, art);
  const size_t middle = (size_t{8} * 24 + 12) * 4;
  CHECK(art.gun_lit[0].width == 24 && art.gun_lit[0].height == 16);
  CHECK(art.gun_lit[0].rgba[middle] == 200 && art.gun[0].rgba[middle] == 120);
  CHECK(art.gun_lit[1].rgba[middle] == 0);  // no such file here: Quake's own stays
  CHECK(art.ammo_word[1] == "CELLS" && art.ammo_word[0] == "BULLETS");
  CHECK(art.melee_word == "GAUNTLET");
}

// Under the count stands the worn ammunition's name in every look with a word there, and Quake's
// own with nothing worn.
TEST(quakes_bar_names_the_ammunition_worn) {
  hud::Status s;
  s.weapon = hud::Weapon::nailgun;
  s.owned = 0xff;
  s.ammo[1] = 30;
  const auto caption = [&s](const hud::HudArt& art, std::string_view element) {
    hud::Hud h = hud::make_hud();
    hud::fill_hud(h, s, art);
    return h.layout.content(h.layout.find(element)).caption;
  };
  hud::HudArt art = hud::free_art();
  for (const std::string_view id : {"ammo", "ring_ammo", "tac_ammo", "min_ammo"})
    CHECK_MSG(caption(art, id) == "NAILS", std::string(id));
  sv::lend_things("rtcw", &labs::kLentSample);
  cl::RemixFiles r;
  r.played = "q1";
  const auto lent = pr::lent_remix(*pr::lent_places("q1", "rtcw"), labs::kLentSample);
  r.worn = &lent->row;
  cl::dress_bar(r, art);
  const std::string_view title =
      gc::lent_named(labs::kLentSample.ammo, std::string_view("7.92mm"))->title;
  CHECK(title == "7.92mm Box" && art.ammo_word[1] == "7.92MM" && art.ammo_word[0] == "9MM ROUNDS");
  for (const std::string_view id : {"ammo", "ring_ammo", "tac_ammo", "min_ammo"})
    CHECK_MSG(caption(art, id) == art.ammo_word[1], std::string(id));
  CHECK(art.melee_word == "KNIFE");
  sv::lend_things("rtcw", nullptr);
}

std::shared_ptr<const br::Map> floor() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-256, -256, -16}, hi[3] = {256, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, ge::shooter::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "0 0 24"}};
  w.entities.push_back(start);
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error),
            error);
  return map;
}

// The items word names the ammunition of the weapon in hand: shells 256, nails 512, rockets 1024,
// cells 2048.
TEST(quakes_ammunition_icon_is_the_weapon_in_hands) {
  const hud::ItemsBarFill fill =
      hud::q1_items_bar([](std::string_view, ge::ui::Image*) { return false; });
  const hud::HudArt art;
  const hud::Hud h = hud::make_hud();
  for (size_t k = 0; k < 4; ++k) {
    hud::Status s;
    s.items = 256u << k;
    hud::ItemsBar b;
    fill(s, art, h, b);
    CHECK_MSG(b.ammo == &art.ammo[k], std::to_string(k));
  }
}

TEST(quake_twos_bar_names_what_is_worn) {
  const std::shared_ptr<const br::Map> map = floor();
  const auto names = [&map](const std::string& wear, std::string_view classname) {
    sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
    r.console("set sv_wear \"" + wear + "\"");
    sv::MapSpec spec;
    spec.name = "floor";
    spec.brushes = map;
    std::string error;
    CHECK_MSG(r.start(spec, error), error);
    const sv::Q2Server& s = *sv::q2_of(r);
    const auto n = static_cast<size_t>(sv::sq_number_of(classname));
    CHECK(s.world.images.size() > static_cast<size_t>(s.item_images[n]));
    return std::pair(s.world.item_names[n], s.world.images[static_cast<size_t>(s.item_images[n])]);
  };
  using Pair = std::pair<std::string, std::string>;
  CHECK((names("", "weapon_railgun") == Pair{"Railgun", "w_railgun"}));
  CHECK((names("q3", "weapon_hyperblaster") == Pair{"Plasma Gun", "/icons/iconw_plasma.tga"}));
  CHECK((names("q1", "weapon_supershotgun") ==
         Pair{"Double-barrelled Shotgun", "/gfx.wad/inv_sshotgun"}));
  CHECK((names("se", "weapon_supershotgun") == Pair{"Double Shotgun", "w_sshotgun"}));
  CHECK((names("q3", "key_blue_key") == Pair{"Blue Key", "k_bluekey"}));
  sv::lend_things("rtcw", &labs::kLentSample);
  CHECK((names("rtcw", "weapon_railgun") == Pair{"Railgun", "w_railgun"}));  // stays the game's
  CHECK(names("rtcw", "weapon_shotgun").first != "Shotgun");
  CHECK(names("rtcw", "weapon_shotgun").second.starts_with("/icons/iconw_"));
  sv::lend_things("rtcw", nullptr);
}

TEST(quake_threes_hud_names_what_is_worn) {
  const cl::SearchPath files = packs();
  cl::Q3HudArt art;
  art.files = &files;
  const auto shown = [&art](std::string_view wear, std::string_view picked, cl::Q3WornNames& kept) {
    hud::Q3HudInput in;
    hud::q3_hud_names(in);
    const int32_t row = gc::q3_find_item(picked, true);
    const gc::Q3Item& it = gc::q3_items(true)[static_cast<size_t>(row)];
    in.pickup_icon = it.icon, in.pickup_name = it.pickup_name;
    cl::q3_worn_names(sv::q3_wear(wear), row, art, kept, in);
    return in;
  };
  cl::Q3WornNames kept;
  hud::Q3HudInput in = shown("", "weapon_shotgun", kept);
  CHECK(in.weapon_name[gc::kQ3Shotgun] == "Shotgun" && in.pickup_name == "Shotgun");
  in = shown("q2", "weapon_shotgun", kept);
  CHECK(in.weapon_name[gc::kQ3Shotgun] == "Super Shotgun");
  CHECK(in.weapon_icon[gc::kQ3Shotgun] == "square/pics/w_sshotgun.pcx");
  CHECK(in.pickup_name == "Super Shotgun" && in.pickup_icon == "square/pics/w_sshotgun.pcx");
  CHECK(in.ammo_model[gc::kQ3Shotgun].empty());
  // A picture that is not here: the name changes, the picture stays the game's.
  CHECK(in.weapon_name[gc::kQ3RocketLauncher] == "Rocket Launcher");
  CHECK(in.weapon_icon[gc::kQ3RocketLauncher].starts_with("icons/iconw_rocket"));
  in = shown("se", "item_armor_body", kept);
  CHECK(in.weapon_name[gc::kQ3Shotgun] == "Double Shotgun" && in.pickup_name == "Medium Armour");
}

}  // namespace
