// A RECORDED GAME TURNED INTO A VIDEO: a demo of any format (demo.hpp) played at its own pace on a
// fixed frame clock, each picture drawn offscreen by the window's own world frame (world_draw.hpp:
// the map, the entities and doors where the demo has them, the level's statics, the HUD off the
// demo's stats) and read back, and its sound (demo_sound.hpp: the pack's recordings the demo's
// sound messages start, the level's loops, the ambience) and the players' voices (demo_voice.hpp,
// from a `.qwdv` or `.mvdv`) rendered beside it, both written by engine/capture into one file:
// an `.mp4` (H.264 or HEVC from the platform's encoder), a `.webm` (AV1 and Opus) or an `.mkv`.
//
// THE CLOCK is the video's: picture k shows the demo as it stands once its clock has passed
// k / fps seconds (the demo frames up to there read, as `playdemo` reads them), and every sound a
// frame starts is played on the sample that frame's time falls on, so a shot heard and a shot seen
// are within a frame of each other whatever the machine's speed. The video's clock runs on through
// the levels: a level's start (whose own clock starts over) and a stall between two frames longer
// than `kMostDemoGap` move it on by no more than that, so a long pause in a recording does not
// become a long still in the video. A picture is drawn between the last two demo frames read
// (demo_lerp.hpp, `lerp`), so a recording made at any rate moves smoothly at the video's.
//
// A CLIP is a part of the demo: from `from_s` on the play bar's timeline (timedemo.hpp's
// `DemoTimeline`, the same clock as this one) for `seconds`, or one of the tracked player's
// highlights (demo_highlights.hpp) with `highlight` = N, its window from the moment's lead-in to
// its hold. The frames before the clip are read and not drawn, and their sounds are not played.
// A file named `.gif` is an animated GIF (engine/lab/gif.hpp: shrunk to `gif_width`, one palette
// of 256 colours, no sound), which needs no encoder; every other name is a video as above.
//
// THE WORDS: with `text`, the upper left says the map, the clock, whose eyes and the score
// (demo_caption.hpp), and with `messages` the recorded player's notify lines (pickups, deaths,
// `say` and `say_team`) under them and the centre prints in the middle, in the packs' own console
// font when they carry one (classic-enhance's copy in the pack's cache first). The HUD draws the
// packs' status bar pictures when they have them (client/content/classic_pictures.hpp, as the
// window does), else the free set.
//
// The run's report (`DemoVideoReport`) says what went in: pictures, seconds, levels, the sounds
// played and the names no pack had, the voices heard, the file's bytes and its codec.
//
// ge:summary A demo turned into a video: pictures on the GPU, its sounds and voices, one file
// ge:keywords demo-video demovideo export video mp4 webm mkv record demo-to-video frame-clock
// ge:keywords sound voice qwdv mvdv capture h264 av1 opus offscreen readback
// ge:keywords clip gif animated-gif highlight from-to start-end excerpt caption text conchars
// ge:keywords demo_placed demo-players other-players player-colours smooth lerp between-frames
// ge:keywords autotrack hottest-player
// ge:skill shooter replay render
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/raster.hpp"
#include "render/view.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_autotrack.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::client {

inline constexpr double kMostDemoGap = 0.25;  // the most one demo frame moves the video's clock, s

