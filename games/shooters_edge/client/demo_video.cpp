// A recorded game turned into a video (demo_video.hpp).
//
// ge:summary demo_video's run: the frame clock over the demo, the world drawn, the sound rendered
// ge:keywords demo-video export frame-clock placed statics readback sound voice clip gif
// ge:skill shooter replay render
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demo_video.hpp"

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/death_view.hpp"
#include "shooters_edge/client/entity_debug.hpp"
#include "shooters_edge/client/game_screen.hpp"
#include "shooters_edge/client/hud_overlays.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <system_error>
#include <vector>

#include "audio/synth.hpp"
#include "audio/voice.hpp"
#include "brush/map.hpp"
#include "camera/first_person.hpp"
#include "capture/av_export.hpp"
#include "core/output.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/demo_caption.hpp"
#include "shooters_edge/client/demo_highlights.hpp"
#include "shooters_edge/client/demo_scan.hpp"
#include "shooters_edge/client/demo_sound.hpp"
#include "shooters_edge/client/demo_voice.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/map_load.hpp"
#include "shooters_edge/client/own_missiles.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/q2/defs/q2_hook.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_look.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace se = shooters_edge::hud;

constexpr double kGunFlashS = 0.1;  // a gun's flash lights the room this long (demo seconds)
constexpr int kMuzzleFlashBit = 2;  // the entity's muzzle-flash effect bit

const char* format_name(DemoFormat f) {
  return f == DemoFormat::single      ? "single"
         : f == DemoFormat::client    ? "client"
         : f == DemoFormat::multiview ? "multiview"
         : f == DemoFormat::q3        ? "q3"
         : f == DemoFormat::gen3      ? "gen3"
                                      : "q2";
}

// The entity the listener's own sounds come from: the view entity, or the recording player's.
int listener_of(const DemoState& s) {
  return s.format == DemoFormat::single ? s.view_entity : s.player + 1;
}

bool ends_with(std::string_view s, std::string_view tail) {
  return s.size() >= tail.size() && s.substr(s.size() - tail.size()) == tail;
}

// `bytes` into `path`. False with the reason.
bool write_file(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error) {
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (f == nullptr) {
    error = "Can't write " + path + ". Check that the folder exists and is writable.";
    return false;
  }
  const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
  if (std::fclose(f) != 0 || !ok) {
    error = "Writing " + path + " failed part way. Check that the disk has room.";
    return false;
  }
  return true;
}

// The words' type: classic-enhance's copy of the packs' glyph sheet in the packs' cache, else
// the packs' own as `game`'s client row reads it; `from` says which ("charset" with neither:
// `glyphs` left empty).
void caption_type(const SearchPath& files, const GameAdapter& game, ge::ui::Image& glyphs,
                  std::string& from) {
  if (!content_packs(files).empty()) {
    const std::filesystem::path cache = content_cache(files);
    // The enhanced sheet (upscaled, still 16 x 16 cells) first, then the cache's original.
    if (!cache.empty() &&
        (caption_glyphs_from_png(cache / "pictures" / "enhanced" / "conchars.png", &glyphs) ||
         caption_glyphs_from_png(cache / "pictures" / "conchars.png", &glyphs))) {
      from = "cache";
      return;
    }
  }
  const CaptionFind find = [&files](std::string_view p, std::vector<uint8_t>& store) {
    return find_file(files, p, store);
  };
  // The game's own sheet off its packs, where its client row reads one (caption_glyphs.hpp).
  const ClientModule* m = game.game != nullptr ? client_module(game.game->id) : nullptr;
  std::string why;
  from = m != nullptr && m->caption_glyphs != nullptr && m->caption_glyphs(find, &glyphs, &why)
             ? "packs"
             : "charset";
}

// A Quake II entity's look bits (q2_look.hpp) onto its placing; its effect bits are the
// Quake II's own, so none of them reaches the effects that read Quake's.
void q2_placed(const DemoEntity& e, Placed& p) {
#if SE_BUILT_Q2
  const ge::classic::Q2Look look =
      ge::classic::q2_look(static_cast<uint32_t>(e.effects), static_cast<uint32_t>(e.render_fx));
  p.effects = 0;
  p.turns = look.turns;
  p.spinning = look.spinning;
  p.bobs = look.bobs;
  p.full_bright = look.full_bright;
  p.bolt = look.missile == ge::classic::Q2Look::Missile::bolt;
  p.min_light = look.min_light;
  p.no_shadow = look.no_shadow;
  p.alpha *= look.alpha;
  p.pulse = look.pulse;
  p.shell = look.shell;
  p.bleeds = look.bleeds;
  p.green_blood = look.green_blood;
  p.flies = look.flies;
  p.q2_anim = e.effects &
              0x3c00;  // its frames cycled by the picture's clock (ge::classic::q2_texture_frame)
  for (int c = 0; c < 3; c++) p.shell_rgb[c] = look.shell_rgb[c];
#else
  (void)e, (void)p;
#endif
}

// Quake II's model 255 (`kQ2OwnLook`): the player's own figure (`EffectModel::figure_q2`) in the
// look his slot names (the skin's low byte), or its folder's disguise; -1 for any other model.
// `carried`: the weapon he carries (his second model 255: the skin's high byte, its place among the
// list's carried names from 1), else 0.
int q2_own_look(const DemoState& s, const DemoEntity& e, Placed& p, int* carried) {
#if SE_BUILT_Q2
  *carried = 0;
  if (e.model != kQ2OwnLook) return -1;
  const int listed = static_cast<int>(s.models.size());
  const size_t slot = static_cast<size_t>(e.skin & 0xff);
  p.modelindex = effect_model(listed, EffectModel::figure_q2);
  p.skin = 0;
  p.skin_name = slot < s.looks.size() ? s.looks[slot] : std::string();
  if ((static_cast<uint32_t>(e.render_fx) & ge::classic::kRfUseDisguise) != 0)
    p.skin_name = ge::classic::q2_disguised(p.skin_name);
  if (e.more[0] == kQ2OwnLook) {
    const int place = (e.skin >> 8) & 0xff;
    for (int i = 1, seen = 0; i < listed && place > 0; i++)
      if (!s.models[size_t(i)].empty() && s.models[size_t(i)][0] == '#' && ++seen == place) {
        *carried = i;
        break;
      }
  }
  return p.modelindex;
#else
  (void)s, (void)e, (void)p;
  *carried = 0;
  return -1;
#endif
}

}  // namespace

