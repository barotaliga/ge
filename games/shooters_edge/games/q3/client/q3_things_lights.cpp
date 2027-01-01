// Quake III Arena's things in the classic picture, read and lit (q3_things.hpp): the models,
// skins and shaders read for the map, a figure found by its client, and the frame's lights from
// flashes, missiles, items and carried powers.
//
// ge:summary Quake III's things: the models read and the frame's lights (flashes, missiles, powers)
// ge:keywords q3 q3-things read-models collect-lights flash light
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_things_internal.hpp"
#include "shooters_edge/games/q3/client/q3_worn_arm_of.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_powers.hpp"

#include <future>
#include <optional>

#include "render/assemble.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q3/client/q3_own_items.hpp"

namespace shooters_edge::client {

using namespace detail::q3_things;

namespace detail::q3_things {

bool Q3Things::read(const ThingsRead& r) {
  lent_ = r.lent;
  if (lent_) lends_ = q3_lent_table(r.models);
  // The figures the match shows, each once; and, a level read before anyone in it is known (a
  // server just joined), the default one, which whoever is met first wears until the level is
  // read again. Their files are the read's longest part and wait for nothing here, so each
  // figure's are opened on a thread of its own while the items and the weapons are read.
  std::vector<std::string> wanted(r.figures.begin(), r.figures.end());
  if (lent_) {
    wanted.clear();  // the rules' own figures play
  } else if (std::all_of(wanted.begin(), wanted.end(),
                         [](const std::string& n) { return n.empty(); })) {
    wanted.emplace_back("sarge/default");
  }
  struct Opening {
    std::string key;
    std::future<std::optional<cc::Q3FigureFiles>> files;
  };
  std::vector<Opening> opening;
  for (const std::string& name : wanted) {
    if (name.empty()) continue;
    const cc::Q3FigureAsk ask = cc::q3_figure_ask_of(name);
    std::string key = cc::q3_figure_key(ask);
    if (std::any_of(opening.begin(), opening.end(), [&](const Opening& o) { return o.key == key; }))
      continue;
    opening.push_back(
        {std::move(key), std::async(std::launch::async,
                                    [&files = *r.files, ask]() -> std::optional<cc::Q3FigureFiles> {
                                      const cc::HoldFolderListings hold;
                                      std::optional<cc::Q3FigureFiles> out(std::in_place);
                                      std::string why;
                                      if (!cc::open_q3_figure_or_default(files, ask, *out, nullptr,
                                                                         why))
                                        out.reset();
                                      return out;
                                    })});
  }
  const std::span<const gc::Q3Item> table = gc::q3_items(true);
  items_.resize(table.size());
  item_read_.assign(table.size(), {false, false});
  icons_.assign(table.size(), -1);
  banners_.assign(table.size(), -1);
  const auto read_item = [&](size_t row) {
    if (icons_[row] < 0 && !table[row].icon.empty())
      icons_[row] = q3_material_of(r, std::string(table[row].icon));
    // Over a carrier's head each side's waving banner, whose edges are see-through (the item's own
    // icon is a solid square, made for the screen); the one-flag game's flag has only its icon.
    if (banners_[row] < 0 && table[row].kind == gc::kQ3ItemTeam)
      banners_[row] = table[row].tag == gc::kQ3PowerRedFlag ? q3_material_of(r, "icons/iconf_red")
                      : table[row].tag == gc::kQ3PowerBlueFlag
                          ? q3_material_of(r, "icons/iconf_blu")
                          : icons_[row];
    for (size_t m = 0; m < 2; ++m) {
      if (item_read_[row][m] || table[row].models[m].empty()) continue;
      item_read_[row][m] = q3_read_thing(r, std::string(table[row].models[m]), items_[row][m]);
      if (!item_read_[row][m]) continue;
      Size both = q3_size_of(items_[row][0].model);
      both += q3_size_of(items_[row][1].model);
      item_size_ = item_size_.larger(both);
    }
  };
  // What the map lays out, and every weapon (one may be dropped or held wherever the map has
  // none of it).
  for (const ge::bsp::Entity& e : r.map->entities) {
    const int32_t row = gc::q3_find_item(e.get("classname"), true);
    if (row > 0 && !lent_) read_item(size_t(row));
  }
  for (const Q3LentTable::Row& row : lends_.rows)
    if (row.item > 0) read_item(size_t(row.item));
  for (int32_t w = gc::kQ3Gauntlet; w < gc::kQ3TeamArenaWeaponCount; ++w) {
    const int32_t row = gc::q3_find_item(gc::kQ3ItemWeapon, w, true);
    if (row <= 0) continue;
    read_item(size_t(row));
    if (!item_read_[size_t(row)][0]) continue;
    Arm& arm = arms_[size_t(w)];
    arm.item = row;
    const std::string model(table[size_t(row)].models[0]);
    arm.has_barrel = q3_read_thing(r, beside(model, "_barrel"), arm.barrel);
    arm.has_flash = q3_read_thing(r, beside(model, "_flash"), arm.flash);
    arm.has_hands = q3_read_thing(r, beside(model, "_hand"), arm.hands);
    const cc::Q3Model& weapon = items_[size_t(row)][0].model;
    if (!weapon.levels.empty() && !weapon.levels[0].frames.empty()) {
      const mo::Frame& first = weapon.levels[0].frames[0];
      for (size_t k = 0; k < 3; ++k) arm.middle[k] = (first.min[k] + first.max[k]) * 0.5f;
    }
    arm.size = q3_size_of(weapon);
    arm.size += q3_size_of(arm.barrel.model);
    arm.size += q3_size_of(arm.flash.model);
    arm_size_ = arm_size_.larger(arm.size);
  }
  // The missiles, by the weapon that throws them.
  const std::pair<int32_t, const char*> thrown[] = {
      {gc::kQ3RocketLauncher, "models/ammo/rocket/rocket.md3"},
      {gc::kQ3GrapplingHook, "models/ammo/rocket/rocket.md3"},
      {gc::kQ3GrenadeLauncher, "models/ammo/grenade1.md3"},
      {gc::kQ3Bfg, "models/weaphits/bfg.md3"},
      {gc::kQ3Nailgun, "models/weaphits/nail.md3"},
      {gc::kQ3ProxLauncher, "models/weaphits/proxmine.md3"},
  };
  for (const auto& [weapon, name] : thrown) {
    missile_read_[size_t(weapon)] = q3_read_thing(r, name, missiles_[size_t(weapon)]);
    if (missile_read_[size_t(weapon)]) {
      shot_size_ = shot_size_.larger(q3_size_of(missiles_[size_t(weapon)].model));
    }
  }
  burning_rocket_read_ = q3_burning_rocket(r, burning_rocket_);
  // Another game's weapons in the slots, as far as the files hold their models.
  if (!lent_) worn_ = q3_read_worn(r), worn_figures_ = q3_read_worn_figures(r);
  for (const Q3WornSet& set : worn_) {
    for (const Q3WornArm& a : set.arms) {
      arm_size_ = arm_size_.larger(q3_size_of(a.view.model)).larger(q3_size_of(a.held.model));
      shot_size_ = shot_size_.larger(q3_size_of(a.missile.model));
    }
  }
  blue_mine_read_ = q3_read_thing(r, "models/weaphits/proxmineb.md3", blue_mine_);
  if (blue_mine_read_) shot_size_ = shot_size_.larger(q3_size_of(blue_mine_.model));
  plasma_ = q3_material_of(r, "sprites/plasma1");
  static constexpr const char* kMarkNames[kMarkCount] = {
      "disconnected", "sprites/balloon3", "medal_impressive", "medal_excellent", "medal_gauntlet",
      "medal_defend", "medal_assist",     "medal_capture",    "sprites/foe"};
  for (size_t m = 0; m < kMarkCount; ++m) marks_[m] = q3_material_of(r, kMarkNames[m]);
  shot_size_ = shot_size_.larger({1, 4, 6});
  shells_.quad = q3_material_of(r, "powerups/quad");
  shells_.red_quad = q3_material_of(r, "powerups/blueflag");
  shells_.quad_weapon = q3_material_of(r, "powerups/quadWeapon");
  shells_.suit = q3_material_of(r, "powerups/battleSuit");
  shells_.suit_weapon = q3_material_of(r, "powerups/battleWeapon");
  shells_.unseen = q3_material_of(r, "powerups/invisibility");
  shells_.regen = q3_material_of(r, "powerups/regen");
  shells_.hologram = q3_material_of(r, "powerups/blueflag");  // r_respawns

  // The figures opened meanwhile, in the order the match names them.
  for (Opening& o : opening) {
    std::optional<cc::Q3FigureFiles> files = o.files.get();
    if (!files) continue;
    Figure fig;
    fig.key = std::move(o.key);
    fig.files = std::move(*files);
    fig.look = ca::q3_figure_look(*r.scene, *r.book, *r.pictures, fig.files);
    fig.size = q3_size_of(fig.files.legs);
    fig.size += q3_size_of(fig.files.torso);
    if (!lent_) {
      const cc::Q3FigureAsk ask = cc::q3_figure_ask_of(fig.key);
      const std::string head = ask.head_model.empty() ? ask.model : ask.head_model;
      fig.head =
          moved_figures_.read(r, fig.files, fig.look, "models/players/" + head + "/head.md3");
    }
    fig.size += q3_size_of(fig.head != nullptr ? fig.head->model : fig.files.head);
    figure_size_ = figure_size_.larger(fig.size);
    figures_.push_back(std::move(fig));
  }
  // What a frame may stand by its model alone: every model the match numbers that is a file.
  props_.resize(lent_ ? 0 : std::min(r.models.size(), kPropNumbers));
  for (size_t n = 1; n < props_.size(); ++n) {
    const std::string& name = r.models[n];
    if (name.empty() || name[0] == '*') continue;
    auto thing = std::make_unique<Thing>();
    // The grapple's hook is ours where our things are worn.
    const bool ours = name == ge::classic::kQ2HookFiles.hook &&
                      q3_read_own_thing(r, "shot_hook", Q3OwnPlace::shot, *thing);
    if (!ours && !q3_read_any_thing(r, name, *thing)) continue;
    prop_size_ = prop_size_.larger(q3_size_of(thing->model));
    // Another game's may fly as a shot: Quake II's hook (classic remix).
    if (!name.ends_with(".md3")) shot_size_ = shot_size_.larger(q3_size_of(thing->model));
    props_[n] = std::move(thing);
  }
  // With no figure read the items, the shots and the viewer's own weapon are drawn all the same.
  effects_.read(r);
  worn_effects_.read(r, worn_);
  if (!lent_) {
    bases_.read(r);
    looks_.read(r);
    wound_hole_ = q3_material_of(r, "gfx/damage/bullet_mrk");
    wound_stain_ = q3_material_of(r, "bloodMark");
    fallen_.read(r);
  }
  for (Figure& fig : figures_) {
    const cc::Q3FigureAsk ask = cc::q3_figure_ask_of(fig.key);
    fig.fallen = fallen_.add_look(fig.files, fig.look, ask.model, ask.head_model);
  }

  // A figure may be drawn twice over (a shell, or a second view's level of detail).
  Size all = figure_size_;
  all += arm_size_;
  all = all.times(2 * kFigureRoom);
  all += arm_size_.times(3);  // the viewer's own weapon and its shells
  all += item_size_.times(kItemRoom);
  all += shot_size_.times(kShotRoom);
  all += prop_size_.times(kPropRoom);
  all += effects_.room();
  all += worn_effects_.room();
  all += bases_.room();
  all += looks_.room();
  all += Size{2, uint32_t(4 * kMostWounds), uint32_t(6 * kMostWounds)};  // a hole and a stain each
  all += Q3Fallen::room(figure_size_);
  room_.meshes = all.meshes;
  room_.vertices = all.vertices;
  room_.indices = all.indices;
  room_.lights = uint32_t(ba::kMostMovingLights);
  room_.casts = true;  // cg_shadows 2
  return true;
}

const Figure* Q3Things::figure_of(const FxFrame& fx, int32_t client) {
  if (figures_.empty()) return nullptr;
  if (client >= 0 && size_t(client) < fx.q3_figures.size()) {
    // A whole figure's line, or a body's name with its skin beside it.
    const std::string& name = fx.q3_figures[size_t(client)];
    std::string key;
    if (name.find('/') != std::string::npos) {
      key = cc::q3_figure_key(cc::q3_figure_ask_of(name));
    } else {
      cc::Q3FigureAsk ask;
      ask.model = name;
      if (size_t(client) < fx.q3_skins.size() && !fx.q3_skins[size_t(client)].empty())
        ask.skin = ask.head_skin = fx.q3_skins[size_t(client)];
      key = cc::q3_figure_key(ask);
    }
    for (const Figure& f : figures_) {
      if (f.key == key) return &f;
    }
  }
  stood_in_ = true;
  return &figures_[0];
}

bool Q3Things::fits(const Size& more) const {
  const ba::MeshRoom now = list_.room();
  return now.meshes + more.meshes <= room_.meshes &&
         now.vertices + more.vertices <= room_.vertices &&
         now.indices + more.indices <= room_.indices;
}

void Q3Things::light(const Vec3f& at, float reach, float r, float g, float b) {
  if (lights_.size() >= ba::kMostMovingLights || !(reach > 0)) return;
  ba::MovingLight l;
  l.origin[0] = at.x;
  l.origin[1] = at.y;
  l.origin[2] = at.z;
  l.radius = reach;
  l.colour[0] = r;
  l.colour[1] = g;
  l.colour[2] = b;
  lights_.push_back(l);
}

void Q3Things::collect_worn_lights(const FxFrame& fx) {
  for (const effects::Light& l : fx.lights) {
    // Its level is its reach's; how the reach lights the map is this renderer's own.
    const double most = std::max({l.colour[0], l.colour[1], l.colour[2]});
    if (!(most > 0)) continue;
    const Vec3f at = {float(l.pos[0] / ge::bsp::kUnitM), float(l.pos[2] / ge::bsp::kUnitM),
                      float(l.pos[1] / ge::bsp::kUnitM)};
    light(at, float(l.radius / ge::bsp::kUnitM), float(l.colour[0] / most),
          float(l.colour[1] / most), float(l.colour[2] / most));
  }
}

// The frame's lights in the order its entities stand in: for each, the light the scene says it
// carries, then what the game casts round it; the lights no entity carries (a burst's) last.
void Q3Things::collect_lights(const Q3Scene& scene, std::span<const size_t> order) {
  const auto carried = [&](int32_t entity) {
    for (const Q3SceneLight& l : scene.lights) {
      if (l.entity == entity) light(l.origin, l.reach, l.colour[0], l.colour[1], l.colour[2]);
    }
  };
  const size_t figures = scene.figures.size(), items = scene.items.size();
  for (const size_t at : order) {
    if (at < figures) {
      const Q3SceneFigure& fig = scene.figures[at];
      carried(fig.entity);
      const float reach = kCarriedReach + flicker(scene.time_ms, fig.entity);
      if ((fig.powers & 1 << gc::kQ3PowerQuad) != 0) light(fig.origin, reach, 0.2f, 0.2f, 1);
      if ((fig.powers & 1 << gc::kQ3PowerRedFlag) != 0) light(fig.origin, reach, 1, 0.2f, 0.2f);
      if ((fig.powers & 1 << gc::kQ3PowerBlueFlag) != 0) light(fig.origin, reach, 0.2f, 0.2f, 1);
      if ((fig.powers & 1 << gc::kQ3PowerNeutralFlag) != 0) light(fig.origin, reach, 1, 1, 1);
      // The muzzle's light, for as long as the flash shows.
      if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.flash_ms)) {
        const std::array<float, 3> c = flash_colour(scene.wear, fig.weapon);
        const ge::shooter::ViewAxes way =
            ge::shooter::angle_vectors({fig.pose.view[0], fig.pose.view[1], 0});
        Vec3f muzzle = fig.origin + way.forward * kMuzzleAhead;
        muzzle.z += kMuzzleLift;
        light(muzzle, kFlashReach + flicker(scene.time_ms, fig.entity), c[0], c[1], c[2]);
      }
    } else if (at < figures + items) {
      carried(scene.items[at - figures].entity);
    } else {
      const Q3SceneShot& shot = scene.shots[at - figures - items];
      carried(shot.entity);
      // Its motor's light is the shared effects'; so is any of another game's worn weapon.
      const bool shared = (shared_.trails && shot.weapon == gc::kQ3RocketLauncher) ||
                          q3_worn_fx(scene.wear, shot.weapon);
      if (!shared &&
          (shot.weapon == gc::kQ3RocketLauncher || shot.weapon == gc::kQ3GrapplingHook)) {
        light(shot.origin, kCarriedReach, 1, 0.75f, 0);
      }
    }
  }
  const auto listed = [&](int32_t entity) {
    const auto is = [entity](const auto& thing) { return thing.entity == entity; };
    return std::any_of(scene.figures.begin(), scene.figures.end(), is) ||
           std::any_of(scene.items.begin(), scene.items.end(), is) ||
           std::any_of(scene.shots.begin(), scene.shots.end(), is);
  };
  for (const Q3SceneLight& l : scene.lights) {
    if (listed(l.entity)) continue;
    if (l.effect >= 0 && size_t(l.effect) < scene.effects.size()) {
      const Q3SceneEffect& e = scene.effects[size_t(l.effect)];
      if (e.kind == Q3EffectKind::burst && q3_worn_fx(scene.wear, e.weapon)) continue;
    }
    if (shared_.explosions && l.effect >= 0 && size_t(l.effect) < scene.effects.size()) {
      const Q3SceneEffect& e = scene.effects[size_t(l.effect)];
      if (e.kind == Q3EffectKind::burst && e.ball && q3_shared_blast(e.weapon)) continue;
    }
    // A burst's light fades at the pace its fireball is drawn at, so the two end together.
    const float reach = l.effect >= 0 && size_t(l.effect) < scene.effects.size()
                            ? q3_effect_light_reach(scene.effects[size_t(l.effect)],
                                                    effects_.pace(scene.effects[size_t(l.effect)]))
                            : l.reach;
    light(l.origin, reach, l.colour[0], l.colour[1], l.colour[2]);
  }
}

