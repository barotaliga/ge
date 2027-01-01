// Classic remix across rules: cr_sounds pairs each game's multiplayer sounds and cr_items alone
// keeps the played game's; cr_menu names the menu's game; cr_crosshair the crosshairs';
// cr_over_mods sets cr_physics over a mod's rules; a Quake II map plays on the classic rules with
// the classic items, and the classic rules take another game's collision on a map of brushes.
//
// ge:summary Tests classic remix across rules: cr_sounds, cr_menu, cr_over_mods, another game's
// ge:summary maps
// ge:keywords test remix cr_sounds cr_menu cr_crosshair cr_over_mods cr_physics collision q2-map
// ge:keywords classic-rules
// ge:skill shooter testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "quakec/entity_text.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/profiles/remix_sounds.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace pf = shooters_edge::profiles;

namespace br = ge::bsp;

namespace sh = ge::shooter;

// The other game's hall: a floor of brushes walled round, a door-sized block of its own model
// (`*1`) ahead, the start facing it (+y), and Quake II's rail lying on the way.
std::vector<uint8_t> q2_hall() {
  br::BrushWorld world;
  world.models.resize(2);
  const auto box = [&](size_t model, float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[model].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(0, -512, -512, -16, 512, 512, 0);
  box(0, -528, -512, -16, -512, 512, 256);
  box(0, 512, -512, -16, 528, 512, 256);
  box(0, -528, 512, -16, 528, 528, 256);
  box(0, -528, -528, -16, 528, -512, 256);
  box(1, -64, 300, 0, 64, 316, 128);  // the block across the way
  const auto entity = [](std::initializer_list<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    for (const auto& p : pairs) e.pairs.push_back(p);
    return e;
  };
  world.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(entity({{"classname", "weapon_railgun"}, {"origin", "-16 100 16"}}));
  world.entities.push_back(entity({{"classname", "item_armor_shard"}, {"origin", "200 0 16"}}));
  world.entities.push_back(entity({{"classname", "func_wall"}, {"model", "*1"}}));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

}  // namespace

// `cr_items` brings the things' own sounds: a worn weapon's under any `cr_sounds`, and the sounds
// of taking a thing and of its coming back while `cr_sounds` names no other game; the pairs know
// each of those names, so a `cr_sounds` that names one has an answer.
TEST(cr_items_brings_the_sounds_of_the_things_it_brings) {
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q2");
  CHECK(worn != nullptr);
  for (const pf::WeaponRow& w : worn->arsenal.weapons)
    for (const std::string_view n : {w.fire_sound, w.land_sound, w.blast_sound}) {
      if (n.empty() || n == "-") continue;
      CHECK_MSG(pf::heard_as(n, "q1") == n && pf::heard_as(n, "q2") == n, std::string(n));
    }
  std::vector<std::string_view> named;
  for (const pf::ArmourRow& a : worn->arsenal.armour) named.push_back(a.sound);
  for (const pf::ItemLook& l : worn->arsenal.looks) named.push_back(l.sound);
  named.push_back(worn->arsenal.pickup_sound);
  for (const std::string_view n : named) {
    if (n.empty() || n == "-") continue;
    const std::string_view heard = pf::heard_as(n, "q1");
    CHECK_MSG(!heard.empty() && heard != n, std::string(n));  // Quake's own
    CHECK(pf::heard_as(n, "q2") == n);                        // cr_sounds q2: Quake II's as worn
  }
  const auto weapons_own = [](std::string_view n) {
    for (const pf::SoundMatch& m : pf::kSoundMatches)
      if (m.weapon && m.classic == n) return true;
    return false;
  };
  const pf::RemixLooks* looks = pf::remix_looks("q2", "q1");
  CHECK(looks != nullptr);
  for (const pf::Look& l : looks->looks) {
    if (!l.to.ends_with(".wav") || weapons_own(l.to)) continue;
    CHECK_MSG(pf::heard_as(l.to, "q2") != l.to, std::string(l.to));  // Quake II's own again
  }

  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  CHECK(cl::heard_game(s, state, "q1").empty());  // off: each as named
  state.on = true;
  cvars.set("cr_items", "q2", ge::console::Source::local);
  CHECK(cl::heard_game(s, state, "q1") == "q1");
  cl::RemixFiles r;
  r.played = "q1";
  r.state = state;
  CHECK(cl::remix_dress(r, s, "q1") && r.worn != nullptr && r.heard == "q1");
  CHECK(r.things_heard);  // Quake II's things are taken with Quake II's sounds
  CHECK(cl::worn_line(r).find("The sounds") == std::string::npos);  // the game's own
  cvars.set("cr_items", "", ge::console::Source::local);
  cvars.set("cr_sounds", "q2", ge::console::Source::local);
  CHECK(cl::remix_dress(r, s, "q1") && r.worn == nullptr && r.heard == "q2");
  CHECK(!r.wearing() && r.heard_from_files());  // Quake II's files, for its sounds
  CHECK(cl::worn_line(r).ends_with(
      " The sounds are " + std::string(ge::classic::content::find_profile("q2")->what) + "'s."));
  CHECK(!cl::remix_dress(r, s, "q1"));
  // `cr_monsters` is told too: the console says whose monsters the next map has.
  cvars.set("cr_monsters", "q2", ge::console::Source::local);
  CHECK(cl::remix_dress(r, s, "q1") && r.monsters == "q2" && r.from_files());
  CHECK(cl::worn_line(r).ends_with(
      " The monsters are " + std::string(ge::classic::content::find_profile("q2")->what) + "'s."));
  // A game without monsters is no choice of the setting's; set by code, none are told.
  CHECK(cvars.set("cr_monsters", "q3", ge::console::Source::local) ==
        ge::console::SetResult::unlisted);
  cvars.set("cr_monsters", "q3", ge::console::Source::code);
  cl::remix_dress(r, s, "q1");
  CHECK(cl::worn_line(r).find("monsters") == std::string::npos);
  // Off, a cr_ setting says why it changes nothing: cr_enabled first, or why the remix is off.
  CHECK(cl::remix_off_line("").find("set cr_enabled 1") != std::string::npos);
  CHECK(cl::remix_off_line("Classic remix needs the full game.") ==
        "Classic remix needs the full game.");
}

// `cr_menu`: the menu's pictures and its letters are one game's, apart from the items; a glyph
// sheet is taken into a set at a density it divides, never one it does not.
TEST(cr_menu_names_the_menu_s_and_the_letters_game) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  CHECK(cvars.find("cr_charset") == nullptr);  // folded into cr_menu
  cl::RemixFiles r;
  r.played = "q1";
  r.state.on = true;
  cvars.set("cr_menu", "q2", ge::console::Source::local);
  CHECK(cl::remix_dress(r, s, "q1") && r.menu == "q2" && r.charset == "q2");
  CHECK(!r.wearing() && !r.from_files() && r.heard == "q1");  // nothing else swapped
  CHECK(!cl::remix_dress(r, s, "q1"));
  CHECK(cl::remix_parts(s)[6] == "q2");
  // A game whose menu is a look of its own (letters cut from sheets) is named the same way.
  for (const char* game : {"q3", "rtcw"}) {
    cvars.set("cr_menu", game, ge::console::Source::local);
    CHECK(s.menu == game && cl::remix_dress(r, s, "q1") && r.menu == game);
  }
  r.state.on = false;
  CHECK(cl::remix_dress(r, s, "q1") && r.menu.empty() && r.charset.empty());

  ge::ui::Image sheet;
  sheet.width = sheet.height = 128;
  sheet.rgba.assign(size_t{128} * 128 * 4, 7);
  ge::ui::Image into;
  CHECK(cl::take_glyphs(into, sheet) && into.width == 128);  // its own size
  into.width = into.height = 512;
  CHECK(cl::take_glyphs(into, sheet) && into.width == 512 && into.height == 512);  // the finer's
  ge::ui::Image kept = into;
  CHECK(!cl::take_glyphs(kept, {}) && kept.width == 512);  // nothing to take
  kept = sheet;
  CHECK(cl::take_glyphs(kept, into) && kept.width == 512);  // never shrunk

  // Quake's gold figures (cells 18 to 27 and their second set) stay over another game's sheet,
  // which has the pieces of a box there; its letters stay the other game's, at any size of either.
  for (const int own_side : {128, 512}) {
    ge::ui::Image own, theirs;
    own.width = own.height = own_side;
    own.rgba.assign(static_cast<size_t>(own_side) * own_side * 4, 200);
    theirs.width = theirs.height = 256;
    theirs.rgba.assign(size_t{256} * 256 * 4, 9);
    const auto cell = [&theirs](int code) {
      const auto at = static_cast<size_t>(code);
      return theirs.rgba[((at / 16 * 16 + 8) * 256 + at % 16 * 16 + 8) * 4];
    };
    CHECK(!cl::keep_figures(theirs, own, '0') && cell('0') == 9);  // plain figures: nothing to keep
    CHECK(cl::keep_figures(theirs, own, 18));
    CHECK(cell(18) == 200 && cell(27) == 200 && cell(146) == 200 && cell(155) == 200);
    CHECK(cell(17) == 9 && cell(28) == 9 && cell('0') == 9 && cell(145) == 9 && cell(156) == 9);
  }

  // Quake II's status bar writes its words in the swapped sheet, and in its own when none is.
  cl::Q2Bar bar;
  cl::ClassicPictures pics;
  pics.menu.glyphs = into;
  pics.menu.density = 4;
  cl::bar_pictures(bar, pics);
  CHECK(bar.pictures.empty());  // its own, read from the packs when drawn
  pics.letters_swapped = true;
  cl::bar_pictures(bar, pics);
  const auto letters = bar.pictures.find("pics/conchars.pcx");
  CHECK(letters != bar.pictures.end() && letters->second.k == 4 &&
        letters->second.image.width == 512 && letters->second.width() == 128);
}

