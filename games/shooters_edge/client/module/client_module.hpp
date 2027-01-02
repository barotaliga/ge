// THE CLIENT'S GAME MODULES: what each classic game built into Shooter's Edge answers for the
// shared client (the window, its effects and its pictures), so the shared client never names a
// game. One row per module SE_GAMES builds, `<id>/client/<id>_module.cpp` defining
// `<id>_client_module`; `client_modules.cpp` is written at configure time with a row for each.
// The server's rows are server/game_module.hpp, the network's net/net_module.hpp.
//
// - **A gun's flash** (`flash_ejection`): the spent cases a flash value throws, for the game whose
//   effects carry flash values (shells.hpp). A null entry: the game has none.
// - **Its recordings** (demo.hpp's open_demo and next_frame): a container of its own unwrapped to
//   the one view the reader plays, a recording of its format begun, its next frame, and the
//   player a multiview recording follows, and what its entities fly as by their effect bits.
// - **The listen server** (listen.cpp): its own events, its blasts' and hits' look, its world's
//   effects once a rules frame.
// - **The player's view**: the held weapon, the HUD's snapshot and the field of view its rules
//   keep themselves, and a recording's held weapon.
//
// Rows grow as the shared client's questions move onto the table (docs/goals/M60.md, slice (b)).
//
// ge:summary The client's game module table: each built game's answers for the shared client
// ge:keywords client-module module-table se_games modular-build client_modules flash-ejection
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/sky_row.hpp"
#include "bsp/windows.hpp"
#include "shooter/places.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/client/hud/caption_glyphs.hpp"
#include "shooters_edge/client/hud/signs.hpp"

namespace ge::classic::content {
struct SearchPath;
struct OpenedModel;
}  // namespace ge::classic::content

namespace ge::replay {
struct SiteReading;  // recording_site.hpp
}
namespace ge::replay::metadata {
struct DemoReader;  // metadata_index.hpp
}
namespace ge::shooter {
class ObituaryBook;
struct TeamInfo;
}  // namespace ge::shooter

namespace ge::bsp {
struct Map;
}  // namespace ge::bsp

namespace ge::bsp::app {
struct FrameFog;
}

namespace ge::console {
class Console;
struct Args;
}  // namespace ge::console

namespace ge::viewmodel {
struct HeldModel;
}  // namespace ge::viewmodel

namespace shooters_edge::hud {
struct Status;
}  // namespace shooters_edge::hud

namespace shooters_edge::view {
struct ViewSettings;
struct HandFrame;
}  // namespace shooters_edge::view

namespace shooters_edge::server {
struct NetEvent;
struct RulesCommon;
}  // namespace shooters_edge::server

namespace shooters_edge::profiles {
struct RemixArms;
}