void Q3Things::add_held(const ThingsFrame& f, const Q3SceneFigure& fig,
                        const ca::Q3FigureOnFrame& on, const mo::TagPose& torso,
                        const cc::Q3Model& torso_model, int torso_before, int torso_frame,
                        float torso_back, Remembered& memory, int32_t now_ms) {
  if (fig.weapon <= gc::kQ3WeaponNone || fig.weapon >= gc::kQ3TeamArenaWeaponCount) return;
  const Arm& arm = arms_[size_t(fig.weapon)];
  // The barrel's clock runs whether it is drawn or not.
  const float roll = q3_barrel_angle(memory.barrel, now_ms, fig.firing);
  if (arm.item == 0 || torso_model.levels.empty()) return;
  mo::TagPose hand;
  if (!mo::tag_between(torso_model.levels[0], "tag_weapon", torso_before, torso_frame,
                       1 - torso_back, &hand)) {
    return;
  }
  const bool unseen = (fig.powers & 1 << gc::kQ3PowerInvisibility) != 0;
  const int32_t over[2] = {
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0 ? shells_.suit_weapon : -1,
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerQuad) != 0 ? shells_.quad_weapon : -1,
  };
  const auto add = [&](ca::Q3ModelOnFrame part) {
    part.shown = on.shown;
    part.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    if (unseen) {
      part.material = shells_.unseen;
      ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
      return;
    }
    ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
    for (const int32_t shell : over) {
      if (shell < 0) continue;
      part.material = shell;
      ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
    }
  };
  // Another game's weapon in the slot: the model it lies on a map as, its middle in the hand;
  // its shots start from its far end (the viewer's own from under the eye, as below).
  if (const Q3WornArm* worn = worn_arm(fig.weapon); worn != nullptr && worn->has_held) {
    const mo::Frame& rest = worn->held.model.levels[0].frames[0];
    const mo::TagPose grip = mo::hung_on(torso, hand);
    ca::Q3ModelOnFrame held;
    held.model = &worn->held.model;
    held.look = &worn->held.look;
    held.place = grip;
    for (size_t a = 0; a < 3 && !worn->gripped; ++a) {
      const float middle = (rest.min[a] + rest.max[a]) * 0.5f;
      for (size_t k = 0; k < 3; ++k) held.place.origin[k] -= grip.axis[a][k] * middle;
    }
    add(held);
    const float reach = worn->gripped ? rest.max[0] : (rest.max[0] - rest.min[0]) * 0.5f;
    const Vec3f at = Vec3f{grip.origin[0], grip.origin[1], grip.origin[2]} +
                     Vec3f{grip.axis[0][0], grip.axis[0][1], grip.axis[0][2]} * reach;
    if (!fig.own) effects_.muzzle(fig.client, {at.x, at.y, at.z});
    if (fig.own) {
      const ge::shooter::ViewAxes aim =
          ge::shooter::angle_vectors({fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]});
      const Vec3f under = fig.origin + Vec3f{0, 0, kOwnEye} + aim.forward * kOwnMuzzle[0] +
                          aim.right * kOwnMuzzle[1] + aim.up * kOwnMuzzle[2] + gun_shift_;
      effects_.muzzle(fig.client, {under.x, under.y, under.z});
    }
    return;
  }
  const Thing& weapon = items_[size_t(arm.item)][0];
  ca::Q3ModelOnFrame gun;
  gun.model = &weapon.model;
  gun.look = &weapon.look;
  gun.place = mo::hung_on(torso, hand);
  q3_rail_glow(fig, gun.colour);
  add(gun);

  // Where the weapon ends, for what is drawn from there (a bolt): the flash's tag, or for the
  // viewer's own, whose weapon the eye looks along, a place under the eye.
  mo::TagPose tag;
  if (fig.own) {
    const ge::shooter::ViewAxes aim =
        ge::shooter::angle_vectors({fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]});
    // ... moved with the gun the player moved (r_viewmodel_x/y/z, client/held/own_shots.hpp).
    const Vec3f under = fig.origin + Vec3f{0, 0, kOwnEye} + aim.forward * kOwnMuzzle[0] +
                        aim.right * kOwnMuzzle[1] + aim.up * kOwnMuzzle[2] + gun_shift_;
    effects_.muzzle(fig.client, {under.x, under.y, under.z});
  } else if (mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    effects_.muzzle(fig.client, mo::hung_on(gun.place, tag).origin);
  }
  if (arm.has_barrel && mo::tag_between(weapon.model.levels[0], "tag_barrel", 0, 0, 1, &tag)) {
    ca::Q3ModelOnFrame barrel;
    barrel.model = &arm.barrel.model;
    barrel.look = &arm.barrel.look;
    barrel.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, roll})));
    add(barrel);
  }
  // The flash at the muzzle: while a weapon that fires without pause does, or just after a
  // single shot.
  if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.flash_ms) && arm.has_flash &&
      mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    const float sway = (flicker(now_ms, fig.entity) - 15.5f) * (10.0f / 15.5f);
    held_solid_ = uint32_t(list_.size());
    ca::Q3ModelOnFrame flash;
    flash.model = &arm.flash.model;
    flash.look = &arm.flash.look;
    flash.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, sway})));
    flash.shown = on.shown;
    flash.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, flash, on);
  }
}