// `cr_crosshair`: the player's own switch naming whose crosshair marks are drawn; a mark number
// wraps round that game's count, and Quake II's bar draws the marks it is handed.
TEST(cr_crosshair_names_whose_marks_are_drawn) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  const ge::console::Cvar* cross = cvars.find("cr_crosshair");
  CHECK(cross != nullptr && (cross->flags & ge::console::kServer) == 0);  // the player's own
  cl::RemixFiles r;
  r.played = "q2";
  r.state.on = true;
  cvars.set("cr_crosshair", "q3", ge::console::Source::local);
  CHECK(s.crosshair == "q3");
  CHECK(cl::remix_dress(r, s, "q2"));
  CHECK(r.crosshair == "q3" && r.menu == "q2");  // the menu stays the played game's
  CHECK(cl::remix_parts(s)[7] == "q3");
  cvars.set("cr_crosshair", "rtcw", ge::console::Source::local);
  CHECK(s.crosshair == "rtcw" && cl::remix_dress(r, s, "q2") && r.crosshair == "rtcw");
  // Its files are its own install's alone; none known, there are none to read.
  ge::classic::content::SearchPath lone;
  CHECK(!cl::lone_game_files(r, "rtcw", lone));
  r.state.on = false;
  CHECK(cl::remix_dress(r, s, "q2") && r.crosshair.empty());  // the remix off: its own
  cl::ClassicPictures pics;
  CHECK(!cl::remixed_crosshair(r, pics) && pics.crosshair.empty());  // off: the played game's own

  cl::CrosshairMarks marks;
  marks.game = "q3";
  for (int n = 1; n <= 3; n++) {
    ge::ui::Image& m = marks.marks.emplace_back();
    m.width = m.height = 30 + n;
  }
  CHECK(marks.mark(1).width == 31 && marks.mark(3).width == 33);
  CHECK(marks.mark(4).width == 31 && marks.mark(0).width == 33);  // round the game's own count
  cl::Q2Bar bar;
  pics.crosshair = marks;
  cl::bar_pictures(bar, pics);
  CHECK(bar.remix_crosshair.game == "q3" && bar.remix_crosshair.marks.size() == 3);
}