namespace shooters_edge::client {

// In place of a figure's corpse marks (ClientModule::corpse_marks): a man, his bones found by his
// shape.
inline constexpr std::string_view kHumanMarks = "human";

// The frames `first` to `last` of figure `model`: a death it still acts in.
struct DyingAct {
  std::string_view model;
  int first = 0, last = 0;
};

struct CampaignRow;
struct WatchedRow;

struct ConfigPreset;

struct Ejection;
struct GameAdapter;
struct GameBindings;
class GameScreen;
struct ScreenSetup;
struct GameCvarValues;
struct DemoState;
struct DemoFx;
struct DemoModuleView;
struct DemoViewAround;
struct Q3Scene;
struct HeldState;
struct PlayerState;
struct VoiceStanding;
struct ViewState;
struct Demo;
struct DemoArchive;
struct DemoPacking;
struct DemoBoard;
class DemoRecord;
class DemoWords;
struct TrimRange;
struct Missile;
struct Listen;
struct Effect;
enum class DemoRead : uint8_t;

class GameRecording;
struct ConvertStream;
struct ReplayFace;
enum class DemoFormat : uint8_t;
struct JoinedRecord;

// A game's own sorted scene of one frame, for a game whose module derives one from it: its things
// (world_things.hpp) take it back as their own type. Read while the frame is drawn, never kept.
struct GameScene {
  virtual ~GameScene() = default;
};

// A game's own things in one frame: its scene sorted for a drawer, and each client's figure and
// skin as the frame names them ("": none).
struct FrameThings {
  const Q3Scene* q3 = nullptr;
  const GameScene* scene = nullptr;  // any other game's (above); null: none
  // Each slot's figure: a whole figure's line (Quake III's q3_figure_key), or a body's name with
  // its skin in `skins`.
  std::span<const std::string> figures, skins;
  std::string_view material_swaps;  // the map materials the rules swap now (46 maps)
  // The fog that grows with distance now, on a 46 map (bsp/app/distance_fog.hpp); null: none.
  // It lives as long as the frame.
  const ge::bsp::app::FrameFog* distance_fog = nullptr;
  // A 46 map shown without the light laid on it (bsp/app/material_draw.hpp's
  // `MaterialView::unlit`), as a night scope shows it.
  bool unlit = false;
  // How many of the viewer's own footsteps the game has counted, or a number that changes with each
  // (shooter/footfalls.hpp's `told`); -1: it says nothing.
  int own_steps = -1;
};

// A BROADCAST WATCHED THROUGH ONE PLAYER'S EYE (`ClientModule::live_eye`): the growing stream
// (a replay file, tv/node.hpp's `Watch::stream`) turned into the game's own recording of the
// followed player, block by block, so the demo reader plays it as it grows.
struct LiveEye {
  virtual ~LiveEye() = default;
  // The whole blocks of `stream` not read yet, the eye's recording appended to `out`. False with
  // the reason when a block does not read.
  virtual bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
                    std::string& error) = 0;
  virtual int64_t blocks() const = 0;  // the stream's blocks read so far
  // From the next frame it writes, the eye of `slot` (a slot nobody is in: the eye stays).
  virtual void follow(int slot) = 0;
  virtual int following() const = 0;  // the slot whose eye it writes (-1: none yet)
  // How far the recording's own clock is ahead of the stream's at `stream_ms`, ms: what else the
  // stream tells (the players' commands) is timed by it.
  virtual int64_t ahead_ms(int64_t /*stream_ms*/) const { return 0; }
};

// WHERE A GAME'S FIGURE HAS ITS EYES, ITS NECK AND ITS SKULL (`v_body`, own_body.hpp), in map
// units from the game's eye, measured on the figure's standing frame. Every build keeps the eye in
// front of the chest at the deepest look down (75 degrees), so it never looks out from inside the
// figure. As it stands: a man whose chest's front is 3 to 6 units ahead of his middle under the
// eye, the chin 5 units under it, the shoulders 7, the skull's nod a little behind and under it.
struct OwnBodyUnits {
  double ahead = 4;
  double neck_below = 7, neck_behind = 1;
  double nod_below = 3, nod_behind = 4;
  double hide = 6;
};

struct FaceMarks;  // client/figures/talking_face.hpp
struct GuestLook;  // client/figures/guest_model.hpp
struct FrontFace;  // client/figures/front_face.hpp
struct FilmCast;   // client/movie/film_cast.hpp

