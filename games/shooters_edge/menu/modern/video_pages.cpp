// THE MODERN MENU: Video, and under it Graphics (nearly every row set by Quality) and Effects.
//
// ge:summary The modern menu's rows: video, graphics and effects
// ge:keywords modern-menu menu_modern video graphics effects quality resolution fps vsync shadows
// ge:keywords textures anti-aliasing blood
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

// Quality's names by the level of `r_quality` they stand for; Very High is the level the game
// ships at. The levels between read Custom (main_menu.cpp `quality_row`).
constexpr Choice kQuality[] = {{"Classic", "0"},   {"Low", "2"},    {"Medium", "4"}, {"High", "6"},
                               {"Very High", "9"}, {"Ultra", "10"}, {"Auto", "auto"}};
constexpr Choice kRenderer[] = {{"Software", "soft"}, {"OpenGL", "gl"}};
constexpr Choice kWindow[] = {{"Window", "0"}};
constexpr Choice kMaxFps[] = {
    {"Display", "cl_maxfps_hz 1"},           {"Off", "cl_maxfps_hz 0;cl_maxfps 0"},
    {"60", "cl_maxfps_hz 0;cl_maxfps 60"},   {"77", "cl_maxfps_hz 0;cl_maxfps 77"},
    {"120", "cl_maxfps_hz 0;cl_maxfps 120"}, {"144", "cl_maxfps_hz 0;cl_maxfps 144"},
    {"240", "cl_maxfps_hz 0;cl_maxfps 240"}, {"360", "cl_maxfps_hz 0;cl_maxfps 360"},
    {"500", "cl_maxfps_hz 0;cl_maxfps 500"}};
