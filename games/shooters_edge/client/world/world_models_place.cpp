// The window's models placed (world_models.hpp): the entities' models a frame draws, the worn
// pictures, items coming back, holograms, brush models, the bodies' triangles and the shadow
// casters.
//
// ge:summary The window's models placed: entities, worn pictures, brushes, bodies, shadow casters
// ge:keywords world-models place_models place_returning hologram drawn_kind worn filtered_models
// ge:keywords body_triangles shadow_casters
// ge:skill render shooter morph
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models.hpp"

#include "shooters_edge/client/effects/burning.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/read.hpp"
#include "core/output.hpp"
#include "core/quat.hpp"
#include "morph/read.hpp"
#include "render/sprite_shapes.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/figures/model_shadow.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#endif
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace mo = ge::morph;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;

using namespace detail::world_models;

namespace {

uint32_t colour_row(const sv::ClientInfo& c, const char* key, uint32_t fallback) {
  const std::string v = sv::info_value(c.userinfo, key);
  if (v.empty()) return fallback;
  int n = 0;
  for (char ch : v) {
    if (ch < '0' || ch > '9') break;
    n = n * 10 + (ch - '0');
    if (n > 99) break;
  }
  return uint32_t(std::clamp(n, 0, int(models::kColourRows) - 1));
}

// How much of entity `e` shows: the mod's `alpha` field above 0, else the map's `alpha` key.
float entity_alpha(const Listen& l, int e) {
  const float a = field_named(l, e, "alpha");
  if (a > 0) return a > 1 ? 1.0f : a;
  const std::vector<ge::quakec::EntityExtras>& x = l.server->extras;
  return size_t(e) < x.size() && x[size_t(e)].has_alpha ? x[size_t(e)].alpha : 1.0f;
}

// Its size and tint: the mod's `scale` (0: whole) and `colormod` ('0 0 0': none), else the map's
// `colormod` key.
void entity_look(const Listen& l, int e, Placed& p) {
  const float s = field_named(l, e, "scale");
  if (s > 0) p.scale = s;
  float c[3];
  if (vector_field_named(l, e, "colormod", c) && (c[0] != 0 || c[1] != 0 || c[2] != 0)) {
    for (int k = 0; k < 3; k++) p.colormod[k] = c[k] > 0 ? c[k] : 0;
    return;
  }
  const std::vector<ge::quakec::EntityExtras>& x = l.server->extras;
  if (size_t(e) < x.size() && x[size_t(e)].has_colormod)
    for (int k = 0; k < 3; k++) p.colormod[k] = x[size_t(e)].colormod[k];
}

// A 24-bit skin as the morph pass draws it: its colours as painted (no shirt or pants tinted),
// alpha under half a hole, halved while a side is over the slot's, which holds it.
gr::MorphSkin true_colour_skin(ge::assets::Image img) {
  while (img.width > int(gr::kMorphSlotSize) || img.height > int(gr::kMorphSlotSize)) {
    ge::assets::Image half;
    half.width = std::max(1, img.width / 2);
    half.height = std::max(1, img.height / 2);
    half.rgba.resize(size_t(half.width) * size_t(half.height) * 4);
    for (int y = 0; y < half.height; y++)
      for (int x = 0; x < half.width; x++)
        for (int c = 0; c < 4; c++) {
          int sum = 0;
          for (int k = 0; k < 4; k++) {
            const int sx = std::min(img.width - 1, 2 * x + (k & 1));
            const int sy = std::min(img.height - 1, 2 * y + (k >> 1));
            sum += img.rgba[(size_t(sy) * size_t(img.width) + size_t(sx)) * 4 + size_t(c)];
          }
          half.rgba[(size_t(y) * size_t(half.width) + size_t(x)) * 4 + size_t(c)] =
              uint8_t((sum + 2) / 4);
        }
    img = std::move(half);
  }
  gr::MorphSkin skin;
  stand_in_skin(skin, img);
  return skin;
}

// A skin listed, read through its forms in order: false when none reads (said once).
bool read_skin(const SearchPath& files, std::span<const uint8_t> palette, const SkinFile& f,
               gr::MorphSkin* out) {
  std::vector<uint8_t> store;
  std::string error;
  for (const std::string& path : f.paths) {
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    if (bytes.empty()) continue;
    error.clear();
    if (path.ends_with(".pcx")) {
      ge::assets::IndexedImage picture;
      if (!ge::assets::decode_pcx(bytes, path, &picture, &error)) continue;
      if (f.whole) {  // a figure's picture in its own colours (another game's in this one)
        const std::span<const uint8_t> own =
            picture.palette.size() == 768 ? std::span<const uint8_t>(picture.palette) : palette;
        *out = models::skin_of_indices(picture.indices, uint32_t(picture.width),
                                       uint32_t(picture.height), own);
        return true;
      }
      if (models::player_skin(picture, palette, out)) return true;
      error = "larger than " + std::to_string(models::kPlayerPictureWidth) + "x" +
              std::to_string(models::kPlayerPictureHeight);
      continue;
    }
    std::optional<ge::assets::Image> img = path.ends_with(".tga")
                                               ? ge::assets::decode_tga(bytes, &error)
                                               : ge::assets::decode_png(bytes);
    if (img && img->width > 0 && img->height > 0) {
      *out = true_colour_skin(std::move(*img));
      return true;
    }
    if (error.empty()) error = "not a picture this game reads";
  }
  not_drawn("skin", f.paths.empty() ? f.key : f.paths.back(), error);
  return false;
}

// What player `p` (drawn as kind `k`) carries under the visible weapons: false when he is drawn
// as he stands; else his body's kind (`body`: false for none) and his weapon's (0 none).
bool vwep_of(const WorldModels& m, const Placed& p, const ModelKind& k, bool& body,
             uint32_t& weapon) {
  const Vweps& v = m.vweps;
  if (!v.on || !v.draw || !k.player || uint32_t(p.modelindex) == v.first) return false;
  if (p.vwep <= 0 && !p.vwep_bare) return false;
  Worn worn;
  if (&drawn_kind(m, p, &worn) != &k) return false;  // a figure of a folder: its own weapon
  weapon = 0;
  body = !v.bodiless;
  const uint32_t i = p.vwep > 0 ? uint32_t(p.vwep) : 0;
  if (i == 0 || i >= v.count) return p.vwep_bare;  // past the list: as he stands
  if ((v.dashes >> i & 1u) != 0) return true;      // a weapon of none: the body alone
  if (m.kinds[v.first + i].is != ModelKind::Is::alias) return p.vwep_bare;  // not loaded
  weapon = v.first + i;
  return true;
}

// A brush model of its own file (a health or an ammo box, an exploding crate) as triangles: its
// one frame, nine floats a triangle, its own frame (m). False when it has none.
bool brush_triangles(const WorldModels& m, const ModelKind& k, std::vector<float>& out) {
  out.clear();
  if (k.first >= m.shapes.size() || m.shapes[k.first].positions.empty()) return false;
  const gr::MorphModel& box = m.shapes[k.first];
  out.reserve(box.indices.size() * 3);
  for (const uint32_t i : box.indices)
    for (size_t c = 0; c < 3; c++) out.push_back(box.positions[0][size_t(i) * 3 + c]);
  return !out.empty();
}

}  // namespace