// His weapon with him as he arrives on a dry pad: built up from the grip to the muzzle
// (FxFrame::held_built_s), whole at once when he fires.
void Q3Things::add_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                              const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose,
                              float roll) {
  const size_t first = list_.size();
  held_solid_ = 0;
  draw_own_weapon(f, scene, fig, table, pose, roll);
  held_solid_ = held_solid_ > 0 ? held_solid_ - uint32_t(first) : uint32_t(list_.size() - first);
  held_first_ = uint32_t(first);
  held_count_ = uint32_t(list_.size() - first);
  held_powers_ = gc::q3_worn(fig.powers, fig.red_team);
  const double age = f.classic || f.fx == nullptr ? -1 : f.fx->held_built_s;
  own_plain_ = age >= 0 && (own_plain_ || fig.flash_ms >= 0);
  if (age < 0 || own_plain_ || list_.size() == first) return;
  constexpr float kBackM = -0.2f, kFrontM = 1.0f;  // the gun ahead of the eye
  ge::render::MorphWarp warp = ge::render::assemble_held({}, age, kBackM, kFrontM, 1.37f);
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  warp.axis[0] = view.forward.x;
  warp.axis[1] = view.forward.y;
  warp.axis[2] = view.forward.z;
  const float from[3] = {float(f.eye->eye[0]), float(f.eye->eye[1]), float(f.eye->eye[2])};
  list_.warp(first, list_.size() - first, warp, from);
}

