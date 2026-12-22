// The switches' catalog and cvars (enhance_switches.hpp).
//
// ge:summary The classic-enhance switches' catalog and their cvars
// ge:keywords classicenhance switches catalog cvar bind bake options
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#include "shooters_edge/classic/enhance_switches.hpp"

#include <string>
#include <utility>

namespace ge::classic {

using S = Switches;

const SwitchSpec kSwitches[] = {
    {"r_textures_upscale", "TEXTURES", "ENHANCED TEXTURES",
     "The walls and floors upscaled and given depth. Off: the pack's own pictures.", &S::textures,
     false},
    {"r_upscaler", "TEXTURES", "TRAINED UPSCALER",
     "The trained network upscales the pictures. Off: the edge-aware kernel (a faster bake).",
     &S::upscaler, true},
    {"r_relief", "TEXTURES", "SURFACE RELIEF",
     "Normal and roughness maps light the bumps and shine of surfaces and of our own items. Off: "
     "flat surfaces.",
     &S::relief, false},
    {"r_parallax", "TEXTURES", "SURFACE DEPTH",
     "The height maps sink the mortar and cracks into the walls. Off: the bumps lie flat.",
     &S::parallax, false},
    {"r_glow", "TEXTURES", "GLOWING TEXELS",
     "The bright texels of lamps and signs glow. Off: they are just bright.", &S::glow, false},
    {"scr_upscale", "TEXTURES", "ENHANCED 2D ART",
     "The status bar, the menus and the font upscaled. Off: the pack's own pixels.", &S::pictures,
     false},
    {"r_rebake", "LIGHT", "REBAKED LIGHT",
     "The light bounces off the walls, coloured by them, worked out again. Off: the pack's light.",
     &S::rebake, false},
    {"r_flicker", "LIGHT", "LIVE LIGHTS",
     "Flames' light wavers with their fire and flickering lights glide. Off: steady flames and "
     "the lights' classic steps.",
     &S::flicker, false},
    {"r_shadows_live", "LIGHT", "SHADOWS",
     "The players, monsters and items cast shadows in the map's light. Off: no cast shadows.",
     &S::shadows, false},
    {"r_ao", "LIGHT", "CONTACT SHADE",
     "Corners, creases and the floor under the monsters and items darken where little light "
     "reaches. Off: the light as the map has it.",
     &S::ao, false},
    {"r_decals", "WORLD", "DECALS",
     "Scorch marks, bullet holes and blood that age on the walls. Off: no marks.", &S::decals,
     false},
    {"r_water", "LIQUIDS AND SKY", "WATER",
     "Water that reflects, refracts and ripples. Off: the pack's warped picture.", &S::water,
     false},
    {"r_lava", "LIQUIDS AND SKY", "LAVA",
     "Lava that glows, crusts and lights the room. Off: the pack's warped picture.", &S::lava,
     false},
    {"r_slime", "LIQUIDS AND SKY", "SLIME",
     "Slime that is thick and glows. Off: the pack's warped picture.", &S::slime, false},
    {"r_heathaze", "LIQUIDS AND SKY", "HEAT HAZE",
     "The hot air over lava bends the light, wavering what lies across it, more round a body "
     "burning in it. Off: still air.",
     &S::heathaze, false},
    {"r_fumes", "LIQUIDS AND SKY", "FUMES",
     "Acid fumes hang over slime and smoke over lava, thick round anything in them. Off: clear "
     "air.",
     &S::fumes, false},
    {"r_wade", "LIQUIDS AND SKY", "WADING",
     "Lava and slime part round a player wading through them and close slowly behind him, thick "
     "as they are; lava's crust tears open. A ball of lava hurled out heaves it, and coming down "
     "splashes. Off: a still surface.",
     &S::wade, false},
    {"r_teleports", "LIQUIDS AND SKY", "TELEPORTERS",
     "Teleporters drawn as a shimmering field. Off: the pack's warped picture.", &S::teleports,
     false},
    {"r_teleports_lit", "LIQUIDS AND SKY", "LIT TELEPORTERS",
     "The teleporters' field lit by the room it stands in, dim in a dark one. Off: it shines at "
     "full brightness wherever it is.",
     &S::teleports_lit, false},
    {"r_teleports_view", "LIQUIDS AND SKY", "TELEPORTER WINDOWS",
     "A teleporter you look into shows the place it sends you to, as through a window. Off: its "
     "field or its picture.",
     &S::teleports_view, false},
    {"r_skies", "LIQUIDS AND SKY", "SKIES",
     "A sky with depth, clouds and the evening light. Off: the pack's scrolling sky.", &S::skies,
     false},
    {"r_flames", "EFFECTS", "FIRE",
     "Torches and braziers burn as live fire. Off: the pack's painted flames.", &S::flames, false},
    {"r_bonfires", "EFFECTS", "BONFIRES",
     "Braziers burn as bonfires throwing sparks into the wind, lanterns brighter. Off: the "
     "pack's flame sizes.",
     &S::bonfires, false},
    {"r_muzzleflash_smoke", "EFFECTS", "MUZZLE FIRE",
     "Each shot's flash and smoke from the barrel. Off: the weapons' own flash.", &S::muzzles,
     false},
    {"r_explosions", "EFFECTS", "EXPLOSIONS",
     "Rockets and grenades explode in rolling fire, embers and smoke. Off: the classic burst.",
     &S::explosions, false},
    {"r_trails", "EFFECTS", "ROCKET TRAILS",
     "Rockets burn and trail fire into spreading smoke, grenades pale smoke. Off: the classic "
     "trail.",
     &S::trails, false},
    {"r_hits", "EFFECTS", "BULLET HITS",
     "Pellets and nails throw dust, chips and sparks of what they hit. Off: the classic puff.",
     &S::hits, false},
    {"r_blood", "EFFECTS", "BLOOD",
     "A body hit sprays blood by the weapon that hit it, and it splashes the walls and floor near. "
     "Off: the classic red specks.",
     &S::blood, false},
    {"v_ragdoll", "EFFECTS", "RAGDOLLS",
     "A monster or a player that dies falls limp the way the blow that killed it sends it, and "
     "lies as it lands; shot again, it moves. Off: the classic death animations.",
     &S::ragdolls, false},
    {"r_shells", "EFFECTS", "SPENT SHELLS",
     "The shotguns and machine guns throw out their spent shells, which bounce, clatter and lie "
     "where they fall for a while. Off: none.",
     &S::shells, false},
    {"r_flares", "EFFECTS", "FLARES", "Lights flare as glows. Off: the pack's flare sprite.",
     &S::flares, false},
    {"r_bubbles", "EFFECTS", "BUBBLES",
     "Bubbles that rise and wobble under water. Off: the pack's bubble sprite.", &S::bubbles,
     false},
    {"r_beams", "EFFECTS", "LIGHTNING BEAMS",
     "The lightning gun's bolt as a live, branching beam. Off: the pack's bolt models.", &S::beams,
     false},
    {"r_warps", "EFFECTS", "TELEPORT DUST",
     "A player teleporting away crumbles into ash the wind takes, and one arriving or spawning is "
     "blown back in out of it. Off: the pack's teleport flash, the player there at once.",
     &S::warps, false},
    {"r_respawns", "EFFECTS", "ITEM RESPAWNS",
     "Half a second before an item comes back it shows as a blue hologram that fills in until it "
     "is solid. Off: the item appears at once.",
     &S::respawns, false},
    {"r_missiles", "EFFECTS", "MONSTER ATTACKS",
     "Monsters' spit, fire bolts, magic and lasers glow, trail and splash. Off: the classic "
     "specks.",
     &S::monsters, false},
    {"r_burning", "EFFECTS", "BURNING",
     "A player in lava smokes, chars and catches small flames, one in slime fumes and is etched; "
     "it wears off a few seconds after he is out. Off: no change.",
     &S::burning, false},
    {"r_fog", "AIR", "FOG",
     "Fog and haze in the distance and in the rooms. Off: clear air, but for a fog the game itself "
     "hangs over a map.",
     &S::fog, false},
    {"r_fog_areas", "AIR", "FOG IN AREAS",
     "Lit fog where a map lays it: its fog volumes and the haze over lava and slime. Off: the "
     "game's own.",
     &S::fog_areas, false},
    {"r_clouds", "AIR", "LOW CLOUDS", "Low cloud over the open levels. Off: the sky alone.",
     &S::clouds, false},
    {"r_wind", "AIR", "WIND", "A wind that moves flames, smoke and loose things. Off: still air.",
     &S::wind, false},
    {"r_reflections", "PICTURE", "REFLECTIONS",
     "Wet and glossy surfaces reflect the room. Off: no reflections.", &S::reflections, false},
    {"r_bloom", "PICTURE", "BLOOM", "Bright lights bleed a soft glow. Off: a hard picture.",
     &S::bloom, false},
    {"r_models_upscale", "MODELS", "ENHANCED SKINS",
     "The monsters' and weapons' skins upscaled. Off: the pack's skins.", &S::models, false},
    {"r_models_smooth", "MODELS", "SMOOTH SHADING",
     "The models shaded smooth across their facets. Off: flat facets.", &S::smooth, false},
    {"r_viewmodel_light", "MODELS", "LIT WEAPONS",
     "The held weapon lit by the room and its flashes. Off: the classic flat light.", &S::weapons,
     false},
    {"s_upscale", "SOUND", "ENHANCED SOUNDS",
     "Every sound cleaned of hiss and brought to 48 kHz. Off: the pack's sounds.", &S::sounds,
     false},
    {"s_acoustics", "SOUND", "ROOM ACOUSTICS",
     "Sounds echo by the room they are in. Off: dry sound.", &S::acoustics, false},
};
const size_t kSwitchCount = sizeof(kSwitches) / sizeof(kSwitches[0]);

const std::string_view kSwitchGroups[] = {"TEXTURES",        "LIGHT",   "WORLD",
                                          "LIQUIDS AND SKY", "EFFECTS", "AIR",
                                          "PICTURE",         "MODELS",  "SOUND"};
const size_t kSwitchGroupCount = sizeof(kSwitchGroups) / sizeof(kSwitchGroups[0]);

std::span<const SwitchSpec> switches() { return {kSwitches, kSwitchCount}; }

const SwitchSpec* find_switch(std::string_view id) {
  for (const SwitchSpec& s : switches()) {
    if (s.id == id) return &s;
  }
  return nullptr;
}

SwitchWords switch_words(const SwitchSpec& s, bool on_by_default) {
  // The hint is the menu's: what the switch does on, then " Off: " and what is left off. The
  // help is its first sentence; the rest of what it does on (a second sentence) goes with 1.
  const std::string_view hint = s.hint;
  const size_t off_at = hint.find(" Off: ");
  const std::string_view on = hint.substr(0, off_at);
  std::string_view off =
      off_at == std::string_view::npos ? std::string_view{} : hint.substr(off_at + 6);
  if (!off.empty() && off.back() == '.') off.remove_suffix(1);
  const size_t stop = on.find(". ");
  SwitchWords w;
  w.help = std::string(stop == std::string_view::npos ? on : on.substr(0, stop + 1));
  std::string more;
  if (stop != std::string_view::npos) {
    more = std::string(on.substr(stop + 2));
    if (!more.empty() && more.back() == '.') more.pop_back();
    if (!more.empty() && more[0] >= 'A' && more[0] <= 'Z') more[0] = char(more[0] - 'A' + 'a');
  }
  std::string off_text = off.empty() ? std::string("off") : std::string(off);
  if (!off_text.empty() && off_text[0] >= 'A' && off_text[0] <= 'Z')
    off_text[0] = char(off_text[0] - 'A' + 'a');
  w.values = "0: " + off_text + (on_by_default ? "" : " (the default)") +
             "; 1: " + std::string(s.text) + " on" + (more.empty() ? "" : ", " + more) +
             (on_by_default ? " (the default)" : "");
  return w;
}

void bind_switches(console::Cvars& cvars, Switches* values, console::Overlap overlap) {
  static const Switches kDefaults;
  // The names and help must outlive the registry's copy of them only for this call.
  for (const SwitchSpec& s : switches()) {
    const std::string name(s.id);
    const SwitchWords words = switch_words(s, kDefaults.*s.field);
    console::CvarSpec spec;
    spec.name = name;
    spec.fallback = kDefaults.*s.field ? "1" : "0";
    spec.flags = console::kArchive;
    spec.help = words.help;
    spec.kind = console::CvarKind::boolean;
    spec.min = 0;
    spec.max = 1;
    spec.values = words.values;
    // ROOM ACOUSTICS is also the engine's setting (platform/window_cvars.hpp, registered first):
    // one setting, both readers written.
    const bool engine_has = s.id == "s_acoustics" && cvars.find(name) != nullptr;
    spec.overlap = engine_has ? console::Overlap::same : overlap;
    cvars.bind(spec, &(values->*s.field));
  }
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"r_burning", "r_fumes r_heathaze r_wade"},
      {"r_decals", "r_hits"},
      {"r_flares", "r_flames"},
      {"r_fumes", "r_burning r_heathaze"},
      {"r_heathaze", "r_fumes r_burning"},
      {"r_hits", "r_decals r_shells"},
      {"r_missiles", "r_trails"},
      {"r_wade", "r_burning"},
      {"r_flicker", "r_flames"},
      {"r_parallax", "r_relief r_textures_upscale"},
      {"r_rebake", "r_loadlit"},
      {"r_respawns", "r_itempulse"},
      {"r_shells", "r_hits"},
      {"r_wind", "r_flames r_bonfires"},
      {"scr_upscale", "r_upscaler s_upscale"},
      {"r_bonfires", "r_flames r_wind"},
      {"r_relief", "r_parallax r_textures_upscale"},
      {"r_upscaler", "r_textures_upscale scr_upscale"},
      {"s_upscale", "scr_upscale r_textures_upscale"},
      {"r_beams", "cl_fakeshaft"},
      {"r_explosions", "r_trails"},
      {"r_flames", "r_drawflame r_flicker r_bonfires"},
      {"r_teleports", "r_teleports_lit r_teleports_view r_warps"},
      {"r_teleports_lit", "r_teleports"},
      {"r_teleports_view", "r_teleports"},
      {"r_textures_upscale", "r_relief r_parallax r_upscaler"},
      {"r_clouds", "r_fog"},
      {"r_fog", "r_clouds r_fog_areas"},
      {"r_fog_areas", "r_fog r_heathaze"},
      {"r_trails", "r_missiles r_explosions"},
      {"r_warps", "r_teleports r_respawns"},
      {"s_acoustics", "volume"},
  };
  for (const auto& [word, related] : kRelated)
    if (auto* cvar = cvars.find(word)) cvar->related = related;
}

}  // namespace ge::classic