void list_worn_pictures(WorldModels& m, std::span<const Placed> placed) {
  for (const Placed& p : placed) {
    if (p.skin_picture.empty()) continue;
    const std::string key = "picture:" + p.skin_picture;
    const auto [at, fresh] = m.player_skins.try_emplace(key, uint32_t(m.skin_files.size()));
    if (fresh) m.skin_files.push_back({key, true, {p.skin_picture}});
  }
}

const ModelKind& drawn_kind(const WorldModels& m, const Placed& p, Worn* worn) {
  if (p.fallen >= 0)  // a body: as the figure it was
    return drawn_kind(m, m.fallen.looks[size_t(p.fallen)].placed, worn);
  const ModelKind& k = m.kinds[size_t(p.modelindex)];
  *worn = {};
  if (!p.skin_picture.empty()) {  // a picture in place of its own skin, once it is listed
    const auto at = m.player_skins.find("picture:" + p.skin_picture);
    if (at != m.player_skins.end()) worn->file = at->second;
    return k;
  }
  // One figure every player is drawn as (classic remix's `cr_player`), when it was read.
  const std::string& all = m.skin_choice.figure;
  const bool forced = !all.empty() && m.figures.contains(all);
  if (k.player && p.entity > 0 && p.entity <= sh::kMaxClients) {
    const std::string_view skin = models::forced_skin(m.skin_choice, p.side, p.skin_name);
    const models::Look figure =
        models::choose_figure(m.skin_choice, forced ? std::string_view(all) : p.model_name, skin,
                              m.figures, m.player_skins, m.figure_first_skins);
    if (!figure.folder.empty()) {  // the figure they named, in its folder's picture
      if (figure.skin != gr::kOwnSkin) worn->file = figure.skin;
      return m.figure_kinds[m.figures.at(figure.folder)];
    }
    if (k.worn == ModelKind::kNone)
      worn->file = models::choose_skin(m.skin_choice, skin, m.player_skins);
    else  // our own figure: the skins/ pictures are laid out for the game's, not for it
      worn->model = k.worn;
    return k;
  }
  worn->model = k.worn;
  if ((!k.figure && k.carried.empty()) || m.figures.empty()) return k;
  if (forced && !m.figure_kinds[m.figures.at(all)].figure) {
    // Quake's figure on Quake II's players, in its own skin: its weapon is in
    // its own mesh, so the one carried is not drawn.
    static const ModelKind kNothing;
    return k.figure ? m.figure_kinds[m.figures.at(all)] : kNothing;
  }
  const models::Look look =
      models::choose_look(m.skin_choice, p.skin_name, m.figures, m.player_skins);
  if (look.folder.empty()) return k;
  if (k.figure) {
    if (look.skin == gr::kOwnSkin) return k;  // no skin of theirs listed: the server's figure
    worn->file = look.skin;
    return m.figure_kinds[m.figures.at(look.folder)];
  }
  // cl_vwep 0 (r_drawvweps): the folder's plain weapon in place of the one carried.
  auto found = m.figure_carried.end();
  if (!m.vweps.draw) found = m.figure_carried.find(look.folder + "/" + std::string(kPlainWeapon));
  if (found == m.figure_carried.end()) found = m.figure_carried.find(look.folder + "/" + k.carried);
  if (found == m.figure_carried.end()) return k;
  worn->model = m.figure_kinds[found->second].worn;
  return m.figure_kinds[found->second];
}