struct ClientModule {
  const char* id;  // "q2": the game module's id (server/game_module.hpp)
  // It plays a sound of its own on every hit its server tells of: the shared hit tick stays away
  // (client/hud/hit_mark.hpp).
  bool beeps_on_hit = false;
  // The cases a gun's flash value throws (`monster`: a monster's flash), null for none.
  const Ejection* (*flash_ejection)(int value, bool monster) = nullptr;
  // A container of the game's own in `bytes` replaced by the one view the reader plays (the
  // container kept in `out.multiview_source`): 1 done, 0 not its container, -1 refused (`error`).
  int (*demo_unwrap)(std::vector<uint8_t>& bytes, Demo& out, std::string& error) = nullptr;
  // `out` begun as a recording of the game's format when `bytes` is one; false: it is not. The
  // loaded game's is asked first, so two games that record in one shape each read their own.
  bool (*demo_begin)(std::span<const uint8_t> bytes, Demo& out) = nullptr;
  // The next frame of a recording `demo_begin` began.
  DemoRead (*demo_next)(Demo& d, std::string& error) = nullptr;
  // What the game knows of how a match stands past the shared state, put on the board a recording
  // is listed with (demo_board.hpp): its scores, its teams' own, its mode. Null: nothing more.
  void (*demo_board)(const DemoState& s, DemoBoard& b) = nullptr;
  // Its recordings read into the metadata standard, a reader for each kind that has one
  // (demo_metadata.hpp); listed by `demo_metadata_readers`.
  std::span<const ge::replay::metadata::DemoReader* const> metadata_readers = {};
  // The games its recordings are of by the standard's names ("quake2"), as a replay file's header
  // names them too: a recording that describes itself is listed by its word alone when it names one
  // of them. Of two, the game played alone first and the one played over the network last.
  std::span<const std::string_view> metadata_games = {};
  // The game's own words for `d`, one of its recordings, whose file is called `name`.
  std::unique_ptr<DemoWords> (*metadata_words)(const Demo& d, std::string_view name) = nullptr;
  // One player's recording cut to a stretch of its frames (demo_trim.hpp), for a merge of views
  // that keeps only what all of them cover.
  bool (*demo_trim)(const std::vector<uint8_t>& recording, const TrimRange& range,
                    std::vector<uint8_t>& out, std::string& error) = nullptr;
  // The power whose run is worth watching that player `slot` holds in this frame ("quad"), for a
  // recording's moments (demo_story.hpp); null: none, or not told.
  const char* (*demo_power)(const DemoState& s, int slot) = nullptr;
  // Its formats told only by their first bytes, tried after every module's `demo_begin` (and on
  // a voice recording, which none of those take): `out` begun from `bytes` (a header it reads
  // taken off), 1 begun, 0 none of its formats, -1 refused (`error`); and the next frame of one.
  // Its formats in a player's words for a file no module takes ("a single-player demo (...)").
  int (*demo_begin_last)(std::vector<uint8_t>& bytes, Demo& out, std::string& error) = nullptr;
  DemoRead (*demo_next_last)(Demo& d, std::string& error) = nullptr;
  const char* demo_words = nullptr;
  // Its own archive of recordings (demo_archive.hpp), opened by the demo player and listed by a
  // web source; null: none.
  const DemoArchive* archive = nullptr;
  // Where its recordings lie on the net (replay/recording_site.hpp): `known`, the public archives a
  // player can add, and `own`, a kind of site its community keeps that is asked a question rather
  // than for its whole list. Filled when a list of sites is read (client/demos/demo_sites.hpp).
  void (*demo_sites)(ge::replay::SiteReading& out) = nullptr;
  // Its own packings of one recording (demo_archive.hpp), read wherever a recording is.
  std::span<const DemoPacking> packings{};
  // Its record of the watched player over a recording of its own (demo_record.hpp, `demo_status`):
  // one begun for `d` when `d` is its, null when it is not or it keeps none.
  std::unique_ptr<DemoRecord> (*demo_record)(const Demo& d) = nullptr;
  // Its glyph sheet read off its packs (caption_glyphs.hpp), the demo video's corner written in it;
  // null: the engine's charset.
  CaptionGlyphsFn caption_glyphs = nullptr;
  // WHO STANDS IN ITS FRAMES (demo_players.hpp): a player its frame gives no model is one it hides
  // (Quake's, Quake II's). False, the default: its players carry no model and show all the same.
  bool modelless_is_hidden = false;
  // A SHORT MATCH OF ITS OWN, WRITTEN IN CODE, as its own recording's bytes: the recording player
  // and at least one other in his sight, named, needing no pack. Every game has one: the checks
  // that hold each ported game to what the shared client shows play it
  // (tests/shooters_edge_live_map_games_test.cpp).
  std::vector<uint8_t> (*sample_recording)() = nullptr;
  // A multiview recording's view moved to the player in `slot`; false with the reason.
  bool (*demo_follow)(Demo& d, int slot, std::string& error) = nullptr;
  // Its servers' own recordings of a match (`sv_autorecord`; demo_v2.hpp): the part of a broadcast
  // frame that is its multiview recording's next bytes. False when the frame holds none.
  bool (*broadcast_part)(std::span<const uint8_t> frame,
                         std::span<const uint8_t>& recording) = nullptr;
  // A LIVE BROADCAST OF ITS SERVERS' that is no recording (Quake III Arena's match of every
  // player, tv_live.hpp) read as one player's eye: a reader of `stream` (its header whole so
  // far), null when the stream is not its game's.
  std::unique_ptr<LiveEye> (*live_eye)(std::span<const uint8_t> stream) = nullptr;
  // What an entity of a recording it began flies as, by its effect bits; false: no missile.
  bool (*effects_missile)(int effects, Missile& m) = nullptr;
  // A game whose frame comes sorted in its own scene (not in the shared entities and temporary
  // entities): its shots in flight and its blasts added to the shared effects' (demo_fx.hpp).
  void (*effects_frame)(const DemoState& s, DemoFx& fx) = nullptr;
  // Beside it: those shots put where `drawn`, a picture between two frames, has them (their
  // models are drawn there).
  void (*missiles_at)(const DemoState& drawn, std::span<Missile> missiles) = nullptr;
  // A game library's entity's mark by its effect bits (its trail's mark, its spinning lights);
  // false: none.
  bool (*effects_mark)(int effects, Missile& m) = nullptr;
  // THE LISTEN SERVER'S EVENTS (listen.cpp's take_named): an event of its own (a gun's flash,
  // a burst, specks) taken whole into the listen's effects and sounds, or `e` marked (a flash's
  // cases) and left to the shared look (false). Asked of every module.
  bool (*listen_named)(Listen& l, const server::NetEvent& ev, Effect& e) = nullptr;
  // For the module whose look the hits take (listen_look): a blast's kind byte by its event's
  // name (empty: our rules' plain blast) on the explosion the shared code pushed, and its specks
  // on a classic hit.
  void (*listen_blast)(Listen& l, std::string_view name, const ge::shooter::Vec3f& at) = nullptr;
  void (*listen_puff)(const server::NetEvent& ev, Effect& hit) = nullptr;
  // Another game's shot told by name (classic/told_shot.hpp) under this one's rules: the event's
  // name this game draws for it; and, asked of the game the weapon is of, the round it fires as
  // the engine's strikes name it (Effect::round; empty: none).
  const char* (*told_own)(const ge::classic::ToldShot& shot) = nullptr;
  std::string_view (*told_round)(int32_t weapon) = nullptr;
  // A point effect of its own by its kind byte (its code on `e`, its sound); false: not its own.
  bool (*listen_point)(Listen& l, const server::NetEvent& ev, Effect& e) = nullptr;
  // Once a rules frame of its game: what its world throws (an item's glow, a pad's specks).
  void (*listen_frame_fx)(Listen& l, const server::RulesCommon& s) = nullptr;
  // THE PLAYER'S VIEW under the rules that run (each asked of every module, the first that
  // answers taken): the held weapon when its rules keep the hand themselves (held.cpp's
  // step_held), the HUD's snapshot of its own player (view.cpp's status_of), and the field of
  // view its rules are told from the player's `fov` (settings.cpp's send_user_info).
  bool (*held)(const Listen& l, const PlayerState& p, const ViewState& v, HeldState& s,
               const view::ViewSettings& settings, std::span<const ge::viewmodel::HeldModel> models,
               double t, double dt, view::HandFrame& out) = nullptr;
  bool (*status)(const Listen& l, double t, hud::Status& out) = nullptr;
  bool (*sent_fov)(const Listen& l, double fov, double& sent) = nullptr;
  // A player's team line (shooter/team_overlay.hpp) off its rules when they are not a program
  // the window reads by field (hud_overlays.cpp's team rows of the game it hosts).
  bool (*listen_team)(const Listen& l, int slot, ge::shooter::TeamInfo& out) = nullptr;
  // A level's stated map checksum (`stated`, a recording's or a joined server's) against the map
  // file's: the line that says they differ (`server`: joined), "" when they match or it is not
  // the game's to say. Asked of every module.
  std::string (*map_version)(std::string_view stated, std::span<const uint8_t> file,
                             bool server) = nullptr;
  // THE WORLD DRAWN: a map of its family's sky (its world entity's keys, or the game's default)
  // into `name`, `axis` ("x y z") and `rotate` (degrees a second); false: not its family. And its
  // adapter (game_adapter.hpp), for another game's map read as that game stores it.
  bool (*map_sky)(const ge::bsp::Map& map, std::string& name, std::string& axis,
                  std::string& rotate) = nullptr;
  const GameAdapter& (*adapter)() = nullptr;
  // Who and what a film made in the game can show (client/movie/film_cast.hpp); null: a film of
  // it is cut from its recordings alone.
  void (*film_cast)(FilmCast& cast) = nullptr;
  // ONE OF ITS FIGURES DRESSED for another game's window (client/figures/guest_model.hpp): the
  // model file `file` in `look`, as one model with its own pictures. Null: as its adapter opens it.
  bool (*open_guest)(const ge::classic::content::SearchPath& files, const GuestLook& look,
                     const std::string& file, ge::classic::content::OpenedModel& out,
                     std::string& error) = nullptr;
  // THE SKIES ITS MAPS STAND UNDER in the modern look (bsp/sky_row.hpp): a row for
  // each of its own skies by name, or for one map. A game with none keeps its maps' own skies where
  // its materials draw them.
  std::span<const ge::bsp::SkyRow> (*sky_rows)() = nullptr;
  // WHICH OF ITS MAPS' PICTURES ARE WINDOWS (bsp/windows.hpp), drawn as real glass in the modern
  // look. A game with none keeps its windows as its maps draw them.
  std::span<const ge::bsp::WindowRow> (*window_rows)() = nullptr;
  // A PLAYER STOOD STILL on a map for a hub's Settings page (client/tv/still_scene.hpp): the state,
  // its eye and angles set, filled in as a frame of one of its recordings would, a player a little
  // hurt with a weapon in his hands. Null: the page shows the map with nobody there.
  void (*still_player)(DemoState& s) = nullptr;
  // A recording of its format's held weapon (DemoState::module's): its place in the held set.
  int (*demo_weapon)(const DemoState& s) = nullptr;
  // ... and the lit model it draws in the weapon's place while it burns (HandFrame::lit).
  void (*demo_lit)(const DemoState& s, std::span<const ge::viewmodel::HeldModel> models,
                   view::HandFrame& f) = nullptr;
  // ... and the frame of a held model of `count` frames that the frame sent shows (a weapon worn
  // from another game has its own few: `cr_items`). Null: the frame sent.
  int (*demo_frame)(const DemoState& s, int weapon, int frame, int count) = nullptr;
  // What its rules fire and draw under `cr_items <items>` when `items`'s module lends its things at
  // run time (classic/lent_things.hpp); null for a game it has no places for. Kept by address.
  const profiles::RemixArms* (*lent_arms)(std::string_view items) = nullptr;
  // ITS SOUNDS HEARD AS ANOTHER GAME'S (`cr_sounds <game>`, any classic game's id): the sound that
  // game plays where its own plays `name` (as its sound list names it; a player's own by its `*`
  // name, "*jump1.wav"), read from that game's files first; "" when that game makes no such sound,
  // `name` itself when it has no pair. The answer is `name` or lives for good. Null: the shared
  // pairs of Quake's and Quake II's sounds (profiles/remix_sounds.hpp), which know those two alone.
  std::string_view (*heard_as)(std::string_view name, std::string_view game) = nullptr;
  // WHERE ITS MATCH STANDS for the announcer, the awards, the blood and the hit beep
  // (`cr_announcer`, `cr_awards`, `cr_hurt`, `cr_hitsound`: remix_voice.hpp), read off a demo of
  // its format or a server of its own joined, into a standing with nothing set; false: not known,
  // the shared reading (the classic protocol's centre prints, scores and settings) stands.
  bool (*voice_standing)(const DemoState& s, VoiceStanding& out) = nullptr;
  // Whether that weapon fires a shot going from its frame `before` to `now`, for one of ours held
  // in its place (own_held.hpp), whose fire is its own.
  bool (*demo_fires)(int weapon, int before, int now) = nullptr;
  // How far the rules are through loading the weapon held, 0..1; below 0: not loading. A game with
  // this hook loads when its rules do: the hand never loads by itself after a shot.
  double (*demo_reload)(const DemoState& s) = nullptr;
  // A recording of its format's own things in the frame last read, for the world's drawer of
  // them (world_fx.hpp's FxFrame takes them). They point into `s` and live as long as it stands
  // unchanged. A module with this hook has its match's figures read with the world
  // (`demo_figures`, demo_video.hpp).
  FrameThings (*frame_things)(const DemoState& s) = nullptr;
  // A recording of its format drawn between two frames (demo_lerp.hpp): its own view of the
  // frame (`DemoState::module_view`) as it stands `f` of the way from `from`'s to `to`'s, 0..1,
  // into `drawn`, which the hook makes or uses again when no one else holds it. `around` holds
  // the frames' views on either side, for the curve through them (demo_lerp.hpp's THE CURVE).
  void (*view_between)(const DemoModuleView& from, const DemoModuleView& to, float f,
                       std::shared_ptr<DemoModuleView>& drawn,
                       const DemoViewAround& around) = nullptr;
  // Its view drawn `late_s` seconds past the newest frame while the next is not in yet (a frame
  // late or lost): what the format moves on by itself carried on from `to`'s, into `drawn` as
  // above. Null: the newest frame's view stands until the next comes.
  void (*view_late)(const DemoModuleView& to, float late_s,
                    std::shared_ptr<DemoModuleView>& drawn) = nullptr;
  // ITS OWN SCREEN (game_screen.hpp): the 2D it draws itself, made once by the window.
  std::unique_ptr<GameScreen> (*make_screen)(const ScreenSetup& setup) = nullptr;
  // The HUD's status of the player on a server of its own joined (`s` the client's recording, read
  // as it comes) at time `t` s; false: not its server.
  bool (*joined_status)(const DemoState& s, double t, hud::Status& out) = nullptr;
  // The colour its original lights the room with as the weapon in hand whose model is `model`
  // fires, into `rgb`; false: not one of its weapons, or no light.
  bool (*shot_colour)(std::string_view model, float rgb[3]) = nullptr;
  // Whether the players of places `a` and `b` are on one team, on a server joined. Null: the same
  // `team` key while the server's `teamplay` is on (client/chat/voices_heard.hpp).
  bool (*team_mates)(const DemoState& s, int a, int b) = nullptr;
  // ITS SETTINGS (cvar_layers.cpp's add_game_cvars): its own layer on the console while it is the
  // game loaded, over the session's values and the window's structs.
  void (*add_cvars)(ge::console::Console& c, GameCvarValues& v, const GameBindings& b) = nullptr;
  // ITS DEATH LINES for the frag feed (hud_overlays.hpp): what its servers print when a player
  // dies, as templates (%1 the victim, %2 the killer), for a game whose profile has no words.
  void (*obituaries)(ge::shooter::ObituaryBook& book) = nullptr;
  // ITS RECORDINGS (listen_record.cpp): the listen game's own recording when its rules play `l`
  // (the map's place names `places` in its signon), begun now; null under other rules. A joined
  // server's recording's extension ("dm2") and its own words for `record` there.
  std::unique_ptr<GameRecording> (*listen_recording)(const Listen& l,
                                                     const ge::shooter::Locs* places) = nullptr;
  const char* recording_extension = nullptr;
  void (*joined_record)(ge::console::Console& c, const ge::console::Args& a,
                        JoinedRecord& j) = nullptr;
  // ITS CONVERSIONS (demo_convert.cpp): the stream from `from` to `to` when the pair is its own,
  // null when it is not; and the pairs it has, in a player's words, for the refusal of others.
  std::unique_ptr<ConvertStream> (*convert_stream)(DemoFormat from, DemoFormat to) = nullptr;
  const char* convert_words = nullptr;
  // ITS RECORDINGS ON THE REPLAY FILE (demo_v2.cpp): packed on a track of its own, read back.
  const ReplayFace* replay = nullptr;
  // ITS LOOK: its rules' world rows carry Quake II's look bits
  // (shooters_edge/games/q2/defs/q2_look.hpp); whether its item with this model turns where it
  // lies, and whether its light pulses there (drawn so under other rules too).
  bool q2_look_bits = false;
  bool (*item_turns)(std::string_view model) = nullptr;
  bool (*item_glows)(std::string_view model) = nullptr;
  // Whether this model is a piece of one of its bodies (a head, meat): it bleeds as it flies under
  // rules that have no look bit to say so, and a figure that turns into one was torn apart.
  bool (*bleeding_piece)(std::string_view model) = nullptr;
  // THE BONES ITS FIGURES FALL BY (v_ragdoll, fallen_makeup.hpp): the marks of the figure with this
  // model file; empty: none, and it dies as its game animates it.
  std::string_view (*corpse_marks)(std::string_view model) = nullptr;
  // WHERE ITS FIGURES' FACES ARE (talking_face.hpp), for a film to have them speak and look about:
  // the marks of the figure with this model file, null: none.
  const FaceMarks* (*face_marks)(std::string_view model) = nullptr;
  // AND FOR ONE TO SMILE, WINK AND BLINK (moved_face.hpp): where the painted face is on the model
  // file that holds the head, null: none marked.
  const FrontFace* (*front_face)(std::string_view model) = nullptr;
  // AND WHEN ONE OF THEM IS NOT DEAD YET: its deaths that still act (a last shot, a stagger), each
  // drawn as its game animates it until that is over; only then does the body fall.
  std::span<const DyingAct> dying_acts{};
  // Its rules' weapons' view models in their weapon order (remix's renamed looks, `sv_wear`).
  void (*held_view_models)(std::vector<std::string_view>& out) = nullptr;
  // WHAT IT MARKS OVER A CARRIER'S HEAD (signs.hpp, r_carrier_mark): a row a thing carried, told by
  // the effect bit its servers give him. Empty: nothing.
  std::span<const CarrierMark> carriers{};
  // ITS WORDS: its rules answer the console's game words themselves (`help` alone, `inven`, ...:
  // net/game_commands.cpp sends them on); false: Quake's impulses stand in where there are some.
  bool rules_words = false;
  bool fires_q2_arms =
      false;  // its rules fire Quake II's weapons whole (their trails, hits, blasts)
  // Its settings pack laid under the player's own (client/window/home_preset.hpp). Null: none.
  const ConfigPreset* preset = nullptr;
  // Its figure's build for your own body in your eyes.
  OwnBodyUnits own_body{};
  // Its single-player campaigns in the window (campaign_host.hpp). Null: it plays none there.
  const CampaignRow* campaign = nullptr;
  // The player one watches recorded as controls (watched_row.hpp). Null: this game can't.
  const WatchedRow* watched = nullptr;
};

// The first module's map_version line for these (""; none says the map differs).
std::string map_version(std::string_view stated, std::span<const uint8_t> file, bool server);
// The first module's shot_colour of the weapon in hand whose model is `model`; false: none's.
bool shot_colour(std::string_view model, float rgb[3]);

// `exts` with every module's recording extension after them: the names a match's file may not
// take (match_name.hpp's free_match_file).
std::vector<std::string> recording_extensions(std::vector<std::string> exts);

// The rows SE_GAMES built (written at configure time from client_modules.cpp.in).
std::span<const ClientModule* const> client_modules();
// The module whose recordings are of `game` (`metadata_games`); null: none of this build's.
const ClientModule* module_of_recordings(std::string_view game);
// The row of the game `id`, or null when it is not in this build.
const ClientModule* client_module(std::string_view id);
// The first built row's campaigns (null: no built game plays one in the window).
const CampaignRow* home_campaign();

}  // namespace shooters_edge::client