struct DemoVideoOptions {
  int death_cam = 0;  // v_deathcam (death_view.hpp): dead, the eyes on the player's head
  std::string demo;   // as `find_demo` takes it: `demo1`, a pack's file, a path
  // Where the game stands and the folder opened, for a recording of the other program than the one
  // `files` holds the packs of (timedemo.hpp's `demo_program`); "": every recording from `files`.
  std::string basedir, folder;
  std::string file;       // the video: .mp4, .webm, .mkv or .gif ("" in memory: `memory`)
  std::string container;  // "mp4" or "mkv"; "" by the file's name (Matroska in memory)
  std::vector<uint8_t>* memory = nullptr;  // with no file: the video's bytes, when not null
  // The HUD as the player set it (its places, the frag feed and the team overlay on or off,
  // `hud_sbar`): the video's HUD starts as a copy. Null: the stock table.
  const ::shooters_edge::hud::Hud* hud_from = nullptr;
  // The weapon in the recorded player's hand, held as these settings have the player's own
  // (`r_viewmodel_*`; movie_hand.hpp); null: none is drawn. A game that draws it itself (Quake III
  // Arena) does so either way.
  const ::shooters_edge::view::ViewSettings* hand = nullptr;
  int width = 1280, height = 720;
  double fov = 0;  // demo_video_fov, degrees (0: the picture's own; demo_upright.hpp)
  double fps = 30;
  std::string codec = "auto";  // capture/video.hpp: auto, h264, hevc, av1; "" uncompressed (.mkv)
  int crf = 30;                // av1's quality
  double seconds = 0;          // the most video, s (0: the whole demo)
  double from_s = 0;           // the clip's start on the demo's timeline, s
  int highlight =
      0;  // 1..: the tracked player's Nth highlight is the clip (overrides the two above)
  bool gif = false;     // an animated GIF (also when `file` ends in .gif)
  int gif_width = 480;  // a GIF's width, px (the height in proportion)
  int track = -1;       // a multiview recording's player (-1: the lowest playing)
  // A multiview recording's camera on the hottest player, cut by cut (demo_autotrack.hpp); `track`
  // is then ignored.
  bool autotrack = false;
  bool autotrack_many = false;  // `autotrack`, where the recording has every player in it
  AutotrackSettings autotrack_set;
  // The recording keeps our own server's named effects as a live stream does
  // (`Demo::named_effects`): a lab's own, never a file a player has.
  bool named_effects = false;
  bool hud = true;
  const GameAdapter* game = nullptr;   // whose recordings it opens (null: the home game's)
  const XraySettings* xray = nullptr;  // players through walls (demo_xray); null none
  bool text = true;      // the words in the upper left (demo_caption.hpp: the packs' console font)
  bool messages = true;  // the prints, the chat and the centre prints the recorded player read
  bool sound = true;
  bool lerp =
      true;  // drawn between the demo's frames (demo_lerp.hpp), as `demo_lerp` in the window
  bool curve = true;  // each move's speed carried across the frames (`demo_lerp 2`)
  bool even = true;   // and its pace evened out (demo_pace.hpp; classic mode: never)
  // Quake's bob, strafe roll and damage kick rebuilt on the eye (demo_eyes.hpp) by
  // `view_row` (null: the classic row); false: the eye as recorded.
  bool classic_view = true;
  const ge::camera::FirstPersonRow* view_row = nullptr;
  double jolt = 0;            // v_jolt times v_motion: what blasts, blows and landings do to it
  float behind = 0;           // cam_thirdperson's distance behind the player, units (0: his eyes)
  float volume = 0.5f;        // the game's sounds, under the voices
  float voice_volume = 1.5f;  // the players' voices, over the game as voice chat is
  const look::Picture* picture = nullptr;  // the look (null: the classic look's defaults)
};

struct DemoVideoReport {
  std::string found;   // where the demo was read from
  std::string format;  // single, client, multiview; "+ voice" for a voice format
  int64_t frames = 0;
  double seconds = 0;
  int levels = 0;
  int64_t demo_frames = 0;
  int64_t sounds = 0, missing_sounds = 0, loops = 0;
  int64_t voice_messages = 0, voice_frames = 0, voice_concealed = 0;
  uint32_t talkers = 0;  // a bit a slot heard
  int64_t bytes = 0;
  // The marks the clip's gunfire and hits left on the walls (r_decals, r_blood): the holes and
  // craters pressed over it, and the blood of every kind live in the marks' pool at its end.
  int64_t holes = 0, blood = 0;
  std::string container;  // mp4, webm, matroska
  std::string codec;
  bool anywhere = false;  // H.264 with AAC: phones play it too
  std::string adapter;
  double from_s = 0, to_s = 0;  // the clip's window on the demo's timeline, s
  double length_s = 0;          // the clip's length asked for, s (0: to the end)
  std::string highlight;        // the highlight that made it ("": none)
  std::string text_font;        // the words' type: cache, packs or charset ("": no words)
  std::string hud_art;          // the status bar's pictures: packs or free
  AutotrackPlan autotrack;      // with `autotrack`: the cuts the camera followed
};

// Called with each picture as it goes into the file (a lab's strip): its index and its time on
// the demo's timeline.
using DemoVideoPicture = std::function<void(int64_t frame, double t, const ge::lab::Picture&)>;
// Called before each picture is drawn with the state between frames it is drawn from (a lab's
// chart of what moved and how far).
using DemoVideoLerp = std::function<void(const DemoLerp&)>;