uint32_t worn_slot(ge::gpu::Device& d, WorldModels& m, uint32_t file) {
  if (file >= m.skin_files.size() || m.files == nullptr || m.morph.slot_count == 0)
    return gr::kNoSlot;
  WorldModels::Slots& s = m.slots;
  s.of_file.resize(m.skin_files.size(), gr::kNoSlot);
  s.failed.resize(m.skin_files.size(), false);
  s.file_in.resize(m.morph.slot_count, ~0u);
  s.used.resize(m.morph.slot_count, 0);
  if (s.of_file[file] != gr::kNoSlot) {
    s.used[s.of_file[file]] = s.frame;
    return s.of_file[file];
  }
  if (s.failed[file]) return gr::kNoSlot;
  gr::MorphSkin skin;
  if (!read_skin(*m.files, m.palette, m.skin_files[file], &skin)) {
    s.failed[file] = true;
    return gr::kNoSlot;
  }
  if (!m.skin_fullbrights) models::plain_fullbrights(skin);
  // The slot worn longest ago (one never used first); never one worn this frame.
  uint32_t slot = 0;
  for (uint32_t i = 1; i < s.used.size(); i++)
    if (s.used[i] < s.used[slot]) slot = i;
  if (s.used[slot] == s.frame && s.frame != 0) return gr::kNoSlot;
  if (s.file_in[slot] != ~0u) s.of_file[s.file_in[slot]] = gr::kNoSlot;
  gr::set_morph_slot(d, m.morph, slot, skin);
  s.file_in[slot] = file;
  s.of_file[file] = slot;
  s.used[slot] = s.frame;
  return slot;
}