constexpr Choice kLatency[] = {{"Off", "0"}, {"On", "1"}, {"Variable", "2"}};
constexpr Choice kShowFps[] = {{"Off", "0"}, {"On", "1"}, {"Graph", "2"}};
constexpr Choice kScale[] = {{"25%", "0.25"}, {"50%", "0.5"}, {"100%", "1"}};
constexpr Choice kDisplay[] = {{"Current", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}};
constexpr Choice kTextures[] = {{"Original", "0"}, {"Enhanced", "1"}};
constexpr Choice kFilter[] = {{"Game", "r_texturemode \"\";r_anisotropy 0"},
                              {"Nearest", "r_texturemode GL_NEAREST;r_anisotropy 1"},
                              {"Smooth", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 1"},
                              {"2x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 2"},
                              {"4x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 4"},
                              {"8x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 8"},
                              {"16x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 16"}};
constexpr Choice kDepth[] = {{"Off", "r_relief 0;r_parallax 0"},
                             {"Bumps", "r_relief 1;r_parallax 0"},
                             {"Deep", "r_relief 1;r_parallax 1"}};
constexpr Choice kLighting[] = {{"Original", "r_living 0"}, {"Live", "r_living -1"}};
// MetalFX is Apple's: offered on a Mac alone.
constexpr Choice kSmooth[] = {{"Off", "0"},
                              {"TAA", "1"},
                              {"FSR 1", "2"},
                              {"FSR 2", "3"},
#if defined(__APPLE__)
                              {"MetalFX", "4"}
#endif
};
constexpr Choice kRays[] = {{"Off", "0"}, {"Shadows", "1"}, {"Reflections", "2"}, {"All", "3"}};
constexpr Choice kShadows[] = {{"Off", "r_shadows_live 0"},
                               {"Low", "r_shadows_live 1;r_shadows_live_quality low"},
                               {"Medium", "r_shadows_live 1;r_shadows_live_quality medium"},
                               {"High", "r_shadows_live 1;r_shadows_live_quality high"}};
constexpr Choice kMoving[] = {{"Off", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}};
constexpr Choice kGlass[] = {{"Low", "1"}, {"Medium", "2"}, {"High", "3"}};
constexpr Choice kWater[] = {{"Off", "r_water 0"},
                             {"Low", "r_water 1;r_water_quality low"},
                             {"Medium", "r_water 1;r_water_quality medium"},
                             {"High", "r_water 1;r_water_quality high"}};
constexpr Choice kSkies[] = {{"Off", "r_skies 0"},
                             {"Low", "r_skies 1;r_skies_quality low"},
                             {"Medium", "r_skies 1;r_skies_quality medium"},
                             {"High", "r_skies 1;r_skies_quality high"}};
constexpr Choice kBlood[] = {{"Off", "r_blood 1;r_blood_amount 0"},
                             {"Original", "r_blood 0"},
                             {"Low", "r_blood 1;r_blood_amount 0.5"},
                             {"Normal", "r_blood 1;r_blood_amount 1"},
                             {"High", "r_blood 1;r_blood_amount 2"}};
constexpr Choice kExplosions[] = {{"Original", "r_explosions 0;r_trails 0"},
                                  {"New", "r_explosions 1;r_trails 1"}};
constexpr Choice kHits[] = {{"Original", "r_hits 0;r_decals 0"}, {"New", "r_hits 1;r_decals 1"}};
constexpr Choice kLava[] = {{"Original", "r_lava 0;r_slime 0"}, {"New", "r_lava 1;r_slime 1"}};
constexpr Choice kTeleports[] = {{"Original", "r_teleports 0;r_teleports_view 0"},
                                 {"New", "r_teleports 1;r_teleports_view 0"},
                                 {"Window", "r_teleports 1;r_teleports_view 1"}};
constexpr Choice kOldNew[] = {{"Original", "0"}, {"New", "1"}};
constexpr Choice kFlashlight[] = {{"Off", "0"}, {"Auto", "1"}, {"On", "2"}};

constexpr std::string_view kVideo = "video", kGraphics = "graphics", kEffects = "effects";

constexpr Entry kRows[] = {
    also(pick(kVideo, "r_quality", "Quality", kQuality,
              "The whole picture at once. Classic is the game as it first looked."),
         "graphics preset level"),
    pick(kVideo, "vid_ref", "Renderer", kRenderer,
         "Which of the original pictures Classic shows: the software one, or the 3D card's."),
    door(kVideo, "graphics", "Graphics", "graphics", "Quality, piece by piece."),
    door(kVideo, "effects", "Effects", "effects", "Blood, explosions, smoke and the flashlight."),
    also(
        {
            .page = kVideo,
            .id = "vid_fullscreen",
            .text = "Display Mode",
            .kind = ItemKind::choice,
            .hint = "A window, or the whole screen at one of its sizes.",
            .needs = "vid_fullscreen",
            .target = Target::client,
            .choices = kWindow,
            .modes_from = "vid_modelist",
        },
        "fullscreen resolution size mode"),
    toggle(kVideo, "vid_noborder", "Borderless", "The window without its frame."),
    advanced(pick(kVideo, "vid_display", "Display", kDisplay, "The screen the game opens on.")),
    also(dial(kVideo, "gamma", "Brightness", 0.5, 1.5, 0.05,
              "How dark or bright the picture is; 1 leaves it as it is."),
         "gamma dark light"),
    also(dial(kVideo, "fov", "Field of View", 80, 130, 1, "How wide you see."), "fov angle wide"),
    pick(kVideo, "vid_vsync", "V-Sync", kOffOn,
         "On stops the picture tearing, and adds a little delay."),
    also(pairs(kVideo, "maxfps", "Max FPS", "cl_maxfps", kMaxFps,
               "The most pictures a second. Display: as many as the screen shows."),
         "frame rate cap limit"),
    pick(kVideo, "vid_lowlatency", "Low Latency", kLatency,
         "Less delay from hand to picture. Variable: for a variable refresh screen."),
    advanced(pick(kVideo, "vid_framegen", "Frame Generation", kOffOn,
                  "Pictures drawn between the real ones, on cards that can.")),
    pick(kVideo, "vid_hdr", "HDR", kOffOn, "Brighter highlights on a screen made for it."),
    pick(kVideo, "scr_showfps", "Show FPS", kShowFps, "The frame rate in a corner."),

    pick(kGraphics, "r_scale", "Render Scale", kScale,
         "How much of the screen's detail is drawn; less is faster."),
    also(pick(kGraphics, "r_scale_smooth", "Anti-Aliasing", kSmooth,
              "Smooths jagged edges. FSR 1 works only below 100% scale."),
         "aa taa fsr metalfx msaa jagged"),
    advanced(percent(kGraphics, "r_scale_sharpen", "Sharpening", 0, 1, 0.1,
                     "Crisper edges after smoothing.")),
    pick(kGraphics, "r_textures_upscale", "Textures", kTextures,
         "The game's own pictures, or the same ones redrawn in high detail."),
    also(pairs(kGraphics, "filter", "Texture Filter", "r_texturemode", kFilter,
               "How floors and walls look at a slant. Game: as the look draws them."),
         "anisotropic bilinear trilinear blocky pixels"),
    advanced(pairs(kGraphics, "depth", "Surface Depth", "r_relief", kDepth,
                   "Walls and floors with bumps, or with real depth in the joints.")),
    pairs(kGraphics, "lighting", "Lighting", "r_living", kLighting,
          "The light the map was made with, or light that moves and falls live."),
    also(pairs(kGraphics, "shadows", "Shadows", "r_shadows_live", kShadows,
               "The shadows players, monsters and items cast."),
         "shadow"),
    advanced(dial(kGraphics, "r_shadows_lights", "Shadow Lights", 1, 16, 1,
                  "How many lamps near you cast shadows.")),
    advanced(pick(kGraphics, "r_shadows_moving", "Rocket Shadows", kMoving,
                  "How many flying lights, such as rockets, cast shadows.")),
    advanced(pick(kGraphics, "r_ao", "Contact Shadows", kOffOn,
                  "Soft shade in corners and under things.")),
    also(advanced(pick(kGraphics, "r_raytrace", "Ray Tracing", kRays,
                       "Traced light instead of shadow maps. Costs a lot.")),
         "rtx rays"),
    pick(kGraphics, "r_reflections", "Reflections", kOffOn, "Wet and polished floors mirror."),
    advanced(pick(kGraphics, "r_glass", "Glass", kGlass, "How finely windows bend the light.")),
    pairs(kGraphics, "water", "Water", "r_water", kWater, "Waves, mirrors and depth in the water."),
    advanced(pairs(kGraphics, "sky", "Sky", "r_skies", kSkies, "Clouds with depth and light.")),
    advanced(pick(kGraphics, "r_fog", "Fog", kOffOn, "Mist where a map asks for it.")),
    pick(kGraphics, "r_bloom", "Bloom", kOffOn, "A glow round lamps and fire."),

    also(pairs(kEffects, "blood", "Blood", "r_blood", kBlood, "How much is spilled."), "gore"),
    pick(kEffects, "v_ragdoll", "Ragdolls", kOffOn, "The dead fall and tumble as bodies do."),
    pairs(kEffects, "explosions", "Explosions", "r_explosions", kExplosions,
          "Blasts and rocket trails."),
    also(advanced(pairs(kEffects, "hits", "Bullet Hits", "r_hits", kHits,
                        "Sparks, dust and holes where shots land.")),
         "decals marks holes"),
    also(advanced(pick(kEffects, "r_shells", "Shells", kOffOn, "Spent shells fall to the floor.")),
         "brass"),
    advanced(pick(kEffects, "r_muzzleflash_smoke", "Muzzle Smoke", kOffOn,
                  "Smoke from the barrel after a shot.")),
    advanced(pairs(kEffects, "lava", "Lava and Slime", "r_lava", kLava, "How they flow and glow.")),
    advanced(pairs(kEffects, "teleports", "Teleporters", "r_teleports", kTeleports,
                   "Window: you see the other side before you step in.")),
    advanced(pick(kEffects, "r_powerups", "Powerups", kOldNew,
                  "Powerups that show what they do, on the item and on who wears it.")),
    advanced(pick(kEffects, "r_heathaze", "Heat Haze", kOffOn, "Hot air shimmers.")),
    advanced(dial(kEffects, "r_particles_scale", "Particle Size", 0.5, 4, 0.25,
                  "Bigger specks show plainly where a shot lands.", "x")),
    pick(kEffects, "r_flashlight", "Flashlight", kFlashlight,
         "A light of your own. Auto: only where it is dark."),
    advanced(percent(kEffects, "r_flashlight_brightness", "Flashlight Power", 0, 4, 0.25,
                     "How bright it is.")),
    advanced(percent(kEffects, "r_flashlight_width", "Flashlight Width", 0.3, 2, 0.1,
                     "How wide its beam is.")),
    advanced(dial(kEffects, "r_flashlight_kelvin", "Flashlight Colour", 2000, 12000, 500,
                  "Lower is warmer, higher is bluer.", "K")),
};

}  // namespace

std::span<const Entry> video_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