// What a demo has standing in the world this frame, for `FxFrame::models`: its entities with a
// model (not the eye's own), the other players in their colours, the level's statics. The video
// and the window's playback (`playdemo`, `timedemo`) both draw these.
// `own_alpha`: the share of the tracked player's own figure shown when `draw_own` draws it.
void demo_placed(const DemoState& s, std::vector<Placed>& out, bool draw_own = false,
                 float own_alpha = 1);

// A demo's frame as the effects read it (world_fx.hpp's FxScene): `fx`'s explosions, temporary
// entities and missiles (demo_fx.hpp), what stands in the world (`demo_placed`), the players as
// bodies (alive unless a multiview marks one dead), the eye's own as the local player (his place,
// his health for the hit's flash, his glow). `map`: the level's faces (null: none).
void demo_fx_scene(const DemoState& s, const DemoFx& fx, const LoadedMap* map,
                   const ge::render::FrameView& view, FxScene& out);
// The game's own things of `s`'s frame (Quake III Arena's scene, its figures, its fog) handed to
// their drawer in `out`; none for a game the shared things draw whole.
void demo_frame_things(const DemoState& s, FxFrame& out);
// `s`'s frames since the last draw (its effects) into `fx`, then the effects stepped for this
// draw into `out` (its models too): what the window's playback, a joined game and the video draw.
void demo_fx_step(const DemoState& s, DemoFx& fx, const LoadedMap* map,
                  const ge::render::FrameView& view, FxState& state, double t, double dt,
                  FxFrame& out);

// A JUMP IN TIME: `jumps` (DemoPlayback::jumps) is another number than `out` had, so `fx` and
// `state` forget all they kept off the frames before (who lay dead, who was in flight, what was
// hurt), as at a level's start; only the marks on the walls stay. True when it was one. Called
// right after the playback's step, before the frame's switches are set.
bool demo_fx_jump(uint32_t jumps, const DemoState& now, DemoFx& fx, FxState& state, FxFrame& out);

// THE MATCH'S FIGURES READ WITH THE WORLD, for a game whose figures are no entry of the server's
// model list (its module has `frame_things`, client_module.hpp): each client's "model/skin" as
// `s` names them ("": a slot no one is in); empty for any other game. `demo_models` and
// `figures_due` (map_load.hpp) read a world with them and tell when to read it again.
std::vector<std::string> demo_figures(const DemoState& s);

// `o.demo` from `files` into `o.file` on `device`. False with the reason and the next step.
bool demo_video(ge::gpu::Device& device, const SearchPath& files, const DemoVideoOptions& o,
                DemoVideoReport& report, std::string& error,
                const DemoVideoPicture& picture = nullptr,
                const DemoVideoLerp& picture_lerp = nullptr);

// The report as `-demovideo` prints it: where from and to, the clip, the pictures, the file, the
// sounds, a line each.
std::vector<std::string> demo_video_lines(const DemoVideoOptions& o, const DemoVideoReport& r);

// `-demovideo <demo> <file>` on the window's command line: `args`' demo turned into a video with
// no window on a device of its own, the view riding `playback.track`, the report printed. First
// `console` is put in the newer look and reads video.cfg from the game folder or the current
// folder, then `args`' + words again (video_cfg.hpp's `apply_video_cfg`); the size, rate, codec,
// words and HUD are then `playback.video`'s (its cvars) where `args` gives no flag. The exit code:
// 0 done, 1 no GPU device, 2 the export failed or `playback.video` names no size.
// With `--beside=<pid>` (video_save.hpp) it works for that window: `file` has no extension (the
// codec's is added, and a number when there is one of that name), it gives way to everything else,
// says how far it is, and ends when the window has.
int demo_video_main(ge::console::Console& console, const Args& args, const SearchPath& files,
                    const shooters_edge::look::Picture& picture, const DemoPlayback& playback,
                    const ::shooters_edge::hud::Hud* hud = nullptr,
                    const ::shooters_edge::view::ViewSettings* hand = nullptr);

// The words' type: classic-enhance's copy of the packs' glyph sheet in the packs' cache, else
// the packs' own as `game`'s client row reads it; `from` says which ("charset" with neither:
// `glyphs` left empty).
void caption_type(const SearchPath& files, const GameAdapter& game, ge::ui::Image& glyphs,
                  std::string& from);

}  // namespace shooters_edge::client