void demo_placed(const DemoState& s, std::vector<Placed>& out, bool draw_own, float own_alpha) {
  out.clear();
  const int models = static_cast<int>(s.models.size());
  const int listener = listener_of(s);
  const int me = draw_own ? -1 : listener;
  const bool q2 = s.format == DemoFormat::q2;
  const auto put = [&](int entity, const DemoEntity& e) {
    if (e.model <= 0 || (e.model >= models && !(q2 && e.model == kQ2OwnLook))) return;
    if (q2 && (e.render_fx & kBeamRender) != 0) return;  // a laser (scene_lasers): no model
    if (e.own_drawn) return;  // the game's own scene draws it (a Quake III item)
    if (entity_hidden(hidden_entities(), entity,
                      e.model < models ? s.models[static_cast<size_t>(e.model)] : std::string()))
      return;  // a recipe's enthide (entity_debug.hpp)
    if (entity != listener && encloses_eye(e.origin, s.eye))
      return;  // a figure the eye stands in (a match mod's marker at a spawn): inside out, no shape
    Placed p;
    p.entity = entity;
    p.modelindex = e.model;
    p.frame = e.frame;
    p.skin = e.skin;
    p.effects = e.effects;
    p.alpha = e.alpha;
    p.turns_as_q2 = !q2;  // Quake II's items on other rules turn as its own do
    if (s.format == DemoFormat::q2) {
      q2_placed(e, p);
#if SE_BUILT_Q2
      if (q2_extended(s.protocol)) {  // a picture of the server's list worn as its skin
        p.skin_picture =
            ge::classic::q2_custom_skin(static_cast<uint32_t>(e.render_fx), e.skin, s.images);
        if (!p.skin_picture.empty()) p.skin = 0;
      }
      p.infra_red = ge::classic::q2_infra_red(s.rdflags, static_cast<uint32_t>(e.render_fx),
                                              p.shell, p.full_bright);
#endif
    }
    p.scale = e.scale;
    for (int c = 0; c < 3; c++) p.colormod[c] = e.colormod[c];
    p.origin = e.origin;
    p.angles = e.angles;
    if (entity == listener) p.alpha *= own_alpha;  // cam_chase's fade near a wall
    int carried = 0;
    if (q2) q2_own_look(s, e, p, &carried);
    out.push_back(p);
    if (!q2) return;
    // Quake II's other models at its place on its frame: the weapon a player carries (in his
    // figure's folder), any other one plain.
    for (int k = 0; k < 3; k++) {
      const int more = k == 0 && e.more[0] == kQ2OwnLook ? carried : e.more[k];
      if (more <= 0 || more >= models) continue;
      Placed w = p;
      w.entity = entity + (k == 0 ? kCarriedEntity : kPlateEntity << k);
      w.modelindex = more;
      w.skin = w.carried = 0;
      w.shell = w.shell && more == carried;
      out.push_back(w);
    }
  };
  int player_model = -1;  // the standard figure's place on the list (a body drawn as eyes: none)
  for (size_t i = 1; i < s.models.size(); i++)
    if (s.models[i] == kPlayerModel) player_model = static_cast<int>(i);
  for (size_t n = 1; n < s.entities.size(); n++) {
    if (static_cast<int>(n) == me || !s.entities[n].present) continue;
    if (s.format != DemoFormat::single && n <= s.players.size()) continue;  // players: below
    put(static_cast<int>(n), s.entities[n]);
    // A single-player demo's players are its first entities, in their slots' colours.
    if (s.format == DemoFormat::single && n <= static_cast<size_t>(s.max_clients) &&
        n <= s.top.size() && !out.empty() && out.back().entity == static_cast<int>(n)) {
      out.back().top = static_cast<uint32_t>(s.top[n - 1]);
      out.back().bottom = static_cast<uint32_t>(s.bottom[n - 1]);
    }
  }
  // The player's own missiles the prediction threw ahead of the server (own_missiles.hpp).
  for (size_t k = 0; k < s.own_missiles.size() && k < s.own_missile_ids.size(); k++)
    put(kOwnMissileEntity + s.own_missile_ids[k], s.own_missiles[k]);
  if (s.format != DemoFormat::single) {
    bool teamplay = false;
    for (const auto& [key, value] : s.serverinfo)
      if (key == "teamplay") teamplay = !value.empty() && value != "0";
    const std::string mine =
        s.player >= 0 && size_t(s.player) < s.teams.size() ? s.teams[size_t(s.player)] : "";
    for (size_t k = 0; k < s.players.size(); k++)
      if ((draw_own || static_cast<int>(k) != s.player) && s.players[k].present) {
        put(static_cast<int>(k) + 1, s.players[k]);
        if (!out.empty() && out.back().entity == static_cast<int>(k) + 1 && k < s.top.size()) {
          out.back().top = static_cast<uint32_t>(s.top[k]);
          out.back().bottom = static_cast<uint32_t>(s.bottom[k]);
          if (!q2) {  // Quake II's look is its slot's (q2_own_look)
            out.back().skin_name = s.skins[k];
            out.back().model_name = s.figures[k];
          }
          out.back().side = models::side_of(teamplay, mine, s.teams[k]);
          // The weapon he carries (world_models.hpp's Placed::vwep); a server's recording draws
          // a fallen body without its gun, and no weapon on a gibbed one.
          const DemoEntity& e = s.players[k];
          out.back().vwep = e.gib ? 0 : e.vwep;
          out.back().vwep_bare = s.format == DemoFormat::multiview && !e.gib &&
                                 e.model == player_model && ge::classic::is_death_frame(e.frame);
        }
      }
  }
  for (size_t i = 0; i < s.statics.size(); i++) put(-1 - static_cast<int>(i), s.statics[i]);
}