void place_models(const Listen& l, std::vector<Placed>& out) {
  out.clear();
  if (!l.server) return;
  const sv::RulesCommon& s = *l.server;
  const int me = player_state(l).entity;
  const ge::console::Cvar* tp = s.cvars.find("teamplay");
  const bool teamplay = tp != nullptr && tp->on();
  const std::string mine = me > 0 && me <= sh::kMaxClients
                               ? sv::info_value(s.clients[size_t(me - 1)].userinfo, "team")
                               : std::string{};
  const int models = int(s.models.size());
  const bool qc = program_vm(l) != nullptr;
  const ClientModule* rules_module = listen_module(l);  // its rows carry Quake II's look bits
  const bool q2 = rules_module != nullptr && rules_module->q2_look_bits;
  (void)q2;  // read only by Quake II's look bits, left out of a build without it
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& ed = s.sv.edicts[size_t(e)];
    if (ed.free || ed.modelindex <= 0 || ed.modelindex >= models || e == me) continue;
    if (!model_shown(l, e)) continue;  // a taken item: its model text emptied
    Placed p;
    p.entity = e;
    p.modelindex = ed.modelindex;
    if (qc) {
      p.turns_as_q2 = true;
      p.frame = int(field_named(l, e, "frame"));
      p.skin = int(field_named(l, e, "skin"));
      p.effects = int(field_named(l, e, "effects"));
      // The weapon a player carries: the mod's `vw_index` into its visible weapons' list.
      if (e <= sh::kMaxClients && !s.vwep.empty()) p.vwep = int(field_named(l, e, "vw_index"));
    } else if (size_t(e) < s.world.entities.size()) {
      // Rules of our own (no program): their world rows carry the frame, the skin and the turn.
      // Their effects are their own game's bits, not these, so none are read.
      const sv::WorldEntity& row = s.world.entities[size_t(e)];
      p.frame = row.frame;
      p.skin = row.skin;
      p.turns = row.turns;
      if (row.carried_model > 0 && row.carried_model < models) p.carried = row.carried_model;
#if SE_BUILT_Q2
      if (q2) {  // Quake II's look bits: an item's glow, a power's shell
        const ge::classic::Q2Look look = ge::classic::q2_look(static_cast<uint32_t>(row.effects),
                                                              static_cast<uint32_t>(row.render_fx));
        p.pulse = look.pulse;
        p.spinning = look.spinning;
        p.bobs = look.bobs;
        p.full_bright = look.full_bright;
        p.bolt = look.missile == ge::classic::Q2Look::Missile::bolt;
        p.min_light = look.min_light;
        p.no_shadow = look.no_shadow;
        p.shell = look.shell;
        p.powers = ge::classic::q2_worn(static_cast<uint32_t>(row.effects));
        p.bleeds = look.bleeds;
        p.green_blood = look.green_blood;
        p.flies = look.flies;
        p.q2_anim = row.effects & 0x3c00;
        for (int c = 0; c < 3; c++) p.shell_rgb[c] = look.shell_rgb[c];
      }
#endif
    }
    p.alpha = entity_alpha(l, e);
    entity_look(l, e, p);
    p.origin = ed.origin;
    p.angles = ed.angles;
    if (e <= sh::kMaxClients) {
      const sv::ClientInfo& c = s.clients[size_t(e - 1)];
      p.top = colour_row(c, "topcolor", 0);
      p.bottom = colour_row(c, "bottomcolor", 0);
      p.skin_name = sv::info_value(c.userinfo, "skin");
#if SE_BUILT_Q2
      if (q2 && size_t(e) < s.world.entities.size() &&
          (uint32_t(s.world.entities[size_t(e)].render_fx) & ge::classic::kRfUseDisguise) != 0)
        p.skin_name = ge::classic::q2_disguised(p.skin_name);
#endif
      p.model_name = sv::info_value(c.userinfo, "model");
      p.side = models::side_of(teamplay, mine, sv::info_value(c.userinfo, "team"));
    }
    out.push_back(p);
#if SE_BUILT_Q2
    if (q2 && size_t(e) < s.world.entities.size() &&
        (s.world.entities[size_t(e)].effects & int(ge::classic::kSqPowerScreen)) != 0) {
      // A power screen that took a blow: its plate, frame 0, where its bearer stands, green.
      const auto plate =
          std::find(s.models.begin(), s.models.end(), ge::classic::kSqPowerScreenModel);
      if (plate != s.models.end()) {
        Placed w = p;
        w.entity = e + kPlateEntity;
        w.modelindex = int(plate - s.models.begin());
        w.frame = w.skin = w.carried = 0;
        w.frame_from = -1;
        w.shell = w.shell_only = true;
        w.shell_rgb[0] = w.shell_rgb[2] = 0;
        w.shell_rgb[1] = 1;
        w.pulse = false;
        out.push_back(w);
      }
    }
#endif
    if (p.carried > 0) {  // the weapon it carries: the same place and frame, its own model
      Placed w = p;
      w.entity = e + kCarriedEntity;
      w.modelindex = p.carried;
      w.skin = 0;
      w.carried = 0;
      out.push_back(w);
    }
    // What it wears (the flag on its back), the same way, out of its bearer's shell.
    const int worn =
        !qc && size_t(e) < s.world.entities.size() ? s.world.entities[size_t(e)].worn_model : 0;
    if (worn > 0 && worn < models) {
      Placed w = p;
      w.entity = e + kWornEntity;
      w.modelindex = worn;
      w.skin = w.carried = 0;
      w.shell = false;
      out.push_back(w);
    }
  }
  for (size_t i = 0; i < s.statics.size(); i++) {
    const sv::StaticEntity& st = s.statics[i];
    if (st.modelindex <= 0 || st.modelindex >= models) continue;
    Placed p;
    p.entity = -1 - int(i);
    p.modelindex = st.modelindex;
    p.frame = int(st.frame);
    p.skin = int(st.skin);
    p.alpha = st.extras.has_alpha ? st.extras.alpha : 1.0f;
    if (st.extras.has_colormod)
      for (int c = 0; c < 3; c++) p.colormod[c] = st.extras.colormod[c];
    p.scale = st.scale;
    p.origin = st.origin;
    p.angles = st.angles;
    out.push_back(p);
  }
}

void place_returning(const Listen& l, double within_s, std::vector<Returning>& out) {
  out.clear();
  if (!l.server) return;
  const sv::RulesCommon& s = *l.server;
  const int models = int(s.models.size());
  const int n = std::min(s.world.entity_count, int(s.world.entities.size()));
  for (int e = sh::kMaxClients + 1; e < n; e++) {
    const sv::WorldEntity& row = s.world.entities[size_t(e)];
    if (row.back_in < 0 || row.back_in > within_s) continue;
    if (row.back_model <= 0 || row.back_model >= models) continue;
    Returning r;
    r.in_s = row.back_in;
    Placed& p = r.item;
    p.entity = e;
    p.modelindex = row.back_model;
    p.frame = row.frame;
    p.skin = row.skin;
    p.turns = row.turns;
    p.scale = row.scale;
    p.origin = row.origin;
    p.angles = row.angles;
    out.push_back(r);
  }
}