// `cr_over_mods`: a mod's own rules keep their physics unless it is on; then `cr_physics`'s lines
// are set over the mod's (`wear_lines`' `over_mod`), while the weapons stay the mod's.
TEST(cr_over_mods_sets_cr_physics_over_a_mods_rules) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cvars.set("cr_physics", "q1", ge::console::Source::local);
  cvars.set("cr_items", "q1", ge::console::Source::local);
  cl::RemixFiles r;
  r.state.on = true;
  r.mod_rules = true;
  cl::remix_dress(r, s, "q2");
  CHECK(r.physics == nullptr && r.looks == nullptr);  // the mod's own
  cl::ListenOptions opt;
  cl::wear_lines(opt, r, {});
  CHECK(opt.over_mod.empty());
  cvars.set("cr_over_mods", "1", ge::console::Source::local);
  CHECK(s.over_mods && cl::remix_dress(r, s, "q2"));
  CHECK(r.physics != nullptr && r.looks == nullptr);  // the physics over it; its weapons its own
  cl::wear_lines(opt, r, {});
  CHECK(opt.over_mod.size() == 1 && opt.over_mod[0] == "set sv_physics \"q1\"");
  r.mod_rules = false;  // no mod: the lines go with the window's own, none over a mod
  cl::wear_lines(opt, r, {});
  CHECK(opt.over_mod.empty());
}