namespace {

// The stream's own Quake II tint into `out`: the whole of it, and where the damage flash came
// apart (an extended recording's), the rest and the flash, the flash laid over the rest.
void q2_stream_blend(const DemoState& s, FxScene& out) {
  float whole[4], apart[4], hit[4];
  for (int k = 0; k < 4; k++) {
    apart[k] = static_cast<float>(s.q2_blend[k]) / 255.0f;
    hit[k] = static_cast<float>(s.q2_damage[k]) / 255.0f;
    whole[k] = apart[k];
  }
  if (hit[3] > 0) {  // laid over the rest: the alpha A + (1 - A) a, the colour keeping A / A'
    const float now = apart[3] + (1 - apart[3]) * hit[3];
    const float keep = apart[3] / now;
    for (int k = 0; k < 3; k++) whole[k] = apart[k] * keep + hit[k] * (1 - keep);
    whole[3] = now;
  }
  for (int k = 0; k < 4; k++) {
    out.q2_blend[k] = s.protocol == 34 ? whole[k] : 0;
    out.q2_apart[k] = s.protocol == 34 ? apart[k] : 0;
    out.q2_damage[k] = s.protocol == 34 ? hit[k] : 0;
  }
}

}  // namespace

void demo_fx_scene(const DemoState& s, const DemoFx& fx, const LoadedMap* map,
                   const ge::render::FrameView& view, FxScene& out) {
  out.map = map;
  out.areas = s.areas;
  out.light_styles = s.light_styles;
  out.server = nullptr;
  out.pose.eye = {view.eye[0], view.eye[1], view.eye[2]};
  out.pose.yaw = view.heading;
  out.pose.pitch = view.pitch;
  out.pose.fov_y = view.fov_y;
  out.missiles = fx.missiles;
  out.explosions = fx.explosions;
  out.explosion_codes = fx.explosion_codes;
  out.explosion_told = fx.explosion_told;
  out.effects = fx.effects;
  out.blows = {};
  out.bonuses = s.bonuses;
  out.campaign = s.format == DemoFormat::single;  // the single protocol's codes (13: a beam)
  // The recording's game's own effects (its arrivals, its tint); its flash bit no gun's where the
  // game's cases are its own (Quake II's bit 2).
  out.game_fx = &fx_of(s.module);
  out.arms_fx = fx.game_wear.empty() ? out.game_fx : &fx_of(fx.game_wear);
  out.q2_arms = fx.game_wear == "q2";
  out.flash_bit = !out.game_fx->own_cases;
  q2_stream_blend(s, out);
  out.effect_models = static_cast<int>(s.models.size());
  out.beam_model = listed_model(s.models, "progs/beam.mdl");
  out.hook_model = listed_model(s.models, ge::classic::kQ2HookFiles.hook);
  out.hooks = fx.hooks;
  demo_placed(s, out.models, fx.draw_own, fx.own_alpha);
  if (out.game_fx->world_lasers)
    scene_lasers(s, out.beams);
  else
    out.beams.clear();
  // His own body from his eyes (v_body): step_fx draws it off his place (`placed_of`), a game's
  // own drawer by `FxFrame::body`.
  out.body = fx.body.on && !fx.draw_own ? fx.body : OwnBodyCut{};
  // A live stream's items coming back (our server's `item-back`), each not drawn already.
  out.returning.clear();
  for (const DemoItemBack& b : s.items_back) {
    const double in = b.at - s.time;
    if (!(in > 0) || in > ge::classic::kHologramLeadS) continue;
    if (b.model <= 0 || static_cast<size_t>(b.model) >= s.models.size()) continue;
    if (std::any_of(out.models.begin(), out.models.end(),
                    [&](const Placed& p) { return p.entity == b.entity; }))
      continue;
    Returning r;
    r.in_s = in;
    r.item.entity = b.entity;
    r.item.modelindex = b.model;
    r.item.skin = b.skin;
    r.item.origin = b.origin;
    r.item.angles = {0, b.yaw, 0};
    r.item.turns = s.format == DemoFormat::q2;  // Quake II's items turn as they lie
    out.returning.push_back(r);
  }
  // A player whose gun flashed in the last kGunFlashS (the muzzle-flash message) carries the
  // entity's muzzle-flash bit, as one on a server of ours sends it, so the effects light it alike.
  for (Placed& p : out.models)
    if (p.entity >= 1 && p.entity <= 32 && s.time - s.flashed[size_t(p.entity - 1)] < kGunFlashS)
      p.effects |= kMuzzleFlashBit;
  // The players: a client's or multiview's by slot, the single protocol's the first entities.
  const bool single = s.format == DemoFormat::single;
  // (No entities yet: none, not one past a null pointer.)
  const DemoEntity* players =
      single ? (s.entities.empty() ? nullptr : s.entities.data() + 1) : s.players.data();
  const size_t count = single ? std::min<size_t>(s.entities.size() > 0 ? s.entities.size() - 1 : 0,
                                                 static_cast<size_t>(s.max_clients))
                              : s.players.size();
  out.bodies.clear();
  for (size_t k = 0; k < count; k++)
    if (players[k].present && players[k].model > 0)
      out.bodies.push_back({static_cast<int>(k) + 1, players[k].origin, !players[k].dead});
  demo_signs(s, out.signed_players);
  // Quake's recordings carry no module of their own.
  const ClientModule* game = s.module != nullptr ? s.module : client_module("q1");
  out.carriers = game != nullptr ? game->carriers : std::span<const CarrierMark>();
  out.sign_s = s.time;
  out.prints = {};
  out.print_levels = {};
  out.own = listener_of(s);
  const DemoEntity* own =
      out.own >= 1 && static_cast<size_t>(out.own) <= count ? &players[out.own - 1] : nullptr;
  out.me = PlayerState{};
  out.me.entity = out.own;
  out.me.origin = s.eye - sh::Vec3f{0, 0, s.view_height};
  out.me.view_ofs = {0, 0, s.view_height};
  out.me.health = static_cast<float>(s.stats[kStatHealth]);
  out.me.dead = out.me.health <= 0;
  out.me_effects = own ? own->effects : 0;
  out.me_items = s.stats[kStatItems];  // the powers' tints (effects::take_powers)
  out.waterlevel = out.watertype = 0;
  out.placed_of = [players, count, &s](int e) {
    Placed p;
    if (e < 1 || static_cast<size_t>(e) > count) return p;
    const DemoEntity& d = players[e - 1];
    const bool own_look = s.format == DemoFormat::q2 && d.model == kQ2OwnLook;
    if (d.model <= 0 || (static_cast<size_t>(d.model) >= s.models.size() && !own_look)) return p;
    p.entity = e;
    p.modelindex = d.model;
    p.frame = d.frame;
    p.skin = d.skin;
    p.effects = d.effects;
    p.alpha = d.alpha;
    if (s.format == DemoFormat::q2) q2_placed(d, p);
    int carried = 0;
    if (own_look) q2_own_look(s, d, p, &carried);
    p.scale = d.scale;
    for (int c = 0; c < 3; c++) p.colormod[c] = d.colormod[c];
    p.origin = d.origin;
    p.angles = d.angles;
    return p;
  };
  out.health_of = [players, count](int e) {
    return e >= 1 && static_cast<size_t>(e) <= count && !players[e - 1].dead ? 1.0f : 0.0f;
  };
  out.game_warps.clear();
  out.game_bodies.clear();
  if (!fx.game_figures_on) return;
  // A game's own figures: its players for the warps, placed where they stand (no model of ours,
  // so a warp's dust takes the shape of a standing player), and the warps it says began.
  out.bodies.clear();  // they come and go from view: only the game's own warps count
  out.game_warps = fx.game_warps;
  out.own = fx.game_own;
  const std::vector<DemoFx::GameFigure>* figures = &fx.game_figures;
  for (const DemoFx::GameFigure& g : fx.game_figures) {
    Placed p;
    p.entity = g.entity;
    p.origin = g.origin;
    p.angles = {0, g.yaw, 0};
    out.game_bodies.push_back(p);
  }
  out.placed_of = [figures](int e) {
    Placed p;
    for (const DemoFx::GameFigure& g : *figures) {
      if (g.entity != e) continue;
      p.entity = e;
      p.origin = g.origin;
      p.angles = {0, g.yaw, 0};
      break;
    }
    return p;
  };
}