namespace {

// How much larger than in the view's own lens the held weapon is drawn (r_viewmodel_fov).
float held_lens_k(const ThingsFrame& f) {
  constexpr double kDeg = 3.14159265358979323846 / 180;
  if (f.fx->held == nullptr) return 1;
  return float(view::gun_lens_k(*f.fx->held, double(f.eye->fov_y) * kDeg));
}

}  // namespace

// The weapon the eye looks along: its hands' tag at the eye, turned as the view is and swayed
// by the stride, the weapon on it with its barrel and, firing without pause, its flash. Seen
// by the frame's own view alone, and not drawn in a frame that looks through a portal first.
void Q3Things::draw_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                               const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose,
                               float roll) {
  if (fig.pose.dead || fig.weapon <= gc::kQ3WeaponNone ||
      fig.weapon >= gc::kQ3TeamArenaWeaponCount) {
    return;
  }
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  const Vec3f at_eye{f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]};
  const view::ViewSettings* gun_set = f.fx->held;  // the player's r_viewmodel_* (null: as made)
  if (gun_set != nullptr && !gun_set->draw) {
    // The weapon hidden: a bolt starts a little under the eye instead.
    const Vec3f under = at_eye - view.up * kHiddenBoltDrop;
    effects_.muzzle(fig.client, {under.x, under.y, under.z});
    return;
  }
  // One of ours in the slot is the window's own hand's to draw (client/held/own_held.hpp): here
  // only where its shots leave it.
  if (const Q3WornArm* ours = worn_arm(fig.weapon);
      ours != nullptr && ours->gripped && ours->has_held) {
    const Vec3f under = at_eye + view.forward * kOwnMuzzle[0] + view.right * kOwnMuzzle[1] +
                        view.up * kOwnMuzzle[2] + gun_shift_;
    const Vec3f tip = f.fx->hand_tip_drawn ? f.fx->hand_tip : under;
    effects_.muzzle(fig.client, {tip.x, tip.y, tip.z});
    tip_now_ = tip;
    tip_drawn_now_ = true;
    return;
  }
  // Another game's weapon in the slot: its own view model at the eye, as its own game draws it.
  if (const Q3WornArm* worn = worn_arm(fig.weapon); worn != nullptr && worn->has_view) {
    add_worn_view(f, scene, fig, *worn);
    return;
  }
  const CastsNone none(list_);  // what the eye looks along casts no shadow
  const Arm& arm = arms_[size_t(fig.weapon)];
  if (arm.item == 0 || !arm.has_hands || arm.hands.model.levels.empty()) return;
  // Lent, no body of his is drawn to tell where his bolt starts (add_own_weapon does): told here.
  if (lent_) {
    const Vec3f under = at_eye + view.forward * kOwnMuzzle[0] + view.right * kOwnMuzzle[1] +
                        view.up * kOwnMuzzle[2] + gun_shift_;
    effects_.muzzle(fig.client, {under.x, under.y, under.z});
  }
  Size need = arm.size;
  if (!fits(need.times(3))) return;  // itself and two shells at most
  const float floor_speed = std::sqrt(fig.pose.velocity[0] * fig.pose.velocity[0] +
                                      fig.pose.velocity[1] * fig.pose.velocity[1]);
  std::array<float, 3> sway = gc::q3_held_sway(floor_speed, fig.bob_cycle, scene.time_ms);
  // r_viewmodel_sway scales the whole swing (at 0 the weapon is still), r_viewmodel_idle the drift
  // in it that never rests (at 1 and 1, the game's own to the bit).
  if (gun_set != nullptr && (gun_set->sway != 1 || gun_set->idle != 1)) {
    const std::array<float, 3> stride = gc::q3_held_sway(floor_speed, fig.bob_cycle, 0);
    for (size_t k = 0; k < 3; ++k)
      sway[k] = float((stride[k] + (sway[k] - stride[k]) * gun_set->idle) * gun_set->sway);
  }
  // Moved where the player moved it: r_viewmodel_x/y/z (the game's cheats cg_gunX/Y/Z spell
  // them), the shift his own shots start from (with_own_shots).
  // Through its own lens (r_viewmodel_fov) it hangs as low as that lens puts it.
  const float asked = gun_set != nullptr && gun_set->fov_deg > 0 ? float(gun_set->fov_deg)
                      : lent_                                    ? q3_lent_fov(f.eye->fov_y)
                                                                 : f.eye->fov_x;
  const Vec3f eye = at_eye + gun_shift_ +
                    view.up * (gc::q3_held_drop(asked) +
                               gc::kQ3HeldLandShare *
                                   gc::q3_land_dip(fig.land_dip, scene.time_ms - fig.landed_ms));
  const mo::TagPose held = through_lens(
      place_of(eye, ge::shooter::angle_vectors(
                        {f.eye->pitch + sway[0], f.eye->yaw + sway[1], f.eye->roll + sway[2]})),
      at_eye, view, held_lens_k(f));
  mo::TagPose grip;
  // The hands follow the torso's clips; with no figure read they rest, or run as the rules they are
  // lent to step the hand.
  const Q3LentHands hands =
      table == nullptr
          ? (lent_ ? lent_hands_ : Q3LentHands{})
          : Q3LentHands{gc::q3_hands_frame(*table, pose.torso_before),
                        gc::q3_hands_frame(*table, pose.torso_frame), 1 - pose.torso_back};
  if (!mo::tag_between(arm.hands.model.levels[0], "tag_weapon", hands.before, hands.frame,
                       hands.share, &grip)) {
    return;
  }
  const bool unseen = (fig.powers & 1 << gc::kQ3PowerInvisibility) != 0;
  const int32_t over[2] = {
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0 ? shells_.suit_weapon : -1,
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerQuad) != 0 ? shells_.quad_weapon : -1,
  };
  const auto add = [&](ca::Q3ModelOnFrame part) {
    part.shown = 1;
    part.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    if (unseen) part.material = shells_.unseen;
    ca::add_q3_model(list_, f.map->light_grid, *f.look, part);
    for (const int32_t shell : over) {
      if (unseen || shell < 0) continue;
      part.material = shell;
      ca::add_q3_model(list_, f.map->light_grid, *f.look, part);
    }
  };
  const Thing& weapon = items_[size_t(arm.item)][0];
  ca::Q3ModelOnFrame gun;
  gun.model = &weapon.model;
  gun.look = &weapon.look;
  gun.place = mo::hung_on(held, grip);
  q3_rail_glow(fig, gun.colour);
  // Unseen in the modern look, the gun is the engine's glass (q3_glass_guns.hpp), standing here.
  const bool glass = (f.fx->glass_guns >> fig.weapon & 1u) != 0;
  if (glass) {
    glass_gun_.held = true;
    glass_gun_.weapon = fig.weapon;
    glass_gun_.place = q3_gun_placement(gun.place, at_eye, view);
  } else {
    add(gun);
  }
  mo::TagPose tag;
  if (mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    const mo::TagPose tip = mo::hung_on(gun.place, tag);  // his shots leave here (with_own_shots)
    tip_now_ = {tip.origin[0], tip.origin[1], tip.origin[2]};
    tip_drawn_now_ = true;
    if (shared_.beams) effects_.muzzle(fig.client, tip.origin);  // and the shared bolt
  }
  if (arm.has_barrel && mo::tag_between(weapon.model.levels[0], "tag_barrel", 0, 0, 1, &tag)) {
    ca::Q3ModelOnFrame barrel;
    barrel.model = &arm.barrel.model;
    barrel.look = &arm.barrel.look;
    barrel.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, roll})));
    if (glass)
      q3_barrel_frames(roll, glass_gun_.frame_a, glass_gun_.frame_b, glass_gun_.frame_t);
    else
      add(barrel);
  }
  // The shared muzzle fire burns on a powder gun's muzzle in place of its own flash: it is
  // handed the muzzle every frame (own_muzzle), the shot that fired with it.
  // Lent, every weapon's muzzle is, for the rules' own beams and lights.
  const bool shared_fire = shared_.muzzles && q3_shared_muzzle(fig.weapon);
  if (shared_fire || lent_) {
    if (!mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) return;
    const mo::TagPose muzzle = mo::hung_on(gun.place, tag);
    own_muzzle_.held = true;
    own_muzzle_.weapon = fig.weapon;
    own_muzzle_.fired_ms = fig.flash_ms;
    own_muzzle_.shot = fig.flash_ms < 0      ? 0
                       : fig.shot_stamp != 0 ? fig.shot_stamp
                                             : scene.time_ms - fig.flash_ms;
    for (int k = 0; k < 3; ++k) {
      own_muzzle_.at[k] = muzzle.origin[size_t(k)];
      own_muzzle_.dir[k] = muzzle.axis[0][size_t(k)];
      own_muzzle_.up[k] = muzzle.axis[2][size_t(k)];
    }
    if (shared_fire) return;
  }
  if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.flash_ms) && arm.has_flash &&
      mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    const float turn = (flicker(scene.time_ms, fig.entity) - 15.5f) * (10.0f / 15.5f);
    ca::Q3ModelOnFrame flash;
    flash.model = &arm.flash.model;
    flash.look = &arm.flash.look;
    flash.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, turn})));
    flash.shown = 1;
    flash.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    ca::add_q3_model(list_, f.map->light_grid, *f.look, flash);
  }
}