Placed hologram_of(const Placed& item, const ge::classic::HologramLook& h) {
  Placed p = item;
  p.alpha = h.alpha;
  p.holo_blue = h.blue;
  p.holo_shell = h.shell_alpha;
  return p;
}

void place_brushes(const WorldModels& m, std::span<const Placed> placed,
                   std::span<const ba::PlacedModel> rest, bool running, double t,
                   std::vector<ba::Mover>& out) {
  out.clear();
  if ((m.kinds.empty() && rest.empty()) || m.brushes < 2) return;
  out.resize(m.brushes - 1);
  for (uint32_t k = 1; k < m.brushes; k++) {
    out[k - 1].model = k;
    out[k - 1].hidden = true;
  }
  for (const Placed& p : placed) {
    if (size_t(p.modelindex) >= m.brush_of.size()) continue;
    const uint32_t n = m.brush_of[size_t(p.modelindex)];
    if (n == 0) continue;
    ba::Mover& mv = out[n - 1];
    mv.hidden = false;
    to_world(p.origin, mv.offset);
    // Turned by its angles about the map's origin, where a rotating model is built round its
    // centre (pitch not reversed: that is the vertex-animated models' own quirk).
    const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
    if (ang[0] != 0 || ang[1] != 0 || ang[2] != 0) models::rotation_of(ang, false, mv.rotation);
#if SE_BUILT_Q2
    mv.frame = p.q2_anim < 0 ? -1 : ge::classic::q2_texture_frame(uint32_t(p.q2_anim), p.frame, t);
    // Quake's: a frame other than 0 draws the alternate cycles (a pressed or shot button's look).
    mv.alternate = p.q2_anim < 0 && p.frame != 0;
#else
    mv.frame = -1;  // no Quake II in this build: no brush model carries its animation bits
    (void)t;
#endif
  }
  for (const ba::PlacedModel& still : rest) {
    if (still.model == 0 || still.model > out.size()) continue;
    ba::Mover& mv = out[still.model - 1];
    const bool named =
        std::find(m.brush_of.begin(), m.brush_of.end(), still.model) != m.brush_of.end();
    if (!mv.hidden || (running && named)) continue;
    mv.hidden = false;
    to_world({still.origin[0], still.origin[1], still.origin[2]}, mv.offset);
    const float ang[3] = {still.pitch, still.yaw, still.roll};
    if (ang[0] != 0 || ang[1] != 0 || ang[2] != 0) models::rotation_of(ang, false, mv.rotation);
  }
}

void place_brush_models(const WorldModels& m, std::span<const Placed> placed,
                        std::span<const ba::PlacedModel> rest, std::vector<ba::PlacedModel>& out) {
  out.clear();
  for (const Placed& p : placed) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= m.brush_of.size()) continue;
    const uint32_t n = m.brush_of[size_t(p.modelindex)];
    if (n == 0) continue;
    ba::PlacedModel at;
    at.model = n;
    at.origin[0] = p.origin.x, at.origin[1] = p.origin.y, at.origin[2] = p.origin.z;
    at.pitch = p.angles.x, at.yaw = p.angles.y, at.roll = p.angles.z;
    out.push_back(at);
  }
  for (const ba::PlacedModel& still : rest)
    if (std::find(m.brush_of.begin(), m.brush_of.end(), still.model) == m.brush_of.end())
      out.push_back(still);
}

bool detail::world_models::body_pose(const WorldModels& m, const Placed& placed, const ModelKind& k,
                                     double time_s, BodyPose& pose) {
  if (k.is != ModelKind::Is::alias) return false;
  const int32_t fallen =
      placed.fallen >= 0 ? placed.fallen : fallen_of(m.fallen.bodies, placed.entity);
  if (fallen >= 0) {
    const FallenPool& pool = m.fallen.pool;
    pose = {};
    pose.shape = &m.shapes[pool.skin(fallen)];
    pose.fallen = &pool.mesh[size_t(fallen)];
    pose.a = pose.b = pose.shape->positions[pose.fallen->now.frame_a].data();
    return pose.fallen->body != 0;
  }
  if (placed.talks >= 0 && size_t(placed.talks) < m.talking.mesh.size()) {
    pose = {};
    pose.shape = &m.shapes[m.talking.first + uint32_t(placed.talks)];
    pose.a = pose.b = pose.shape->positions[m.talking.mesh[size_t(placed.talks)].now].data();
    return true;
  }
  // The model and frame as prepare_models picks them.
  const double at =
      k.synced ? time_s : time_s + double(uint32_t(placed.entity) * 2654435761u % 1000) * 1e-3;
  const uint32_t model = k.first + models::frame_in(k.skins, placed.skin, at);
  if (model >= m.shapes.size() || m.shapes[model].positions.empty()) return false;
  const gr::MorphModel& shape = m.shapes[model];
  pose = {};
  pose.shape = &shape;
  uint32_t a = 0, b = 0;
  if (placed.q2_anim > 0)
    frames_of(k, q2_cycled(placed, time_s), at, a, b, pose.f);
  else
    frames_of(k, placed, at, a, b, pose.f);
  if (m.quiet_guns) without_flash(k, a, b);
  if (!k.held_at.empty()) {  // one still model, moved with its holder's frames
    pose.held = true;
    pose.in_hand.frame_a = a;
    pose.in_hand.frame_b = b;
    pose.in_hand.blend = pose.f;
    hold_in_place(k.held_at, pose.in_hand);
    a = b = 0;
    pose.f = 0;
  }
  const auto last = uint32_t(shape.positions.size() - 1);
  pose.a = shape.positions[std::min(a, last)].data();
  pose.b = pose.f > 0 ? shape.positions[std::min(b, last)].data() : pose.a;
  return true;
}