void demo_fx_step(const DemoState& s, DemoFx& fx, const LoadedMap* map,
                  const ge::render::FrameView& view, FxState& state, double t, double dt,
                  FxFrame& out) {
  thread_local FxScene scene;
  demo_fx_frame(s, fx);
  demo_fx_scene(s, fx, map, view, scene);
  step_fx(scene, state, t, dt, out);
  // The game's own things of this frame, for the drawer of them.
  FrameThings own;
  if (s.module != nullptr && s.module->frame_things != nullptr) own = s.module->frame_things(s);
  out.scene = own.scene;
  out.q3 = own.q3, out.q3_figures = own.figures, out.q3_skins = own.skins;
  out.material_swaps = own.material_swaps;
  out.distance_fog = own.distance_fog;
  out.unlit = own.unlit;
}

std::vector<std::string> demo_figures(const DemoState& s) {
  std::vector<std::string> out;
  if (s.module == nullptr || s.module->frame_things == nullptr) return out;
  out.reserve(s.figures.size());
  for (size_t i = 0; i < s.figures.size(); i++) {
    if (!s.figure_keys[i].empty())
      out.push_back(s.figure_keys[i]);
    else
      out.push_back(s.figures[i].empty() ? std::string() : s.figures[i] + "/" + s.skins[i]);
  }
  return out;
}

