// Quake III Arena's things drawn under another game's rules (`cr_items q3`): the rules' placed
// models sorted into the scene the drawer reads (q3_lent_scene.hpp), and that scene's items,
// missiles and held weapon drawn as Quake III Arena draws its own. The rules' own things stay
// theirs: the figures, the dead, the lights and the blasts.
//
// ge:summary A frame of Quake III's items, missiles and held weapon under other games' rules
// ge:keywords q3 lent-things cr_items remix lent_frame draws_model draws_hand
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_lent_test.cpp
#include "shooters_edge/classic/enhance/hologram.hpp"
#include "shooters_edge/games/q3/client/q3_things_internal.hpp"

namespace shooters_edge::client::detail::q3_things {

bool Q3Things::draws_model(int modelindex) const {
  if (!lent_ || modelindex <= 0 || size_t(modelindex) >= lends_.rows.size()) return false;
  const Q3LentTable::Row& row = lends_.rows[size_t(modelindex)];
  if (row.item > 0) return item_read_[size_t(row.item)][0];
  if (row.shot == gc::kQ3PlasmaGun) return plasma_ >= 0;
  return row.shot > 0 && missile_read_[size_t(row.shot)];
}

bool Q3Things::draws_missile(int modelindex) const {
  return draws_model(modelindex) && lends_.rows[size_t(modelindex)].shot > 0;
}

bool Q3Things::draws_hand(std::string_view model) const {
  if (!lent_) return false;
  const int32_t weapon = q3_lent_weapon(model);
  if (weapon <= 0 || weapon >= gc::kQ3TeamArenaWeaponCount) return false;
  const Arm& arm = arms_[size_t(weapon)];
  return arm.item > 0 && arm.has_hands && !arm.hands.model.levels.empty();
}

ThingsDrawn Q3Things::lent_frame(const ThingsFrame& f) {
  if (f.fx == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
  const auto time_ms = int32_t(double(f.eye->seconds) * 1000.0);
  if (time_ms != now_ms_) before_ms_ = now_ms_, now_ms_ = time_ms;
  Vec3f feet = {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2] - kQ3LentEye};
  q3_lent_scene(lent_state_, lends_, *f.fx, time_ms, feet, {f.eye->pitch, f.eye->yaw, f.eye->roll},
                lent_scene_, holograms_at_);
  lent_hands_ = q3_lent_hands(f.fx->lent_hand);
  gun_shift_ = gun_shift_of(f);
  shared_ = q3_shared_fx(f.picture, f.classic);
  holograms_ = f.picture != nullptr && f.picture->ce.respawns && !f.classic;
  powers_drawn_ = f.picture != nullptr && f.picture->ce.powerups && !f.classic;
  list_.lights = {};  // the rules' blasts and flashes are the frame's own lights
  list_.fogs = {};
  if (f.classic) list_.fogs = f.map->fogs;
  list_.casts = false;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  effects_.begin(lent_scene_);
  for (const Q3SceneFigure& fig : lent_scene_.figures) {
    const float roll = q3_barrel_angle(memory_[fig.entity].barrel, time_ms, fig.firing);
    add_own_weapon(f, lent_scene_, fig, nullptr, {}, roll);
  }
  for (const Q3SceneItem& item : lent_scene_.items) add_item(f, lent_scene_, item);
  // The items coming back (r_respawns), as the rules say how far each has come: in the blue shell,
  // the item itself under it over the last of the way.
  for (const size_t n : holograms_at_) {
    const Placed& p = f.fx->models[n];
    Q3SceneItem item;
    item.entity = p.entity;
    item.item = lends_.rows[size_t(p.modelindex)].item;
    item.origin = p.origin;
    item.angles = p.angles;
    if (shells_.hologram >= 0) add_item(f, lent_scene_, item, shells_.hologram);
    if (p.holo_blue < 0.5f) add_item(f, lent_scene_, item);
  }
  for (const Q3SceneShot& shot : lent_scene_.shots) add_shot(f, lent_scene_, shot);
  collect_lights(lent_scene_, {});  // what its shots left burns with a light of its own
  // The smoke behind a missile, the brass and the smoke at a muzzle where the shared effects
  // throw none.
  effects_.add(f, lent_scene_, eyes_, list_, room_);
  casters_.insert(casters_.end(), thing_casters_.begin(), thing_casters_.end());
  ThingsDrawn drawn{list_.placed(), lights_, casters_, touches_, strikes_, false};
  drawn.held_first = held_first_, drawn.held_count = held_count_;
  drawn.held_powers = held_powers_, drawn.held_solid = held_solid_;
  return drawn;
}

}  // namespace shooters_edge::client::detail::q3_things