void detail::world_models::pose_points(const WorldModels& m, const Placed& p, const BodyPose& pose,
                                       std::vector<float>& out) {
  out.resize(pose.shape->positions[0].size());
  float* put = out.data();
  const float* pa = pose.a;
  if (pose.fallen == nullptr) {
    for (size_t i = 0; i < out.size(); ++i)
      put[i] = pose.f > 0 ? pa[i] + (pose.b[i] - pa[i]) * pose.f : pa[i];
    if (!pose.held) return;
    const gr::MorphPose& h = pose.in_hand;
    const ge::core::Quat turn{h.rotation[0], h.rotation[1], h.rotation[2], h.rotation[3]};
    for (size_t i = 0; i + 2 < out.size(); i += 3) {
      const double s = h.scale;
      const ge::core::Vec3 v = ge::core::rotate(turn, {put[i] * s, put[i + 1] * s, put[i + 2] * s});
      put[i] = float(v.x + h.position[0]);
      put[i + 1] = float(v.y + h.position[1]);
      put[i + 2] = float(v.z + h.position[2]);
    }
    return;
  }
  // A fallen body (v_ragdoll) is where its bones carry it, not where its animation stands: turned
  // back from the world into the model's own frame, so it is placed as any other (shadows, wounds).
  double w[3];
  to_world(p.origin, w);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, m.alias_pitch_up, q);
  const double x = -q[0], y = -q[1], z = -q[2], s = q[3];  // the turn undone
  for (size_t i = 0; i + 2 < out.size(); i += 3) {
    double v[3];
    for (size_t c = 0; c < 3; c++) v[c] = pose.fallen->now.position[c] + pa[i + c] - w[c];
    const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                         2 * (x * v[1] - y * v[0])};
    *put++ = float(v[0] + s * t[0] + (y * t[2] - z * t[1]));
    *put++ = float(v[1] + s * t[1] + (z * t[0] - x * t[2]));
    *put++ = float(v[2] + s * t[2] + (x * t[1] - y * t[0]));
  }
}

bool body_triangles(const WorldModels& m, const Placed& p, double time_s, std::vector<float>& out,
                    bool as_torn) {
  out.clear();
  if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return false;
  Worn worn_skin;
  BodyPose pose;
  if (!body_pose(m, p, drawn_kind(m, p, &worn_skin), time_s, pose)) return false;
  // Each point posed once, then every corner's copied.
  thread_local std::vector<float> points;
  pose_points(m, p, pose, points);
  const auto corners = [&](std::span<const uint32_t> of) {
    out.resize(of.size() * 3);
    float* put = out.data();
    for (const uint32_t i : of)
      for (size_t c = 0; c < 3; c++) *put++ = points[size_t(i) * 3 + c];
  };
  if (as_torn || pose.fallen == nullptr || !pose.fallen->bare) {
    corners(pose.shape->indices);
    return !out.empty();
  }
  // The model's own triangles, one torn through shrunk to its first corner.
  const int32_t at = p.fallen >= 0 ? p.fallen : fallen_of(m.fallen.bodies, p.entity);
  corners(m.fallen.bodies.bodies[size_t(at)].makeup->tris);
  const std::vector<uint8_t>& through = pose.fallen->through;
  for (size_t t = 0; t < through.size(); t++)
    if (through[t] != 0)
      for (size_t c = 3; c < 9; c++) out[t * 9 + c] = out[t * 9 + c - 3];
  return !out.empty();
}

bool holds_flame(const WorldModels& m, const Placed& p) {
  if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return false;
  const ModelKind& k = m.kinds[size_t(p.modelindex)];
  return k.is == ModelKind::Is::alias && (p.hung || k.effect.starts_with("fire"));
}