bool demo_video(ge::gpu::Device& device, const SearchPath& window, const DemoVideoOptions& o,
                DemoVideoReport& report, std::string& error, const DemoVideoPicture& picture,
                const DemoVideoLerp& picture_lerp) {
  report = DemoVideoReport{};
  report.adapter = ge::gpu::adapter_line(device);
  if (o.width <= 0 || o.height <= 0 || o.width % 2 != 0 || o.height % 2 != 0 || !(o.fps > 0)) {
    char fps[32];
    std::snprintf(fps, sizeof fps, "%g", o.fps);
    error = "the video's size must be even on both sides and its frame rate over 0 (asked " +
            std::to_string(o.width) + "x" + std::to_string(o.height) + " at " + fps + " fps)";
    return false;
  }
  Timedemo t;
  if (!timedemo_start(window, o.demo, t, error, o.game != nullptr ? *o.game : home_adapter()))
    return false;
  // The packs of the program that made it (its map, sounds and pictures), before any is read.
  DemoFolder program;
  std::vector<std::string> mounted;
  const SearchPath& files =
      o.folder.empty() ? window
                       : demo_program(program, o.basedir, o.folder, t.demo, window, mounted);
  for (const std::string& line : mounted) ge::core::output::status("demovideo: " + line);
  t.demo.track = o.track;
  t.start.track = o.track;
  t.demo.named_effects = t.start.named_effects = o.named_effects;
  t.smooth = o.lerp;
  t.lerp.curve = o.curve;
  report.found = t.found;
  report.format =
      std::string(format_name(t.demo.state.format)) + (t.demo.state.voice_format ? " + voice" : "");
  const bool gif = o.gif || ends_with(o.file, ".gif");
  if (gif && !(o.gif_width >= 16)) {
    error = "a GIF's width must be 16 px or more (asked " + std::to_string(o.gif_width) + ")";
    return false;
  }

  ge::audio::Synth synth(1);
  ge::capture::AvExportOptions eo;
  eo.file = o.file;
  eo.container = o.container;
  eo.width = o.width;
  eo.height = o.height;
  eo.fps = o.fps;
  eo.codec = o.codec;
  eo.crf = o.crf;
  eo.synth = o.sound ? &synth : nullptr;
  ge::capture::AvExport exp;
  if (gif) {
    report.container = "gif";
    report.codec = "gif";
  } else {
    if (!exp.open(eo, error)) return false;
    report.container = std::string(exp.doc_type());
    report.codec = std::string(exp.video_codec());
  }
  std::vector<ge::lab::Picture> gif_frames;

  // Heard as its own game reads sounds (Quake III's steps by the figure's kind, its borrowed
  // voices): the recording's adapter, the home one when none is named.
  DemoSounds sounds(synth, files, o.volume, 0, o.game != nullptr ? *o.game : home_adapter());
  DemoVoices voices(synth, o.voice_volume);
  const look::Picture look_default;
  const look::Picture& look = o.picture ? *o.picture : look_default;
  sounds.drawn_from((o.game != nullptr ? *o.game : home_adapter()).drawn);
  sounds.enhance_from(&look.ce.sounds);  // the enhanced copy of a sound under s_upscale
  se::Hud hud = se::make_hud();
  if (const se::Hud* from = o.hud_from; from != nullptr) {  // the player's places and choices
    for (size_t i = 0; i < hud.layout.size() && i < from->layout.size(); ++i)
      hud.layout[i].place = from->layout[i].place;
    hud.look = from->look, hud.viewsize = from->viewsize, hud.sbar = from->sbar;
    hud.swap = from->swap, hud.vitals = from->vitals, hud.guns = from->guns;
    hud.guns_all = from->guns_all, hud.ammo_all = from->ammo_all;
    hud.fragfeed_lines = from->fragfeed_lines, hud.fragfeed_time = from->fragfeed_time;
    hud.team_self = from->team_self;
    hud.names_short = from->names_short, hud.names_prefixes = from->names_prefixes;
  }
  hud.chat = nullptr;  // the window's chat lines are not the recording's
  // The frag feed's death lines, the recording's game's.
  game_obituaries(hud, *(o.game != nullptr ? *o.game : home_adapter()).game);
  const PlaceNames no_places;  // the team overlay's places: none read for a video
  // The status bar as the window draws it with a classic game loaded: the packs' own pictures
  // (enhanced when scr_upscale is on and the cache has them), else the free art.
  se::HudArt art;
  if (o.hud) art = load_classic_pictures(files, look.ce.pictures).hud;
  report.hud_art = art.bar.empty() ? "free" : "packs";
  if (art.bar.empty()) art = se::free_art();
  art.finish();
  ge::ui::Image glyphs;
  if (o.text || o.messages)
    caption_type(files, o.game != nullptr ? *o.game : home_adapter(), glyphs, report.text_font);
  DemoNotices notices;          // the prints and the centre print the recorded player read
  std::vector<DemoPrint> told;  // a frame's prints less the deaths the frag feed shows
  const auto w = static_cast<uint32_t>(o.width), h = static_cast<uint32_t>(o.height);
  ge::gpu::Target out = ge::gpu::create_target(device, "demo-video.frame", w, h);
  std::unique_ptr<LoadedMap> map;
  WorldDrawPtr world;
  size_t world_models = 0;  // the model list's length the world was made with
  MapLoad made;             // and the figures it was made with (map_load.hpp's demo_models)
  FxFrame fx;
  DeathView death_cam;  // v_deathcam (death_view.hpp)
  FxState fx_state;     // the demo's effects as they live (world_fx.hpp)
  DemoFx demo_fx;       // its temporary entities this level (demo_fx.hpp)
  fx_state.on = fx_switches(look);
  read_fx_palette(files, fx_state.palette);  // each game's own, or its specks shine white
  ge::particles::Book book;                  // the game's files' effects (particles/*.fx)
  {
    std::vector<std::string> faults;
    load_effects(files, book, faults);
  }
  fx_state.book = &book;
  const DemoState& read = t.demo.state;  // the last frame read (what is heard)
  // A game's recording's own bar (game_screen.hpp: Quake II's, from its program).
  const GameScreens screens = make_game_screens({.files = &files});

  double from = std::max(o.from_s, 0.0);  // the clip's start on the demo's timeline, s
  double length = o.seconds;              // its length (0: to the end)
  double vt = 0;                          // the demo's timeline at the last demo frame read, s
  double last = -1;                       // that frame's own time (-1: a level's first)
  bool ended = false;
  // The next demo frame: the clock moved on, its sounds and voices played on their sample.
  const auto step = [&]() -> bool {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) {
      ended = true;
      return true;
    }
    report.demo_frames++;
    if (st == TimedemoStep::new_level) {
      report.levels++;
      map = load_named_map(files, read.map, error);
      if (!map) {
        error = "the demo's map " + read.map + ": " + error;
        return false;
      }
      world.reset();
      last = -1;
      demo_fx = {};
      const std::vector<uint8_t> palette = std::move(fx_state.palette);
      fx_state = {};
      fx_state.on = fx_switches(look);
      fx_state.palette = palette;
      fx_state.book = &book;
    }
    demo_fx_frame(read, demo_fx);
    const double dt = last < 0 ? 0 : std::clamp(t.time - last, 0.0, kMostDemoGap);
    last = t.time;
    vt += dt;
    // The deaths, for the frag feed; a line it shows is left out of the corner's, as the
    // window does.
    told.clear();
    for (const DemoPrint& p : read.prints) {
      if (p.level >= 3) {
        told.push_back(p);
        continue;
      }
      DemoPrint left{p.level, {}};
      for (size_t a = 0; a < p.text.size();) {
        size_t b = p.text.find('\n', a);
        const bool whole = b != std::string::npos;
        if (!whole) b = p.text.size();
        const std::string_view line = std::string_view(p.text).substr(a, b - a);
        if (line.empty() || !se::told_frag(hud, line, vt)) {
          left.text += line;
          if (whole) left.text += '\n';
        }
        a = b + 1;
      }
      if (!left.text.empty()) told.push_back(std::move(left));
    }
    if (o.messages) notices.take(told, read.centre, vt);
    if (o.sound && !gif) {
      sounds.level(read, map ? &map->bsp.map : nullptr);
      if (vt >= from) {  // the clip's sounds, on the clip's own clock
        exp.sound_to(std::llround((vt - from) * ge::audio::kRate));
        sounds.frame(read, listener_of(read), static_cast<float>(dt));
        for (const DemoVoice& v : read.voice) voices.play(v);
      }
    }
    return true;
  };

  if (o.autotrack) {  // the hottest player's cuts, worked out over the whole demo first
    DemoScan scan;
    if (!scan_demo(t.start, scan, error)) return false;
    if (!autotrack_plan(t.start, scan, o.autotrack_set, report.autotrack, error)) return false;
  }
  const auto follow = [&] {
    if (!o.autotrack) return;
    const int slot = autotrack_at(report.autotrack, vt);
    if (slot >= 0) t.demo.track = slot;
  };
  if (o.highlight > 0) from = 1e300;  // nothing heard until the highlight is known
  if (!step()) return false;
  if (o.highlight > 0) {  // the clip is a highlight's window
    DemoScan scan;
    if (!scan_demo(t.start, scan, error)) return false;
    const int subject = read.format == DemoFormat::single ? -1 : read.player;
    const ge::replay::Highlights found = demo_highlights(scan, subject);
    if (static_cast<size_t>(o.highlight) > found.list.size()) {
      error = "the demo has " + std::to_string(found.list.size()) + " highlights for " +
              player_name(scan.names, subject) + ", not " + std::to_string(o.highlight) +
              " (demo_highlights lists them while it plays)";
      return false;
    }
    const ge::replay::Highlight& pick = found.list[static_cast<size_t>(o.highlight - 1)];
    from = pick.from_s;
    length = pick.to_s - pick.from_s;
    report.highlight = pick.text;
  }
  report.from_s = from;
  DemoEyes eyes;
  eyes.behind = o.behind;
  eyes.jolt.scale = o.jolt;
  set_view_jolt_strength(o.jolt);  // what the readers leave out of the game's own view for it
  const ge::camera::FirstPersonRow classic_row =
      ge::camera::classic_first_person(ge::brush::kUnitM);
  for (int64_t k = 0;; k++) {
    const double at = from + static_cast<double>(k) / o.fps;
    if (length > 0 && at >= from + length) break;
    while (!ended && vt < at) {
      follow();
      if (!step()) return false;
    }
    if (ended) break;
    // The picture at `at` is drawn between the last two frames read (demo_lerp.hpp): the
    // timeline runs `vt - at` ahead of it, and in a level the demo's clock with it.
    const DemoState& s = o.lerp ? lerp_at(t.lerp, read, t.time - (vt - at)) : read;
    if (picture_lerp) picture_lerp(t.lerp);
    // The model list grows through a client recording's signon: the world is made again with it,
    // and with the figures shown now when one was drawn in another's look, as the window does.
    if (map &&
        (!world || s.models.size() != world_models || figures_due(world.get(), made, read, true))) {
      world.reset();
      world = create_world_draw(device, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, look,
                                {}, error, demo_models(read, made),
                                o.game != nullptr ? *o.game : home_adapter());
      if (!world) return false;
      if (o.sound) hear_liquids(*world, synth, o.volume);
      world_models = s.models.size();
    }
    if (!world) continue;
    const sh::BrushModel* ground = !map->spec.models.empty() ? &map->spec.models[0] : nullptr;
    const double fov = ge::camera::FirstPersonRow{}.fov_y;
    ge::render::FrameView view =
        o.classic_view
            ? demo_eyes_view(s, read, eyes, o.view_row != nullptr ? *o.view_row : classic_row,
                             ground, {}, fov, read.time - (vt - at), at)
            : demo_view(s, fov, at);
    if (!o.classic_view) demo_view_behind(s, o.behind, ground, view);
    const int death_mode = o.classic_view && o.behind <= 0 ? o.death_cam : 0;
    demo_fx.draw_own =
        o.behind > 0 ||
        death_view_draws_own(death_mode, DeathScene{.entity = fx.own.entity,
                                                    .dead = fx.own_dead,
                                                    .own = fx.has_own ? &fx.own : nullptr,
                                                    .models = fx_state.models});
    view.frame = static_cast<uint64_t>(k);
    ge::ui::DrawList overlay;
    overlay.begin(o.width, o.height);
    // Our HUD, or under a game's own bar our overlays alone (the feed, the team, the watcher's
    // lines), as the window draws them.
    const bool hud_drawn = o.hud && !s.intermission;
    // The corner's words: the caption and the prints the recorded player read.
    const std::string title =
        map->bsp.map.entities.empty() ? "" : map->bsp.map.entities[0].get("message");
    const std::vector<CaptionLine> said =
        o.text ? demo_caption(s, title, at, !hud_drawn) : std::vector<CaptionLine>{};
    const std::vector<CaptionLine> read_lines =
        o.messages ? notices.at(at) : std::vector<CaptionLine>{};
    if (hud_drawn) {
      const GameScreen* own_bar =
          draw_recorded_bar(screens, overlay, read, nullptr, 0, at, o.width, o.height, {});
      if (own_bar != nullptr)
        draw_status_over(overlay, hud, own_bar->worn_over(), Screen2D{}, o.width, o.height);
      overlay_frame(hud, read, no_places);
      se::fill_hud(hud, demo_status(s, at), art);
      if (own_bar != nullptr) se::keep_overlays_only(hud);
      const ge::hud::Frame f = hud.layout.frame(o.width, o.height, se::hud_style());
      // The frag feed kept under the corner's words, as the window keeps it under its notify lines.
      const float words = caption_bottom(glyphs, o.height, said.size(), read_lines.size());
      const ge::hud::ElementPlace kept = se::feed_below(hud, f, words);
      hud.layout.draw(overlay, f, se::hud_style(art));
      se::restore_feed(hud, kept);
    }
    if (o.text || o.messages) {
      draw_caption(overlay, glyphs, o.width, o.height, said, read_lines);
      if (o.messages && at < notices.centre_until)
        draw_centre(overlay, glyphs, o.width, o.height, notices.centre);
    }
    if (k == 0) {  // what went off before the clip's start is not thrown at its first frame
      fx_state.explosions_seen = demo_fx.explosions.size();
      fx_state.effects_seen = demo_fx.effects.size();
    }
    fx_state.models = &client::world_models(*world);
    fx_state.jolt = &eyes.jolt;
    thread_local FxScene scene;
    demo_fx_scene(s, demo_fx, map.get(), view, scene);
    if (k == 0 && from > 0) fx_begin_within(scene, fx_state);
    step_fx(scene, fx_state, at, 1.0 / o.fps, fx);
    for (const RoundHit& hit : fx.strikes) report.holes += hit.round.crater_m > 0;
    {
      const int entity = fx.has_own ? fx.own.entity : 0;
      fx.own_body = death_view_wants_body(death_mode, fx.own_dead);
      fx.own_head = &death_cam.drawn;
      death_view(death_cam, death_mode,
                 {.entity = entity,
                  .dead = fx.own_dead,
                  .own = fx.has_own ? &fx.own : nullptr,
                  .models = fx_state.models,
                  .fallen = &fx_state.models->fallen.bodies,
                  .things = death_view_drawn(death_cam)},
                 at, view);
    }
    // The game's own things of this frame, as a window's frame hands them to their drawer.
    if (s.module != nullptr && s.module->frame_things != nullptr) {
      const FrameThings own = s.module->frame_things(s);
      fx.scene = own.scene;
      fx.q3 = own.q3, fx.q3_figures = own.figures, fx.q3_skins = own.skins;
      fx.material_swaps = own.material_swaps;
      fx.distance_fog = own.distance_fog;
      fx.unlit = own.unlit;
    }
    fx.xray = o.xray;  // a recording is watched: demo_xray as in the window
    // The fire on a gun the game draws itself in the viewer's hands (Quake III's), as the window's.
    thread_local OwnHandFire own_hand;
    if (s.module != nullptr)
      own_muzzle_fx(own_hand, fx_of(s.module->id), world_own_muzzle(world.get()), view, fx_state,
                    fx);
    draw_world(device, *world, view, fx, nullptr, 1.0 / o.fps, overlay, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(device, out);
    const ge::lab::Picture p{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
    if (gif)
      gif_frames.push_back(ge::lab::shrink(p, o.gif_width));
    else if (!exp.frame(p, error))
      return false;
    if (picture) picture(report.frames, at, p);
    report.frames++;
  }
  report.seconds = static_cast<double>(report.frames) / o.fps;
  report.to_s = from + report.seconds;
  for (const ge::detail::Decal& m : fx_state.marks.decals) {
    if (!m.live) continue;
    if (ge::detail::is_blood(m.kind)) report.blood++;
  }
  if (gif) {
    if (gif_frames.empty()) {
      error = "the clip from " + std::to_string(from) + " s has no pictures (the demo is " +
              std::to_string(vt) + " s long); pick a start inside the demo";
      return false;
    }
    const int delay_cs = std::max(2, static_cast<int>(std::lround(100.0 / o.fps)));
    std::vector<uint8_t> bytes = ge::lab::encode_gif_frames(gif_frames, delay_cs);
    report.bytes = static_cast<int64_t>(bytes.size());
    if (!o.file.empty()) {
      if (!write_file(o.file, bytes, error)) return false;
    } else if (o.memory) {
      *o.memory = std::move(bytes);
    }
  } else {
    if (!exp.close(error)) return false;
    if (o.file.empty() && o.memory) *o.memory = exp.memory();
    report.bytes = exp.bytes();
  }
  report.sounds = sounds.stats().started;
  report.missing_sounds = sounds.stats().missing;
  report.loops = sounds.stats().loops;
  report.voice_messages = voices.stats().messages;
  report.voice_frames = voices.stats().frames;
  report.voice_concealed = voices.stats().concealed;
  report.talkers = voices.stats().talkers;
  return true;
}

std::vector<std::string> demo_video_lines(const DemoVideoOptions& o, const DemoVideoReport& r) {
  const auto num = [](double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%g", v);
    return std::string(b);
  };
  const auto clock = [](double s) {
    const auto t = static_cast<long long>(std::floor(std::max(0.0, s) + 1e-3));
    char b[32];
    std::snprintf(b, sizeof b, "%lld:%02lld", t / 60, t % 60);
    return std::string(b);
  };
  std::vector<std::string> out;
  out.push_back("demovideo: " + r.found + " (" + r.format + ") -> " +
                (o.file.empty() ? std::string("memory") : o.file));
  if (!r.highlight.empty() || r.from_s > 0)
    out.push_back("demovideo: the clip " + clock(r.from_s) + " to " + clock(r.to_s) +
                  (r.highlight.empty() ? "" : ": " + r.highlight));
  if (o.autotrack)
    out.push_back("demovideo: autotrack: " + std::to_string(r.autotrack.cuts.size()) +
                  " cuts to the hottest player over " + clock(r.autotrack.length_s));
  out.push_back("demovideo: " + std::to_string(r.frames) + " pictures, " + num(r.seconds) + " s, " +
                std::to_string(r.levels) + " levels, " + std::to_string(o.width) + "x" +
                std::to_string(o.height) + " at " + num(o.fps) + " fps, " + r.container + " " +
                r.codec + ", " + std::to_string(r.bytes) + " bytes, on " + r.adapter);
  out.push_back("demovideo: " + std::to_string(r.sounds) + " sounds, " + std::to_string(r.loops) +
                " loops, " + std::to_string(r.missing_sounds) + " names no pack has; voice " +
                std::to_string(r.voice_frames) + " frames in " + std::to_string(r.voice_messages) +
                " messages, " + std::to_string(r.voice_concealed) + " concealed");
  const std::string words = r.text_font == "cache"   ? "the packs' console font, enhanced"
                            : r.text_font == "packs" ? "the packs' console font"
                            : r.text_font.empty()    ? ""
                                                     : "the engine's charset";
  out.push_back("demovideo: the words " + (words.empty() ? "off" : "in " + words) +
                ", the status bar " +
                (o.hud ? (r.hud_art == "packs" ? "in the packs' pictures" : "in the free pictures")
                       : std::string("off")));
  return out;
}

namespace out = ge::core::output;

int demo_video_main(ge::console::Console& console, const Args& args, const SearchPath& files,
                    const shooters_edge::look::Picture& picture, const DemoPlayback& playback,
                    const ::shooters_edge::hud::Hud* hud) {
  const VideoSettings& video = playback.video;
  // A video draws in the newer look, then video.cfg, then the + words again (video_cfg.hpp).
  std::error_code ec;
  const std::filesystem::path cfg = apply_video_cfg(
      console, {std::filesystem::path(files.folder), std::filesystem::current_path(ec)}, args.plus);
  out::status(std::string("shooters_edge: -demovideo in vid_classic ") +
              (picture.classic ? "1" : "0") + ", " +
              (cfg.empty() ? std::string("video.cfg's built-in defaults (no video.cfg in the game "
                                         "folder or here)")
                           : "video.cfg from " + cfg.string()));
  auto device = ge::gpu::create_device({.label = "demovideo", .validation = 0});
  if (!device) {
    out::error("shooters_edge: no GPU device for -demovideo; see docs/rendering.md");
    return 1;
  }
  DemoVideoOptions o;
  o.demo = args.demovideo;
  o.basedir = args.basedir;
  o.folder = args.game;
  o.file = args.video;
  // The flags given win; video.cfg's cvars (video_cfg.hpp) fill the rest.
  int width = args.width, height = args.height;
  if (!args.size_given && !size_named(video.size, width, height)) {
    out::error("shooters_edge: demo_video_size \"" + video.size +
               "\" is not WxH or 480p, 720p, 1080p, 1440p, 4k; next: fix it in video.cfg");
    return 2;
  }
  const std::string codec = args.codec_given ? args.codec : video.codec;
  o.width = width & ~1;
  o.height = height & ~1;
  o.fps = args.fps_given ? args.fps : video.fps;
  o.codec = codec == "none" ? "" : codec;
  o.hud = video.hud;
  o.hud_from = hud;
  const shooters_edge::profiles::GameProfile* game =
      shooters_edge::profiles::find_game(args.profile);
  if (game != nullptr) o.game = &adapter_of(*game);  // its own recordings (Quake II's too)
  o.text = video.text;
  o.messages = video.messages;
  o.seconds = args.to > args.from ? args.to - args.from : args.seconds;
  o.from_s = args.from;
  o.highlight = args.highlight;
  o.gif_width = args.gif_width;
  o.track = playback.track;
  o.lerp = playback.lerp != 0;
  o.curve = playback.lerp >= 2;
  o.autotrack = args.autotrack;
  o.picture = &picture;
  o.xray = &playback.xray;  // a recording is watched: demo_xray as in the window
  if (const ge::console::Cvar* c = console.cvars().find("v_deathcam"))  // as in the window
    o.death_cam = c->integer();
  const auto share_of = [&console](const char* name) {
    const ge::console::Cvar* c = console.cvars().find(name);
    return c != nullptr ? c->number : 0.0;
  };
  o.jolt = share_of("v_jolt") * share_of("v_motion");
  DemoVideoReport r;
  std::string error;
  const auto shown = [](int64_t frame, double t, const ge::lab::Picture&) {
    if (frame % 300 == 0)
      out::status("demovideo: picture " + std::to_string(frame) + " at " +
                  std::to_string(static_cast<int>(t)) + " s");
  };
  if (!demo_video(*device, files, o, r, error, shown)) {
    out::error("shooters_edge: -demovideo " + args.demovideo + ": " + error +
               "; see docs/shooters-edge.md § A demo as a video");
    return 2;
  }
  for (const std::string& line : demo_video_lines(o, r)) out::status(line);
  return 0;
}

}  // namespace shooters_edge::client