// Quake II's map in Quake (M18u2): found in the other game's packs only with the
// remix on, its items made Quake's, and played on Quake's program: the
// player stands on its brushes, walks over the rail that is now the beam weapon and takes it, and
// is stopped by the block of the map's own model, traced through its brushes.
TEST(q2_map_plays_on_the_classic_rules_with_the_classic_items) {
  cl::SearchPath mine;  // Quake's own files: no such map
  cl::RemixFiles remix;
  remix.played = "q1";
  std::string error;
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/hall.bsp", q2_hall()}}), error));
  CHECK(cl::load_remixed_map(mine, "hall", &remix, error) == nullptr);  // the remix off
  remix.state.on = true;
  remix.state.other = "q2";
  std::string said;
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error, &said);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK(map->from_game == "q2" && map->program_rules && map->spec.brushes != nullptr);
  CHECK(map->spec.entities.find("weapon_lightning") != std::string::npos);
  CHECK(map->spec.entities.find("weapon_railgun") == std::string::npos);
  CHECK(map->spec.entities.find("item_armor_shard") == std::string::npos);
  CHECK_MSG(said.find("the map's 2 items") != std::string::npos, said);

  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error),
            error);
  if (l.rules == nullptr) return;
  shooters_edge::server::QcServer* qc = shooters_edge::server::qc_of(*l.rules);
  CHECK(qc != nullptr && qc->tracer != nullptr);
  if (qc == nullptr) return;
  const auto me = [&] { return l.server->sv.edicts[1]; };
  for (int i = 0; i < 120; i++) cl::listen_frame(l, {});  // spawned, fallen onto the floor
  const sh::Vec3f stood = me().origin;
  CHECK_MSG(std::fabs(stood.z - 24) < 1.0f, "stood at z " + std::to_string(stood.z));
  CHECK((me().flags & sh::kFlagOnGround) != 0);
  sh::MoveCmd walk;
  walk.angles = {0, 90, 0};
  walk.forward = 320;
  for (int i = 0; i < 300; i++) cl::listen_frame(l, walk);
  const sh::Vec3f at = me().origin;
  CHECK_MSG(at.y > 200 && at.y < 300 - 16 + 1, "walked to y " + std::to_string(at.y));
  CHECK(std::fabs(at.z - stood.z) < 1.0f);
  const float items =
      std::bit_cast<float>(*ge::quakec::entity_field(qc->q.vm, 1, ge::quakec::kFItems));
  CHECK_MSG((static_cast<int>(items) & 64) != 0, "items " + std::to_string(items));
}

// Quake's rules on a map of brushes under another game's collision (M65k): `pm_collision 3`
// among the server's lines gives the players' boxes Quake III Arena's set from the map's start,
// and the map is traced by the rules that go with that set; the player still stands on the
// floor and walks it.
TEST(the_classic_rules_take_another_games_collision_on_a_map_of_brushes) {
  cl::SearchPath mine;
  cl::RemixFiles remix;
  remix.played = "q1";
  std::string error;
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/hall.bsp", q2_hall()}}), error));
  remix.state.on = true;
  remix.state.other = "q2";
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.arsenal = {"pm_collision 3"};
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  shooters_edge::server::QcServer* qc = shooters_edge::server::qc_of(*l.rules);
  CHECK(qc != nullptr && qc->tracer != nullptr);
  if (qc == nullptr || qc->tracer == nullptr) return;
  CHECK(l.server->sv.set.move.collision == &sh::q3_collision());
  CHECK(qc->tracer->rules() == sh::q3_collision().trace_rules);
  const auto me = [&] { return l.server->sv.edicts[1]; };
  for (int i = 0; i < 120; i++) cl::listen_frame(l, {});
  const sh::Vec3f stood = me().origin;
  CHECK_MSG(std::fabs(stood.z - 24) < 1.0f, "stood at z " + std::to_string(stood.z));
  CHECK((me().flags & sh::kFlagOnGround) != 0);
  sh::MoveCmd walk;
  walk.angles = {0, 90, 0};
  walk.forward = 320;
  for (int i = 0; i < 300; i++) cl::listen_frame(l, walk);
  const sh::Vec3f at = me().origin;
  CHECK_MSG(at.y > 200 && at.y < 300 - 16 + 1, "walked to y " + std::to_string(at.y));
  CHECK(std::fabs(at.z - stood.z) < 1.0f);
}