void holder_triangles(const WorldModels& m, const Placed& p, std::vector<float>& out) {
  out.clear();
  const ModelKind& k = m.kinds[size_t(p.modelindex)];
  const uint32_t model = k.bare != ModelKind::kNone ? k.bare : k.first;
  if (model >= m.shapes.size() || m.shapes[model].positions.empty()) return;
  const std::vector<float>& at = m.shapes[model].positions[0];
  for (const uint32_t i : m.shapes[model].indices)
    for (size_t c = 0; c < 3; ++c) out.push_back(at[size_t{i} * 3 + c] * p.scale);
}

bool body_rest(const WorldModels& m, const Placed& p, double time_s, uint32_t tri, float a, float b,
               float out[3]) {
  if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return false;
  Worn worn_skin;
  const ModelKind& k = drawn_kind(m, p, &worn_skin);
  if (k.is != ModelKind::Is::alias) return false;
  const double at =
      k.synced ? time_s : time_s + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
  const uint32_t model = k.first + models::frame_in(k.skins, p.skin, at);
  if (model >= m.shapes.size()) return false;
  const gr::MorphModel& shape = m.shapes[model];
  if (shape.positions.empty() || size_t(tri) * 3 + 2 >= shape.indices.size()) return false;
  const std::vector<float>& rest = shape.positions[0];
  float c[3][3];
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) c[i][j] = rest[size_t(shape.indices[size_t(tri) * 3 + i]) * 3 + j];
  for (int j = 0; j < 3; ++j)
    out[j] = (c[0][j] + a * (c[1][j] - c[0][j]) + b * (c[2][j] - c[0][j])) * p.scale;
  return true;
}

bool held_tip(const WorldModels& m, const Placed& p, double time_s, const double forward[3],
              double tip[3]) {
  thread_local std::vector<float> body;
  if (!body_triangles(m, p, time_s, body)) return false;
  double w[3];
  to_world(p.origin, w);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, m.alias_pitch_up, q);
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  double best = -1e30;
  for (size_t i = 0; i + 2 < body.size(); i += 3) {
    const double v[3] = {body[i], body[i + 1], body[i + 2]};
    const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                         2 * (x * v[1] - y * v[0])};
    const double r[3] = {v[0] + s * t[0] + (y * t[2] - z * t[1]),
                         v[1] + s * t[1] + (z * t[0] - x * t[2]),
                         v[2] + s * t[2] + (x * t[1] - y * t[0])};
    const double d = r[0] * forward[0] + r[1] * forward[1] + r[2] * forward[2];
    if (d <= best) continue;
    best = d;
    for (int c = 0; c < 3; ++c) tip[c] = w[c] + r[c];
  }
  return best > -1e30;
}

std::span<const Placed> filtered_models(const WorldModels& m, const ModelFilters& f,
                                        std::span<const Placed> placed, std::vector<Placed>& kept) {
  static_assert(effects::kTrailGib == 4, "model_filters.cpp names the bleeding flag by its value");
  bool carry = false;
  if (m.vweps.on && m.vweps.draw)
    for (const Placed& p : placed) carry = carry || p.vwep > 0 || p.vwep_bare;
  if (!f.any() && !carry) return placed;
  kept.clear();
  for (const Placed& p : placed) {
    const bool known = p.modelindex >= 0 && size_t(p.modelindex) < m.kinds.size();
    if (!known) {
      kept.push_back(p);
      continue;
    }
    if (p.fallen >= 0 && size_t(p.fallen) < m.fallen.bodies.bodies.size()) {  // limp (v_ragdoll)
      const Fallen& b = m.fallen.bodies.bodies[size_t(p.fallen)];
      if (!fallen_hidden(f, b.burst, m.fallen.bodies.t - b.born_t)) kept.push_back(p);
      continue;
    }
    const ModelKind& k = m.kinds[size_t(p.modelindex)];
    const bool flame = k.bare != ModelKind::kNone || k.effect.starts_with("fire");
    const uint32_t flags = k.flags | (p.bleeds ? effects::kTrailGib : 0u);  // Quake II's pieces
    if (hidden_by(f, flags, k.resting, p.frame, flame)) continue;
    bool body = true;
    uint32_t weapon = 0;
    if (!carry || !vwep_of(m, p, k, body, weapon)) {
      kept.push_back(p);
      continue;
    }
    if (body) {  // the list's body, without the gun the figure holds
      kept.push_back(p);
      kept.back().modelindex = int(m.vweps.first);
    }
    // The weapon on the body's frame, in its own skin and colours; never on your own body in your
    // eyes (v_body), where the held weapon is the one drawn.
    if (weapon != 0 && !p.cut) {
      Placed w = p;
      w.entity = p.entity + kCarriedEntity;
      w.modelindex = int(weapon);
      w.skin = 0;
      w.top = models::kShirtRow;
      w.bottom = models::kPantsRow;
      w.skin_name.clear();
      w.model_name.clear();
      w.side = models::Side::none;
      w.vwep = 0;
      w.vwep_bare = false;
      kept.push_back(std::move(w));
    }
  }
  return kept;
}

