// The classic look's settings of the world and the players (look.hpp, add_cvars's second half):
// liquids, flames and particles, the damage tints, the players' skins and colours, fog,
// the air, and what each setting's help names next.
//
// ge:summary The classic look's world and player settings: liquids, tints, skins, colours, fog, the
// ge:summary air
// ge:keywords look r_farland r_farland_warm far-land r_bubbles_share bubbles r_water_specks
// ge:keywords v_damagecshift_frac damage-frame r_skyfog fog-command map-fog r_wateralpha
// ge:keywords noskins baseskin allskins player-skins teamskin enemyskin teamcolor enemycolor
// ge:keywords r_muzzleflash muzzle-flash r_drawflame r_powershells r_itempulse power-shells
// ge:skill classic shooter render
// ge:test tests/classic_look_test.cpp
#include "shooters_edge/classic/app/look_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

#include "bsp/map_fog.hpp"
#include "console/words.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/classic/classic_mode.hpp"

namespace ge::classic::look {

namespace ba = ge::bsp::app;
namespace gr = ge::render;
namespace gc = ge::console;

namespace detail::look {

void add_world_cvars(ge::console::Console& con, Picture& picture) {
  auto& cv = con.cvars();
  bind(cv,
       {.name = "r_loadlit",
        .flags = gc::kArchive,
        .help = "Coloured light from a map's .lit file, fetched from a server when you lack it.",
        .kind = gc::CvarKind::boolean,
        .values = "1: each map in its coloured light where it has one (the default); 0: every "
                  "map in its own grey light, and none fetched",
        .related = "r_modulate"},
       &picture.load_lit);
  bind(cv,
       {.name = "r_colored_lights",
        .flags = gc::kArchive,
        .help = "Whether the light keeps its colour: the map's own light and the light of "
                "flashes, rockets and explosions. Grey light is how the first software "
                "renderers showed every map.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "1: every light in its colour (the default); 0: every light grey; 2: as each "
                  "game's own renderer first drew it (Quake grey, Quake II grey in its software "
                  "look and coloured in its 3D-card look, Quake III Arena coloured)",
        .related = "r_loadlit vid_ref r_quality"},
       &picture.colored_lights);
  bind(cv,
       {.name = "r_muzzleflash",
        .flags = gc::kArchive,
        .help = "The light a gun throws around it as it fires.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "1: every gun's (the default); 2: the others' alone, not your own; 0: none"},
       &picture.muzzle_flash);
  bind(cv,
       {.name = "cl_fakeshaft",
        .flags = gc::kArchive,
        .help = "How closely your own lightning beam follows your aim between the server's "
                "updates.",
        .min = 0,
        .max = 1,
        .values = "1: it follows your view every frame (the default); 0: the server's line; "
                  "between: part of the way",
        .related = "r_beams"},
       &picture.fake_shaft);
  bind(cv,
       {.name = "r_picmip",
        .flags = gc::kArchive,
        .help = "How much detail the walls' textures lose.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 4,
        .values = "0: their full detail (the default); 1..4: each step halves it",
        .related = "r_texturemode"},
       &picture.picmip);
  bind(cv,
       {.name = "vid_ref",
        .flags = gc::kArchive,
        .help = "Which of the original games' renderers the classic look draws as: the one "
                "without a 3D card, each texel lit through the game's own shades of its colours "
                "so the light falls in steps, or the one for 3D cards, smooth textures and light.",
        .kind = gc::CvarKind::text,
        .values = "soft: as the original software renderer drew it (the default); gl: as the "
                  "original 3D-card renderer drew it",
        .related = "vid_classic r_texturemode"},
       &picture.vid_ref);
  bind(cv,
       {.name = "r_dynamic",
        .flags = gc::kArchive,
        .help = "Whether flashes, rockets and explosions light the walls and the models.",
        .kind = gc::CvarKind::boolean,
        .values = "1: they do (the default); 0: none do",
        .related = "r_explosions r_trails"},
       &picture.dynamic);
  struct Kind {
    const char* name;
    const char* help;
    const char* values;
    bool* value;
  };
  for (const Kind& k :
       {Kind{"r_waterwarp", "Whether the picture wobbles while you are under water.",
             "1: it does (the default); 0: it holds still", &picture.water_warp},
        Kind{"r_drawentities", "Whether players, monsters and items are drawn.",
             "1: they are (the default); 0: only the map is", &picture.draw_entities},
        Kind{"cl_gibfilter", "Whether the pieces a body bursts into are hidden.",
             "0: they fly and lie about (the default); 1: none is drawn", &picture.gib_filter},
        Kind{"cl_deadbodyfilter", "Whether the players' bodies are hidden once they lie dead.",
             "0: they lie where they fell (the default); 1: they are gone once they lie still",
             &picture.dead_body_filter},
        Kind{"r_drawflame", "Whether the torches' and braziers' flames are drawn.",
             "1: they burn (the default); 0: none is drawn, nor its fire", &picture.draw_flame},
        Kind{"r_drawvweps",
             "Whether players carry the weapon they hold, where the server shows it.",
             "1: they do (the default); 0: each figure holds its own plain gun",
             &picture.draw_vweps},
        Kind{"r_particles", "Whether the effects throw their specks: sparks, blood, smoke, trails.",
             "1: they do (the default); 0: none is thrown, the blasts and beams still show",
             &picture.particles},
        Kind{"r_powershells", "Whether a player with a power wears a coloured shell.",
             "0: none, the power's glow alone (the default); 1: quad damage blue, the pentagram "
             "or invulnerability red",
             &picture.power_shells},
        Kind{"r_itempulse", "Whether the items lying about pulse with light.",
             "0: they lie lit as the room is (the default); 1: their light pulses",
             &picture.item_pulse}})
    bind(cv,
         {.name = k.name,
          .flags = gc::kArchive,
          .help = k.help,
          .kind = gc::CvarKind::boolean,
          .values = k.values},
         k.value);
  bind(cv,
       {.name = "r_fullbrightskins",
        .flags = gc::kArchive,
        .help = "How brightly players are lit wherever they stand.",
        .min = 0,
        .max = 1,
        .values = "0: lit as the floor under them (the default); 0..1: lifted that far toward "
                  "full light; 1: fully lit, unshaded",
        .related = "r_powershells"},
       &picture.fullbright_skins);
  const struct {
    const char* name;
    const char* help;
    double* value;
  } tints[] = {
      {"v_contentblend", "How strongly water, slime or lava round your eyes tints the view.",
       &picture.content_blend},
      {"v_damagecshift", "How strongly a hit flashes the view red.", &picture.damage_blend},
      {"v_quadcshift", "How strongly quad damage tints the view.", &picture.quad_blend},
      {"v_pentcshift", "How strongly invulnerability tints the view.", &picture.pent_blend},
      {"v_suitcshift", "How strongly the environment suit tints the view.", &picture.suit_blend},
      {"v_ringcshift", "How strongly invisibility tints the view.", &picture.ring_blend},
  };
  for (const auto& t : tints)
    bind(cv,
         {.name = t.name,
          .flags = gc::kArchive,
          .help = t.help,
          .min = 0,
          .max = 1,
          .values = "0: none; 0..1: that share of it; 1: all of it (the default)"},
         t.value);
  bind(cv,
       {.name = "v_bonusflash",
        .fallback = "1",
        .flags = gc::kArchive,
        .help = "Whether taking an item flashes the view gold.",
        .kind = gc::CvarKind::boolean,
        .values = "1: it does, as the game always did (the default); 0: never",
        .related = "v_blend"},
       &picture.bonus_flash);
  bind(cv,
       {.name = "v_cshiftpercent",
        .flags = gc::kArchive,
        .help = "How strongly every tint of the view shows, in percent.",
        .min = 0,
        .max = 100,
        .values = "0: none; 0..100: that percent of each; 100: all of it (the default)",
        .related = "v_blend"},
       &picture.cshift_percent);
  bind(cv,
       {.name = "v_blend",
        .flags = gc::kArchive,
        .help = "Whether the view is tinted at all, by water, hits or powers.",
        .kind = gc::CvarKind::boolean,
        .values = "1: it is (the default); 0: never",
        .related = "v_cshiftpercent v_contentblend"},
       &picture.poly_blend);
  bind(cv,
       {.name = "v_damagecshift_frac",
        .flags = gc::kArchive,
        .help = "How deep a hit's flash reaches in from the screen's edges, so the middle stays "
                "clear.",
        .kind = gc::CvarKind::number,
        .min = 0,
        .max = 0.5,
        .values = "0: over the whole view (the default); 0..0.5: a frame that share of the "
                  "screen's shorter side deep, fading inward"},
       &picture.damage_frac);
  bind(cv,
       {.name = "r_lightmap",
        .flags = gc::kArchive,
        .help = "Every wall and floor drawn plain grey, so only the light on it shows.",
        .kind = gc::CvarKind::boolean,
        .values = "0: textured (the default); 1: plain grey under its light",
        .related = "r_modulate"},
       &picture.lightmap_only);
  bind(cv,
       {.name = "r_fullbright",
        .flags = gc::kCheat,
        .help = "Every wall and floor drawn as it is painted, with no light or shade, while "
                "sv_cheats allows it.",
        .kind = gc::CvarKind::boolean,
        .values = "0: lit by the map's light (the default); 1: full light everywhere"},
       &picture.fullbright);
  bind(cv,
       {.name = "r_fastsky",
        .flags = gc::kArchive,
        .help = "The sky drawn in one plain colour, r_fastsky_color.",
        .kind = gc::CvarKind::boolean,
        .values = "0: the map's sky (the default); 1: one plain colour"},
       &picture.fast_sky);
  bind(cv,
       {.name = "r_skyfog",
        .flags = gc::kArchive,
        .help = "How much of a map's fog is laid over its sky.",
        .min = 0,
        .max = 1,
        .values = "0..1: that share of the fog's colour over the sky (0.5 the default), where "
                  "the map does not set its own",
        .related = "r_fog r_fog_density r_skyname"},
       &picture.sky_fog);
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_fog_density",
            .flags = gc::kArchive,
            .help = "How thick the fog in the air is, on a map that has any: thicker fog hides "
                    "what is nearer.",
            .min = 0,
            .max = 4,
            .values = "0: none; 1: as the map says (the default); 2: seen at half the distance; "
                      "4: at a quarter",
            .related = "r_fog r_skyfog fog"},
           &picture.fog_density));
  bind(cv,
       {.name = "r_wateralpha",
        .flags = gc::kArchive,
        .help = "How solid water looks: below 1 you see through it.",
        .min = 0,
        .max = 1,
        .values = "0..1: 1 solid (the default), 0.5 half see-through, 0 not drawn (a server "
                  "can keep water solid, and a map not made to be seen through shows less)",
        .related = "r_water_clear r_waterwarp"},
       &picture.water_alpha);
  bind(cv,
       {.name = "r_water_clear",
        .flags = gc::kArchive,
        .help = "Whether you can see through water, slime and lava, from above and from below. "
                "The liquids of Quake III Arena's maps stay as those maps have them.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "0: never, whatever the map or r_wateralpha says, though the water still "
                  "ripples and mirrors; 1: as the map, r_wateralpha and the picture's quality "
                  "have it (the default); 2: only where the map itself was painted see-through, "
                  "as every competition ruleset has it",
        .related = "r_wateralpha r_water r_mirrors"},
       &picture.water_clear);
  bind(cv,
       {.name = "r_water_under",
        .flags = gc::kArchive,
        .help = "What the surface of water, slime and lava looks like from below, while you swim "
                "in it. In the classic picture Quake III Arena's liquids stay as its maps have them.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 1,
        .values = "0: one plain colour, with nothing seen through it or mirrored in it, as every "
                  "competition ruleset has it (water the map itself painted see-through stays "
                  "so); 1: as the picture's quality has it (the default)",
        .related = "r_water_clear r_mirrors r_water"},
       &picture.water_under);
  bind(cv,
       {.name = "noskins",
        .flags = gc::kArchive,
        .help = "Whether players are drawn in their own skins.",
        .kind = gc::CvarKind::integer,
        .min = 0,
        .max = 2,
        .values = "0: each in their own skin (the default); 1: everyone in the plain skin, in "
                  "their colours; 2: their own skins, but none fetched from a server",
        .related = "allskins baseskin"},
       &picture.noskins);
  bind(cv,
       {.name = "baseskin",
        .flags = gc::kArchive,
        .help = "The skin of a player who names none, or one you do not have.",
        .kind = gc::CvarKind::text,
        .values = "TEXT: the skin of that name (base, the default); \"\": the plain skin",
        .related = "allskins noskins"},
       &picture.base_skin);
  con.add_command(
      "allskins",
      "allskins [skin]: Shows every player in one skin, or each in their own when you name none.",
      [&picture](gc::Console& k, const gc::Args& a) {
        picture.all_skins = a.size() < 2 ? std::string{} : a[1];
        k.print(picture.all_skins.empty() ? "Every player wears their own skin."
                                          : "Every player wears " + picture.all_skins + ".");
      });
  con.set_command_related("allskins", "baseskin noskins enemyskin teamskin");
  bind(cv,
       {.name = "teamskin",
        .flags = gc::kArchive,
        .help = "The skin every teammate wears.",
        .kind = gc::CvarKind::text,
        .values = "TEXT: that skin on every teammate; \"\": each their own (the default)",
        .related = "enemyskin teamcolor"},
       &picture.team_skin);
  bind(cv,
       {.name = "enemyskin",
        .flags = gc::kArchive,
        .help = "The skin every enemy wears.",
        .kind = gc::CvarKind::text,
        .values = "TEXT: that skin on every enemy; \"\": each their own (the default)",
        .related = "teamskin enemycolor"},
       &picture.enemy_skin);
  const auto colours = [&con](const char* name, const char* help, const char* who, int* top,
                              int* bottom) {
    con.add_command(name, help, [name, top, bottom, who](gc::Console& k, const gc::Args& a) {
      if (a.size() < 2) {
        k.print(*top < 0 ? std::string("Every ") + who + " wears their own colours."
                         : std::string("Every ") + who + " wears colours " + std::to_string(*top) +
                               " and " + std::to_string(*bottom) + ".");
        return;
      }
      if (a.size() > 3 || !parse_forced_colours(a[1], a.size() > 2 ? a[2] : "", top, bottom)) {
        k.print(std::string(name) + " takes one or two colours from 0 to 13, or off.");
        return;
      }
      k.print(*top < 0 ? std::string("Every ") + who + " wears their own colours."
                       : std::string("Every ") + who + " wears colours " + std::to_string(*top) +
                             " and " + std::to_string(*bottom) + ".");
    });
  };
  colours("teamcolor",
          "teamcolor [off | colour | top bottom]: Shows every teammate in one colour, or in a "
          "shirt and pants pair; off gives them their own.",
          "teammate", &picture.team_top, &picture.team_bottom);
  colours("enemycolor",
          "enemycolor [off | colour | top bottom]: Shows every enemy in one colour, or in a shirt "
          "and pants pair; off gives them their own.",
          "enemy", &picture.enemy_top, &picture.enemy_bottom);
  con.add_command(
      "fog",
      "fog <density> <red> <green> <blue> [alpha] [bias]: Sets the fog in the air until the next "
      "map.",
      [&picture](gc::Console& k, const gc::Args& a) {
        if (a.size() < 2) {
          k.print(picture.fog_serial == picture.fog_level
                      ? "The fog is the map's own."
                      : "The fog was last set to " + picture.fog + ".");
          return;
        }
        ge::bsp::MapFog f;
        if (!ge::bsp::parse_fog(a.rest(0), &f)) {
          k.print("fog: fog <density> <red> <green> <blue> [alpha] [bias], each a number");
          return;
        }
        picture.fog = ge::bsp::fog_words(f);
        ++picture.fog_serial;
      },
      gc::kStuffable);  // a level's program changes it as the player walks
  con.set_command_related("fog", "r_fog r_fog_density");
  ge::classic::classic_mode(
      bind(cv,
           {.name = "r_farland_warm",
            .flags = gc::kArchive,
            .help = "How much warmer the far land's air is than its own, in degrees C.",
            .min = -40,
            .max = 40,
            .values = "-40..40: that many degrees, below 0 colder, the snow coming down the "
                      "mountains and the lakes freezing (0 the default)"},
           &picture.far_warm));
  bind(cv,
       {.name = "gamma",
        .flags = gc::kArchive,
        .help = "The picture's brightness, lower brighter.",
        .min = 0.3,
        .max = 1.5,
        .values = "0.3..1.5: that gamma, 1 as drawn and 0.5 the brightest the menu offers (1 "
                  "the default)",
        .related = "vid_hwgamma r_modulate"},
       &picture.gamma);
  ge::bsp::app::add_air_cvars(cv, picture.air);
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"cl_deadbodyfilter", "cl_gibfilter"},
      {"enemycolor", "teamcolor enemyskin"},
      {"r_drawflame", "r_flames"},
      {"teamcolor", "enemycolor teamskin"},
      {"v_pentcshift", "v_quadcshift v_ringcshift v_suitcshift"},
      {"v_quadcshift", "v_pentcshift v_ringcshift v_suitcshift"},
      {"v_ringcshift", "v_quadcshift v_pentcshift v_suitcshift"},
      {"v_suitcshift", "v_quadcshift v_pentcshift v_ringcshift"},
      {"cl_gibfilter", "cl_deadbodyfilter"},
      {"r_itempulse", "r_respawns"},
      {"r_waterwarp", "r_wateralpha"},
      {"r_drawvweps", "cl_novweps"},
      {"r_powershells", "r_fullbrightskins"},
      {"v_contentblend", "v_quadcshift v_suitcshift"},
  };
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

}  // namespace detail::look

}  // namespace ge::classic::look