// Another game's weapon the eye looks along: its view model stood at the eye and turned as the
// view is (the player's r_viewmodel_x/y/z moving it), on the frame its own game's hand shows
// (worn_hand.hpp).
void Q3Things::add_worn_view(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                             const Q3WornArm& worn) {
  const CastsNone none(list_);
  const mo::Model& level = worn.view.model.levels[0];
  if (!fits(q3_size_of(worn.view.model).times(3))) return;
  const profiles::WeaponRow& row = *wear_->arm[size_t(fig.weapon)];
  const WornHandIn in{.weapon = fig.weapon,
                      .now_ms = scene.time_ms,
                      .flash_ms = fig.flash_ms,
                      .shot_stamp = fig.shot_stamp,
                      .firing = fig.firing,
                      .lowering = (fig.pose.torso_anim & ~gc::kQ3AnimToggle) == gc::kQ3TorsoDrop,
                      .who = static_cast<uint32_t>(fig.client)};
  const WornHandFrame hand =
      worn_hand_step(worn_hand_, q3_worn_arm_of(wear_->id, row), in, int(level.frames.size()));
  const view::ViewSettings* set = f.fx->held;
  const bool as_quake = set != nullptr && set->classic && wear_->id == "q1";
  // Drawn between frames by r_lerpmodels; Quake's jumps from frame to frame in the classic look,
  // as in its own game (its flame would slide out of the eye else).
  const bool between = !as_quake && (f.picture == nullptr || f.picture->lerp_models);
  Vec3f at_eye{f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]};
  // Quake's stands as far up the world as its own game lifts it over its status bar.
  if (as_quake) at_eye.z += static_cast<float>(set->classic_lift);
  ca::Q3ModelOnFrame gun;
  gun.model = &worn.view.model;
  gun.look = &worn.view.look;
  gun.before = hand.before;
  gun.frame = hand.frame;
  gun.back = between ? hand.back : 0;
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  gun.place = through_lens(place_of(at_eye + gun_shift_, view),
                           {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]}, view, held_lens_k(f));
  // His bolt starts at the weapon's front; Quake's own, in the classic look, at his middle under
  // the eye, so that its first link is behind the gun and it comes out over it.
  if (as_quake) {
    effects_.muzzle(fig.client, {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2] - kQuakeEyeOver});
  } else {
    mo::TagPose tip;
    tip.origin = worn.tip;
    tip = mo::hung_on(gun.place, tip);
    effects_.muzzle(fig.client, tip.origin);
    tip_now_ = {tip.origin[0], tip.origin[1], tip.origin[2]};
    tip_drawn_now_ = true;
  }
  gun.shown = 1;
  gun.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
  const bool unseen = (fig.powers & 1 << gc::kQ3PowerInvisibility) != 0;
  if (unseen) gun.material = shells_.unseen;
  ca::add_q3_model(list_, f.map->light_grid, *f.look, gun);
  const int32_t over[2] = {
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0 ? shells_.suit_weapon : -1,
      !powers_drawn_ && (fig.powers & 1 << gc::kQ3PowerQuad) != 0 ? shells_.quad_weapon : -1,
  };
  for (const int32_t shell : over) {
    if (unseen || shell < 0) continue;
    gun.material = shell;
    ca::add_q3_model(list_, f.map->light_grid, *f.look, gun);
  }
}

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