void placed_in_world(const WorldModels& m, const Placed& p, bool alias, std::span<const float> body,
                     std::vector<float>& out) {
  double w[3];
  to_world(p.origin, w);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, alias && m.alias_pitch_up, q);
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  const size_t points = body.size() / 3, first = out.size();
  out.resize(first + points * 3);
  float* put = out.data() + first;
  for (size_t i = 0; i < points * 3; i += 3) {
    const double v[3] = {body[i], body[i + 1], body[i + 2]};
    const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                         2 * (x * v[1] - y * v[0])};
    *put++ = float(w[0] + v[0] + s * t[0] + (y * t[2] - z * t[1]));
    *put++ = float(w[1] + v[1] + s * t[1] + (z * t[0] - x * t[2]));
    *put++ = float(w[2] + v[2] + s * t[2] + (x * t[1] - y * t[0]));
  }
}

void player_bodies(const WorldModels& m, std::span<const Placed> placed, double time_s,
                   std::vector<float>& out, std::vector<ge::render::XrayBody>& bodies) {
  std::vector<float> body;
  for (const Placed& p : placed) {
    if (p.entity <= 0 || p.entity > sh::kMaxClients || size_t(p.modelindex) >= m.kinds.size())
      continue;
    Worn worn_skin;
    const ModelKind& k = drawn_kind(m, p, &worn_skin);
    if (k.is != ModelKind::Is::alias || !(k.player || k.figure)) continue;
    if (p.warp.shown <= 0 || p.alpha <= 0) continue;  // not in the world this frame
    if (!body_triangles(m, p, time_s, body, true)) continue;
    const size_t first = out.size();
    placed_in_world(m, p, true, body, out);
    bodies.push_back({uint32_t(first / 9), uint32_t((out.size() - first) / 9)});
  }
}

void shadow_casters(const WorldModels& m, std::span<const Placed> placed, const Placed* self,
                    const gr::FrameView& view, std::vector<float>& out,
                    std::vector<ge::bsp::app::CasterBox>& boxes) {
  out.clear();
  boxes.clear();
  std::vector<float> body;
  const auto cast = [&](const Placed& p) {
    if (size_t(p.modelindex) >= m.kinds.size()) return;
    Worn worn_skin;
    const ModelKind& k = drawn_kind(m, p, &worn_skin);
    const bool brush = k.is == ModelKind::Is::brush;
    if ((k.is != ModelKind::Is::alias && !brush) || k.effect.starts_with("fire")) return;
    // Half ash: its shadow would be whole. One built from pieces is seen whole early, as specks.
    if (p.warp.shown < (p.warp.flakes > 0 ? 0.6f : 1.0f)) return;
    if (p.alpha < 0.5f) return;  // mostly see-through: a whole shadow would give it away
    if (p.hung) return;          // a lamp round its own light: it would black the room out
    if (p.cut) return;           // the own body seen from his eyes: the whole self casts
    double w[3];
    to_world(p.origin, w);
    const double dx = w[0] - view.eye[0], dy = w[1] - view.eye[1], dz = w[2] - view.eye[2];
    if (dx * dx + dy * dy + dz * dz > kCasterReachM * kCasterReachM) return;
    if (brush ? !brush_triangles(m, k, body) : !body_triangles(m, p, view.time_s, body, true))
      return;
    // Turned as it is drawn (an item spinning where it lies), so its shadow turns with it.
    Placed turned = p;
    float ang[3];
    drawn_angles(k, p, view.time_s, ang);
    turned.angles = {ang[0], ang[1], ang[2]};
    const size_t first = out.size();
    placed_in_world(m, turned, !brush, body, out);
    ge::bsp::app::CasterBox box{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    for (size_t i = first; i < out.size(); i += 3)
      for (int a = 0; a < 3; ++a) {
        box.lo[a] = std::min(box.lo[a], out[i + size_t(a)]);
        box.hi[a] = std::max(box.hi[a], out[i + size_t(a)]);
      }
    box.first = uint32_t(first / 3);
    box.count = uint32_t((out.size() - first) / 3);
    if (out.size() > first) boxes.push_back(box);
  };
  for (const Placed& p : placed) cast(p);
  if (self != nullptr) cast(*self);
}

Placed own_body_figure(const Placed& self, const OwnBodyCut& cut) {
  Placed p = self;
  p.angles = {0, cut.yaw_deg, 0};  // upright, facing the look: the eye turns, the body follows it
  p.carried = 0;  // what he carries is the held weapon's to show (world_models: no gun, no vwep)
  p.cut = true;
  p.cut_y = static_cast<float>(cut.cut_y);
  return p;
}

}  // namespace shooters_edge::client