// Quake's rules wearing Quake II's things (M18u4, `cr_items q2`): only with the remix
// on and another game named; the map keeps its class names and the armour Quake's numbers, while
// the server's weapon rows are Quake II's weapons whole (M18u13b) and the armour rows name Quake
// II's models and sounds, so the beam weapon lies on the floor as Quake II's railgun and the hand
// holds Quake II's view models.
TEST(the_classic_rules_wear_q2_weapons_and_armour_with_cr_items) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  cvars.set("cr_items", "q2", ge::console::Source::local);
  CHECK(cl::worn_arsenal(s, state, "q1") == nullptr);  // the remix off
  state.on = true;
  state.other = "q2";
  const pf::RemixArsenal* worn = cl::worn_arsenal(s, state, "q1");
  CHECK(worn != nullptr && worn->items == "q2");
  if (worn == nullptr) return;
  cvars.set("cr_items", "q1", ge::console::Source::local);
  CHECK(cl::worn_arsenal(s, state, "q1") == nullptr);  // the game's own
  // The weapons are Quake II's whole; every name is Quake II's.
  CHECK(worn->arsenal.weapons.size() == std::size(pf::kQ1Weapons));
  CHECK(worn->held.size() == worn->arsenal.weapons.size());
  for (size_t i = 0; i < worn->arsenal.weapons.size(); i++) {
    const pf::WeaponRow& w = worn->arsenal.weapons[i];
    const pf::WeaponRow& c = pf::kQ1Weapons[i];
    // Quake II's weapon whole in Quake's slot, on the ammunition of Quake's that stands for its
    // own (shooters_edge_remix_q2_arms_test.cpp fires them).
    CHECK(w.slot == c.slot && pf::fire_is_q2(w.fire) && w.ammo == c.ammo);
    CHECK(w.pickup_ammo == c.pickup_ammo);
    CHECK(worn->held[i] == w.view);
    for (const std::string_view n : {w.view, w.fire_sound, w.missile, w.pickup})
      CHECK_MSG(n == "-" || !n.starts_with("progs/"), std::string(n));
    const pf::HeldFrames* f = pf::held_frames(w.view);
    CHECK_MSG(f != nullptr && f->fire_first <= f->fire_last && f->rest > f->fire_last,
              std::string(w.view));
  }
  for (size_t i = 0; i < worn->arsenal.armour.size(); i++)
    CHECK(worn->arsenal.armour[i].absorb == pf::kQ1Armour[i].absorb &&
          worn->arsenal.armour[i].model.starts_with("models/items/armor/"));
  CHECK(pf::held_frames("progs/v_shot.mdl") == nullptr);
  // The ammunition and health in Quake II's boxes, the weapons picked up with its sound.
  const std::vector<std::string> lines = pf::arsenal_lines(worn->arsenal);
  const auto said = [&](std::string_view line) {
    for (const std::string& l : lines)
      if (l == line) return true;
    return false;
  };
  CHECK(said(
      "set arsenal_ammo1 \"models/items/ammo/shells/medium/tris.md2 misc/am_pkup.wav 15 10\""));
  CHECK(said("set arsenal_health3 \"models/items/mega_h/tris.md2 items/m_health.wav 15 100\""));
  CHECK(said("set arsenal_pickup \"misc/w_pkup.wav\""));
  for (const std::string& l : pf::arsenal_lines(pf::kQ1Arsenal))
    CHECK_MSG(l.find("arsenal_ammo") == std::string::npos &&
                  l.find("arsenal_pickup") == std::string::npos,
              l);

  // On the server: the rows given as its settings, the rail lying where the beam weapon was.
  cl::SearchPath mine;
  cl::RemixFiles remix;
  remix.played = "q1";
  remix.state = state;
  std::string error;
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/hall.bsp", q2_hall()}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.arsenal = pf::arsenal_lines(worn->arsenal);
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  if (l.server == nullptr) return;
  const auto listed = [](const std::vector<std::string>& names, std::string_view name) {
    for (const std::string& n : names)
      if (n == name) return true;
    return false;
  };
  for (const std::string_view m :
       {"models/weapons/g_rail/tris.md2", "models/weapons/v_rail/tris.md2",
        "models/weapons/v_blast/tris.md2", "models/objects/rocket/tris.md2"})
    CHECK_MSG(listed(l.server->models, m), std::string(m));
  CHECK(!listed(l.server->models, "progs/g_light.mdl"));
  CHECK(listed(l.server->sounds, "weapons/railgf1a.wav"));
  CHECK(listed(l.server->sounds, "weapons/rocklx1a.wav"));
}
