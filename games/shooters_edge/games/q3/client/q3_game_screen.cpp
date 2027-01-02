// Quake III Arena's own screen: q3_game_screen.hpp.
//
// ge:summary Quake III Arena's own screen: a frame's view fed to the HUD, laid out and drawn
// ge:keywords q3 game-screen hud draw_recorded q3_hud_match
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"

#include "hud/net_graph.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <utility>

#include "camera/pose.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/classic/own_icons.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/world/map_line.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_draw.hpp"
#include "shooters_edge/games/q3/client/q3_crosshair_name.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_obituary.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_view.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

extern const ClientModule q3_client_module;

void q3_hud_match(const DemoState& ds, const Q3DemoView& view, hud::Q3HudInput& in) {
  in.level_start = view.level_start;
  in.snapshot_time = view.server_time;
  in.snapshot_message = view.snapshot_message;
  in.server_commands = view.server_commands;
  in.game_type = view.game_type;
  in.leader = view.leader;
  in.runner_up = view.runner_up;
  in.frag_limit = view.frag_limit;
  in.capture_limit = view.capture_limit;
  in.red_flag = view.red_flag;
  in.blue_flag = view.blue_flag;
  in.warm_up = view.warm_up;
  in.vote_since = view.vote_since;
  in.vote_yes = view.vote_yes;
  in.vote_no = view.vote_no;
  in.vote_text = view.vote_text;
  in.team_vote_since = view.team_vote_since;
  in.team_vote_yes = view.team_vote_yes;
  in.team_vote_no = view.team_vote_no;
  in.team_vote_text = view.team_vote_text;
  in.faces.clear();
  size_t used = 0;  // one past the last slot with a name
  for (size_t slot = 0; slot < ds.names.size(); ++slot)
    if (!ds.names[slot].empty()) used = slot + 1;
  in.faces.resize(used);
  for (size_t slot = 0; slot < used; ++slot) {
    if (ds.names[slot].empty()) continue;
    hud::Q3HudFace& face = in.faces[slot];
    const std::string& figure = ds.figures[slot];
    const std::string folder = "models/players/" + (figure.empty() ? "sarge" : figure);
    face.name = ds.names[slot];
    face.head_model = folder + "/head.md3";
    face.head_icon = folder + "/icon_" + (ds.skins[slot].empty() ? "default" : ds.skins[slot]);
    face.playing = !ds.spectator[slot];
    face.team = slot < view.cards.size() ? view.cards[slot].team : 0;
  }
}

void q3_roster_of(const DemoState& ds, const Q3DemoView& view, hud::Q3Roster& roster) {
  roster.own_slot = view.player.client;
  roster.game_type = view.game_type;
  size_t n = 0;
  for (size_t slot = 0; slot < ds.names.size(); ++slot) {
    if (ds.names[slot].empty()) continue;
    if (n == roster.players.size()) roster.players.emplace_back();
    hud::Q3RosterPlayer& p = roster.players[n++];
    p.name = ds.names[slot];  // the string's room kept from the last frame
    p.slot = static_cast<int>(slot);
    p.team = slot < view.cards.size() ? view.cards[slot].team : 0;
    p.bot_skill = slot < view.cards.size() ? view.cards[slot].bot_skill : 0;
  }
  roster.players.resize(n);
}

void q3_board_of(const DemoState& ds, const Q3DemoView& view, hud::Q3BoardInput& in) {
  namespace gc = ge::classic;
  const gc::Q3PlayerState& me = view.player;
  in.time = view.server_time;
  in.client = me.client;
  in.own_team = me.persistant[gc::kQ3PersTeam];
  in.own_score = me.persistant[gc::kQ3PersScore];
  constexpr int kTied = 0x4000;  // the place's bit that says it is shared
  in.rank = me.persistant[gc::kQ3PersRank] & ~kTied;
  in.tied = (me.persistant[gc::kQ3PersRank] & kTied) != 0;
  in.game_type = view.game_type;
  in.red = view.red_score;
  in.blue = view.blue_score;
  in.warm_up = view.warm_up != 0;
  in.rows.clear();
  in.rows.reserve(view.scores.size());
  for (const Q3ScoreLine& line : view.scores) {
    hud::Q3BoardRow& row = in.rows.emplace_back();
    const auto c = static_cast<size_t>(line.client);
    const Q3PlayerCard& card = view.cards[c];
    row.client = line.client;
    row.score = line.score, row.ping = line.ping, row.minutes = line.minutes;
    row.team = card.team;
    row.bot_skill = card.bot_skill;
    row.handicap = card.handicap;
    row.wins = card.wins, row.losses = card.losses;
    row.flag = (line.powers & (1 << gc::kQ3PowerNeutralFlag)) != 0 ? 3
               : (line.powers & (1 << gc::kQ3PowerRedFlag)) != 0   ? 1
               : (line.powers & (1 << gc::kQ3PowerBlueFlag)) != 0  ? 2
                                                                   : 0;
    row.ready = line.client < 16 && (me.stats[gc::kQ3StatClientsReady] & (1 << line.client)) != 0;
    row.muted = c < 32 && (ds.muted >> c & 1u) != 0;
    if (c >= ds.names.size()) continue;
    const std::string folder =
        "models/players/" + (ds.figures[c].empty() ? std::string("sarge") : ds.figures[c]);
    row.name = ds.names[c];
    row.head_model = folder + "/head.md3";
    row.head_icon = folder + "/icon_" + (ds.skins[c].empty() ? "default" : ds.skins[c]);
  }
}

namespace {

// The crosshairs read so far forgotten: each is read again when next asked.
void forget_crosshairs(Q3HudArt& art) {
  for (char c = 'a'; c <= 'j'; c++) art.pictures.erase(std::string("gfx/2d/crosshair") + c);
}

// The player's own picture (`crosshair_image`) put in the crosshairs' place, or taken out of it.
void players_crosshair_as(const ge::hud::CrosshairSettings& set, Q3HudArt& art) {
  const ge::ui::Image none;
  bool shown = false;
  const ge::ui::Image* drawn = ge::hud::crosshair_picture(set, none, 1, {}, &shown).image;
  const uint64_t of = drawn == &set.picture ? set.picture.revision : 0;
  if (of == art.players_crosshair_of) return;
  art.players_crosshair_of = of;
  art.players_crosshair = {};
  if (of != 0) {
    const auto side = static_cast<float>(std::max(set.picture.width, set.picture.height));
    art.players_crosshair = {.game = "player", .marks = {set.picture}, .density = side / 24};
  }
  forget_crosshairs(art);
}

// Quake III's own HUD draws its crosshair (q3_hud.hpp), as big and where the shared
// crosshair_size, crosshair_x and crosshair_y say: 1 is its side of 24, the place in the field's
// units, held inside the field.
// `r_crosshair`'s style stands in the picture's place, kept in `art` for the draw.
void crosshair_as(const ge::hud::CrosshairSettings& set, hud::Q3HudSwitches& on, Q3HudArt& art) {
  const auto inside = [](double v, float most) {
    return static_cast<int>(std::clamp(static_cast<float>(v), -most / 2, most / 2));
  };
  on.crosshair_size = std::clamp(static_cast<float>(set.size * 24), 1.0f, hud::kQ3FieldHeight);
  on.crosshair_x = inside(set.offset[0], hud::kQ3FieldWidth);
  on.crosshair_y = inside(set.offset[1], hud::kQ3FieldHeight);
  players_crosshair_as(set, art);
  on.crosshair_styled = ge::hud::draws_crosshair_style(set);
  if (!on.crosshair_styled) return;
  art.crosshair_style.style = set.style;
  art.crosshair_style.size = set.size;
  art.crosshair_style.alpha = set.alpha;
  art.crosshair_style.colour = set.colour;
  art.crosshair_style.gap = set.gap;
  art.crosshair_style.thickness = set.thickness;
  art.crosshair_style.outline = set.outline;
}

}  // namespace

Q3GameScreen::Q3GameScreen(const ClientModule& m, const ScreenSetup& setup)
    : GameScreen(m), shared_2d_(setup.shared_2d), console_(setup.console) {
  art.files = setup.files;
  q3_read_voices_from(setup.files);  // the death lines word a figure by its table's voice
}

server::Q3ModuleCore* Q3GameScreen::hosted_core() {
  if (!hosted_ || !hosted_->fault.empty()) return nullptr;
  return q3_cgame_module(*hosted_);
}

void Q3GameScreen::pictures(const ClassicPictures& pics) {
  std::filesystem::path cache = pics.enhanced ? pics.cache : std::filesystem::path{};
  if (pics.crosshair.game != art.crosshair.game ||
      pics.crosshair.marks.size() != art.crosshair.marks.size()) {
    // Another game's crosshairs, or the packs' own again: each read again when next asked.
    art.crosshair = pics.crosshair;
    forget_crosshairs(art);
  }
  if (cache == art.cache && pics.own_things == art.own_things) return;
  // Every picture read so far was read from the other source: read each again when next asked.
  art.cache = std::move(cache);
  art.own_things = pics.own_things;
  art.pictures.clear();
  loading = {};
  figures = {};
  hosted_figures_ = {};
  sun_of_ = nullptr;
  if (!art.own_things) return;
  constexpr int kOwnIcon = 128;  // texels a side: twice the packs' own
  for (const ge::classic::OwnIconRow& row : ge::classic::own_icon_rows())
    if (row.game == "q3")
      if (ge::ui::Image ours = ge::classic::own_icon(row.thing, kOwnIcon, kOwnIcon); !ours.empty())
        art.pictures[std::string(row.picture)].image = std::move(ours);
}

void Q3GameScreen::remix_reset(const RemixFiles& remix) {
  // Another game's things worn have their pictures in its packs, open beside this game's.
  art.worn_files = remix.files.vfs.sources.empty() ? nullptr : &remix.files;
  art.pictures.clear();
  worn_names_ = {};
  worn_art_ = {}, worn_figures_ = {}, worn_materials_ = {}, worn_keys_ = {};
  worn_read_ = false;
  worn_bar = {};
  over_kept_ = {};
  over_art_ = {};
  if (remix.arms != nullptr && remix.arms->items == "q1" && !remix.files.vfs.sources.empty()) {
    over_art_ = load_classic_pictures(remix.files, false).hud;
    over_art_.finish();
  }
}

bool Q3GameScreen::draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules,
                               const SearchPath& files, const RemixFiles& remix,
                               const hud::Status& st, bool match,
                               const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                               double t, int width, int height) {
  (void)rules;
  if (remix.files.vfs.sources.empty()) return false;
  const bool worn = remix.worn != nullptr && remix.worn->items == module->id;
  const bool arms = remix.arms != nullptr && remix.arms->items == module->id && st.lent.set;
  if (!worn && !arms) return false;
  return draw_worn(dl, remix, files, q3_worn_of(st, worn ? remix.worn : nullptr), st, match,
                   crosshair, centre, t, width, height);
}

bool Q3GameScreen::draw_worn(ge::ui::DrawList& dl, const RemixFiles& remix, const SearchPath& files,
                             const Q3Worn& now, const hud::Status& st, bool match,
                             const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                             double t, int width, int height) {
  if (!worn_read_) {
    worn_read_ = true;
    worn_art_.files = &remix.files;
    worn_materials_ = ge::classic::content::open_materials(remix.files);
    worn_art_.materials = &worn_materials_.book;
    if (remix.played == "q1") worn_keys_ = load_classic_pictures(files, false).hud;
  }
  worn_art_.cache = art.cache;
  worn_art_.crosshair = art.crosshair;
  worn_art_.keep_shape = on.wide;
  worn_art_.seconds = t;
  q3_worn_step(worn_bar, now, st, centre, t);
  const int draw2d = shared_2d_ != nullptr ? shared_2d_->draw2d : 2;
  ops.clear();
  if (draw2d == 0) return true;
  hud::Q3HudInput in;
  in.on = on;
  in.on.fps = 0;  // the window's corner counts the frames
  in.on.status = on.status && draw2d != 1;
  if (crosshair != nullptr)
    crosshair_as(*crosshair, in.on, worn_art_);
  else
    in.on.crosshair = 0;
  const bool own_figure = remix.figure != nullptr && remix.figure->player == module->id;
  q3_worn_input(worn_bar, st, match, own_figure ? remix.figure->folder : "sarge", in);
  hud::q3_hud_layout(in, ops);
  if (in.on.status) q3_worn_keys(st, worn_keys_, worn_art_, ops);
  draw_q3_hud(dl, worn_art_, ops, width, height, &worn_figures_);
  return true;
}

bool Q3GameScreen::draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map,
                                int width, int height) {
  if (game != module->id) return false;
  return draw_q3_loading(dl, loading, art, map, width, height);
}

bool Q3GameScreen::draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double t, int width,
                                int height) {
  (void)t;
  if (shown.game != module->id) return false;
  return draw_q3_connect(dl, loading, art, shown, width, height);
}

void draw_q3_view_border(ge::ui::DrawList& dl, Q3HudArt& art, int share, int width, int height) {
  if (share >= 100) return;
  constexpr float kTile = 64;
  const Q3HudPicture* tile = q3_hud_picture(art, "gfx/2d/backtile");
  draw_view_border(dl, tile != nullptr ? &tile->image : nullptr, kTile, kTile,
                   view_rect(width, height, share), width, height);
}

// A MOD'S OWN CLIENT GAME: a mod folder's `vm/cgame.qvm`, hosted the first time a frame asks
// (q3_cgame_host.hpp). It starts again on a new stream, the server's next map, a clock run back (a
// seek) or another screen size; once it stops, or with none, our own HUD draws.
bool Q3GameScreen::draw_hosted(ge::ui::DrawList& dl, const Q3DemoView& view, int width,
                               int height) {
  constexpr std::string_view kCgame = "vm/cgame.qvm";
  static const std::string kNowhere;
  const auto say = [this](const std::string& line) {
    if (console_ != nullptr) console_->print(line);
  };
  // Read again when another pack's wins: a server's packs come in while the window is up.
  const ge::vfs::FileRef* const ref =
      art.files != nullptr ? ge::vfs::find(art.files->vfs, kCgame) : nullptr;
  const std::string& from = ref != nullptr ? art.files->vfs.sources[ref->source].path : kNowhere;
  if (from != hosted_from_) {
    hosted_from_ = from;
    hosted_.reset();
    if (!from.empty() &&
        ge::classic::content::mod_file(*art.files, kCgame, "baseq3", hosted_bytes_))
      hosted_ = std::make_unique<Q3Cgame>();
  }
  if (!hosted_ || view.stream == nullptr) return false;
  const net::Q3ServerStream& stream = *view.stream;
  // The server's next game: nothing is drawn until its first snapshot, then the module starts over
  // (one that stopped too).
  const bool behind = q3_cgame_left_behind(*hosted_, stream);
  if (hosted_->vm && !stream.newest.valid) return true;
  if (!hosted_->fault.empty() && !behind) return false;
  // A wide screen whose HUD keeps its shape (cg_widehud) tells the module a 4:3 screen as tall,
  // and its pictures are moved to the middle (q3_cgame_widen).
  const int told_w = art.keep_shape && width * 3 > height * 4 ? height * 4 / 3 : width;
  const bool again = !hosted_->vm || behind || view.stream != hosted_stream_ ||
                     view.server_time < hosted_time_ || told_w != hosted_width_ ||
                     height != hosted_height_;
  if (again) {
    Q3CgameHost host;
    host.core.cvars = console_ != nullptr ? &console_->cvars() : &hosted_cvars_;
    host.core.read = ge::classic::content::file_reader(*art.files);
    host.width = told_w, host.height = height;
    level_named(ge::gen3::packet_info_value(stream.game.strings[0], "mapname"));
    if (hosted_level_->tracer) {
      host.map = &hosted_level_->collide;
      host.inline_models = static_cast<int32_t>(hosted_level_->map.models.size());
    }
    host.bounds = [this](std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) {
      return q3_figure_bounds(hosted_figures_, art, model, lo, hi);
    };
    const ge::classic::content::SearchPath* files = art.files;
    host.has = [files](std::string_view name) {
      std::vector<uint8_t> scratch;
      return !ge::classic::content::peek_file(*files, name, scratch).empty();
    };
    std::string error;
    hosted_->fault.clear();
    if (!q3_cgame_load(*hosted_, hosted_bytes_, std::move(host), error)) {
      hosted_->fault = error;
      say("The mod's own HUD does not load: " + error);
      return false;
    }
    hosted_frame_.clear();
    if (!q3_cgame_start(*hosted_, stream, stream.newest.message, stream.command_sequence,
                        stream.game.client, hosted_frame_)) {
      say("The mod's own HUD stopped: " + hosted_->fault);
      return false;
    }
    if (hosted_stream_ == nullptr) say("The mod's own HUD is drawn.");
    hosted_stream_ = view.stream;
    hosted_width_ = told_w, hosted_height_ = height;
  }
  hosted_time_ = view.server_time;
  hosted_frame_.clear();
  if (!q3_cgame_frame(*hosted_, stream, view.server_time, view.server_time, true, hosted_frame_)) {
    say("The mod's own HUD stopped: " + hosted_->fault);
    return false;
  }
  art.seconds = 0.001 * view.server_time;  // its pictures move on the match's clock
  q3_cgame_widen(hosted_frame_, static_cast<float>(told_w), static_cast<float>(width));
  draw_q3_cgame_frame(dl, hosted_figures_, art, q3_cgame_module(*hosted_), hosted_frame_);
  // The sounds it started, heard in place of ours (q3_hosted_sounds.hpp).
  std::vector<Q3HostedSound> started;
  const Q3ScreenModule* named = q3_cgame_module(*hosted_);
  for (const Q3CgameSound& c : hosted_frame_.sounds) {
    Q3HostedSound h;
    if (named != nullptr) h.name = q3screen::name_of(*named, Q3CgameName::sound, c.sound);
    if (h.name.empty()) continue;
    h.entity = c.entity, h.channel = c.channel;
    h.local = c.local, h.placed = c.placed, h.origin = c.origin;
    started.push_back(std::move(h));
  }
  q3_hosted_sounds_give(view.stream, started);
  return true;
}

const server::Q3MapLevel& Q3GameScreen::level_named(const std::string& map) const {
  if (!hosted_level_ || hosted_level_->name != map) {
    hosted_level_ = std::make_unique<server::Q3MapLevel>();
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes =
        art.files != nullptr
            ? ge::classic::content::find_file(*art.files, "maps/" + map + ".bsp", store)
            : std::span<const uint8_t>{};
    std::string why;
    if (bytes.empty() || !server::q3_read_map_level(bytes, map, *hosted_level_, why))
      hosted_level_->name = map;  // none: its traces are clear
  }
  return *hosted_level_;
}

bool Q3GameScreen::demo_fov_y(const DemoState& ds, double own, bool recording, int width,
                              int height, double& out) const {
  (void)recording, (void)width, (void)height;
  const Q3DemoView* view = q3_demo_view(ds);
  if (view == nullptr || view->stream == nullptr) return false;
  constexpr int32_t kFixedLens = 16;  // the server's rule bit that fixes everyone's lens
  constexpr double kHeldLensDeg = 90, kDeg = 3.14159265358979323846 / 180;
  const std::string& info = view->stream->game.strings[size_t(net::kQ3CsServerInfo)];
  // The eye in a liquid: the lens breathes over whatever the rest makes it.
  const server::Q3MapLevel& level = level_named(ge::gen3::packet_info_value(info, "mapname"));
  const float eye[3] = {ds.eye.x, ds.eye.y, ds.eye.z};
  const bool wet = level.tracer && (level.tracer->contents(eye) & ge::classic::kQ3MaskWater) != 0;
  const double breath = wet ? ge::classic::q3_wet_lens(ds.time) * kDeg : 0;
  const bool fixed =
      (ge::gen3::packet_number(ge::gen3::packet_info_value(info, "dmflags")) & kFixedLens) != 0;
  if (fixed || ds.intermission) {
    out = ge::camera::fov_y_of(kHeldLensDeg * kDeg, 4.0 / 3.0) - breath;
    return true;
  }
  // The player's lens moved (the zoom key, or a new fov): eased there from the last one.
  if (lens_at_ < 0 || ds.time < lens_at_) {
    lens_from_ = lens_to_ = own, lens_at_ = ds.time;
  } else if (own != lens_to_) {
    lens_from_ = lens_to_, lens_to_ = own, lens_at_ = ds.time;
  }
  const double shown = ge::classic::q3_zoom_lens(lens_from_, lens_to_, ds.time - lens_at_);
  if (shown == own || own <= 0 || shown <= 0) {
    out -= breath;
    return breath != 0;
  }
  // `out` holds the window's height for `own` on this window: the eased lens is that height scaled
  // by the two lenses' widths.
  namespace lm = ge::core::libm;
  out =
      2 * lm::atan(lm::tan(out / 2) * lm::tan(shown * kDeg / 2) / lm::tan(own * kDeg / 2)) - breath;
  return true;
}

void q3_recording_line(const JoinedRecord* r, std::vector<hud::Q3HudOp>& ops) {
  if (r == nullptr || !r->path || (r->quiet && r->quiet())) return;
  const std::string path = r->path();
  if (path.empty()) return;
  const int64_t bytes = r->bytes ? r->bytes() : 0;
  hud::Q3HudOp op;
  op.kind = hud::Q3HudOp::Kind::text;
  op.text = "RECORDING " + std::filesystem::path(path).stem().string() + ": " +
            std::to_string(bytes / 1024) + "k";
  // Small letters, centred on the screen's top, a shadow under them, in white whatever its marks.
  op.w = op.h = 8;
  op.x = 320 - static_cast<float>(op.text.size()) * 4;
  op.y = 20;
  op.shadow = op.one_colour = true;
  ops.push_back(std::move(op));
}

std::vector<std::string>& q3_things_said() {
  static std::vector<std::string> said;
  return said;
}

bool Q3GameScreen::draw_recorded(ge::ui::DrawList& dl, const DemoState& ds,
                                 const ge::hud::NetHistory* lag, int unanswered, double t,
                                 int width, int height, std::string_view centre,
                                 const ge::hud::CrosshairSettings* crosshair) {
  // What the figures' debug switches said in the frame drawn last.
  for (const std::string& line : q3_things_said())
    if (console_ != nullptr) console_->print(line);
  q3_things_said().clear();
  const Q3DemoView* view = q3_demo_view(ds);
  over_up_ = says_watched_ = false;
  if (view == nullptr) return false;
  says_watched_ =
      (view->player.move_flags & ge::classic::kQ3MfFollow) != 0 ||
      view->player.persistant[ge::classic::kQ3PersTeam] == ge::classic::kQ3TeamSpectator;
  // The server asked for the level's picture (`clientLevelShot`, after its `levelshot`): taken
  // once, and only for the server this window runs, so one elsewhere cannot write over the menus'
  // pictures.
  if (view->level_shot && !level_shot_taken_ && console_ != nullptr && !ds.map.empty()) {
    const ge::console::Cvar* hosting = console_->cvars().find("sv_running");
    if (hosting != nullptr && hosting->number != 0)
      console_->execute("q3_levelshot_take " + ds.map);
  }
  level_shot_taken_ = view->level_shot;
  const int time = view->server_time;
  if (time < last_time_ || view->player.client != last_client_) {
    memory = hud::Q3HudMemory{};  // the recording started over, or another player is watched
    last_centre_.clear();
    fights_ = view->fights;
    board_up_at_ = 0, killed_at_ = view->killed_at;
    key_was_ = false;
    fragged_by_.clear();
    asked_at_ = 0;
    lag_feed.restart(lag, time, t);
    team_said_ = view->team_said;
    orbit_next_ = 0;
  }
  last_time_ = time;
  if (console_ != nullptr) q3_orbit_step(console_->cvars(), time, orbit_next_);
  last_client_ = view->player.client;
  hud::q3_hud_see(memory, view->player, time);
  // Who the crosshair is on: the scene's figures, with the frame's world between when it is read.
  if (on.crosshair > 0 && on.crosshair_names) {
    const server::BspMap* world = shared_2d_ != nullptr ? shared_2d_->world : nullptr;
    const Q3ClearLine clear = world == nullptr ? Q3ClearLine{} : [world](sh::Vec3f a, sh::Vec3f b) {
      const sh::Vec3f end = line_end(*world, a, b);
      return end.x == b.x && end.y == b.y && end.z == b.z;
    };
    hud::q3_hud_aim(memory, q3_under_crosshair(view->scene, ds.eye, ds.angles, clear), time);
  }
  if (centre != last_centre_) {
    last_centre_ = centre;
    if (!centre.empty()) hud::q3_hud_centre(memory, centre, time);
  }
  // The team's new lines into the team chat box (those that fell out of the view's few, lost).
  for (int32_t n = std::max(team_said_, view->team_said - kQ3TeamSaidKept); n < view->team_said;
       ++n)
    hud::q3_hud_team_chat(memory, view->team_lines[size_t(n % kQ3TeamSaidKept)], time,
                          on.team_chat_lines, on.team_chat_ms);
  team_said_ = view->team_said;
  // A match restarted with no warm-up: "FIGHT!" high up, in letters twice the largest.
  if (std::exchange(fights_, view->fights) < view->fights)
    hud::q3_hud_centre(memory, "FIGHT!", time, 120, 64);
  if (lag != nullptr) lag_feed.frame(*lag, time, view->held_back, t);
  if (view->stream != nullptr) q3_hosted_menus_match(view->stream->game);
  const int draw2d = shared_2d_ != nullptr ? shared_2d_->draw2d : 2;
  ops.clear();
  // Its own frame, with nothing asked for on it; or the level's picture about to be taken.
  if (draw2d == 0 || view->level_shot) return true;

  if (!materials_read_ && art.files != nullptr) {
    materials_ = ge::classic::content::open_materials(*art.files);
    art.materials = &materials_.book;
    materials_read_ = true;
  }
  // The figures are lit by the sun of the map being played.
  if (shared_2d_ != nullptr && shared_2d_->world != nullptr) {
    const std::vector<ge::bsp::Texture>& worn = shared_2d_->world->map.textures;
    if (sun_of_ != worn.data()) {
      sun_of_ = worn.data();
      figures.to_sun = hosted_figures_.to_sun = q3_figure_sun(materials_.book, worn);
    }
  }
  // Over whichever HUD is drawn, as the game's client draws them after its client game: the line
  // naming the recording being written, and the graph along the bottom (timegraph, debuggraph).
  const auto engine_lines = [&] {
    std::vector<hud::Q3HudOp> lines;
    if (lag != nullptr && shared_2d_ != nullptr)
      q3_recording_line(shared_2d_->joined_record, lines);
    if (!lines.empty()) draw_q3_hud(dl, art, lines, width, height, nullptr);
    draw_screen_graph(dl, graph, shared_2d_, t, width, height, std::max(1, height / 480));
  };
  art.keep_shape = on.wide;  // cg_widehud, read each frame
  art.aim_at = aim_at;
  if (draw_hosted(dl, *view, width, height)) return engine_lines(), true;
  q3_hosted_sounds_end(view->stream);  // our HUD: our sounds
  art.seconds = 0.001 * time;          // its pictures move on the match's clock
  draw_q3_view_border(dl, art, view_share, width, height);
  // The frame rate: the frames drawn over the last half second of the window's clock.
  ++fps_frames_;
  if (t < fps_from_ || t - fps_from_ >= 0.5) {
    if (t > fps_from_) fps_ = static_cast<int>(std::lround(fps_frames_ / (t - fps_from_)));
    fps_from_ = t, fps_frames_ = 0;
  }
  hud::Q3HudInput in;
  in.on = on;
  if (crosshair != nullptr) crosshair_as(*crosshair, in.on, art);
  in.on.fps = show_fps ? fps_ : 0;
  in.on.status = on.status && draw2d != 1;  // 1: all but the status bar
  hud::q3_hud_names(in);
  hud::q3_hud_fill(memory, view->player, hud::q3_hud_clock(clock_, time, t), in);
  q3_worn_names(view->scene.wear, memory.pickup_item, art, worn_names_, in);
  // The bar of the game whose things are worn in place of this one's, where its files are here.
  if (const server::Q3Wear* wear = view->scene.wear;
      q3_bar_over(wear) && art.worn_files != nullptr) {
    q3_over_step(over_kept_, *wear, view->player, memory, time, t);
    over_ = {wear->id, &over_kept_.status, &over_art_, true};
    over_up_ = in.on.status && !in.watching && !in.intermission;
    q3_over_clear(*wear, in);
  }
  q3_hud_match(ds, *view, in);
  if (lag != nullptr) q3_roster_of(ds, *view, hud::q3_roster());  // the in-game pages read it
  mates_.clear();
  for (const Q3TeamMate& m : view->mates)
    mates_.push_back({m.client, m.place, m.health, m.armour, m.weapon, m.powers});
  in.mates = mates_;
  in.places = view->places;

  // The board: up by the key, a death or the level's end; then it fades, and forgets the killer.
  hud::Q3BoardInput board;
  q3_board_of(ds, *view, board);
  board.key = key_down;
  board.forced = view->player.move_type == ge::classic::kQ3MoveDead || in.intermission;
  // A watcher who chose the scores sees the watcher's board in place of the view and the HUD.
  const bool watcher_board =
      in.watching && (view->player.move_flags & ge::classic::kQ3MfScoreboard) != 0;
  if (view->killed_at != killed_at_) {
    killed_at_ = view->killed_at;
    const auto who = static_cast<size_t>(view->killer);
    fragged_by_ = view->killer >= 0 && who < ds.names.size() ? ds.names[who] : std::string();
  }
  // A server joined sends its scores when asked: asked while the board is wanted, and again
  // every two seconds it stays so (a recording has them written in it).
  if (lag != nullptr && console_ != nullptr && (board.key || board.forced || watcher_board) &&
      (asked_at_ == 0 || time - asked_at_ >= kScoresEveryMs)) {
    console_->execute("cmd score");  // at once, whatever the console's buffer is waiting on
    asked_at_ = time;
    ++scores_asked;
  }
  // The fade runs from the key's letting go or the level's end; a death's board goes at once.
  if ((key_was_ && !key_down) || in.intermission) board_up_at_ = time;
  key_was_ = key_down;
  board.let_go = board_up_at_;
  board.fragged_by = fragged_by_;
  board.icons = in.on.icons, board.icons_3d = in.on.icons_3d;
  board.flag_model = in.flag_model, board.flag_icon = in.flag_icon;
  // 3: no scoreboard. A single-player arena's end shows the winners' stand and the menu's own
  // screen over it, not the board.
  const bool solo_end = in.intermission && in.game_type == ge::classic::kQ3GameSinglePlayer;
  // Nor while the game is paused under the menu (the session's `cl_paused`).
  const ge::console::Cvar* paused =
      console_ != nullptr ? console_->cvars().find("cl_paused") : nullptr;
  const bool show_board = draw2d != 3 && !solo_end && (paused == nullptr || paused->value != "1");
  std::vector<hud::Q3HudOp> board_ops;
  if (watcher_board) {
    ops.clear();
    hud::q3_watcher_board_layout(board, view->motd, time, ops);
    draw_q3_hud(dl, art, ops, width, height, &figures);
    engine_lines();
    return true;
  }
  const bool board_up = show_board && hud::q3_scoreboard_layout(board, board_ops);
  if (!board_up && !(board.key || board.forced)) {
    board_up_at_ = 0;
    fragged_by_.clear();
  }
  in.scores_up = board.key && show_board;
  if (board_up) in.centre = {};  // no centred message under the board
  hud::q3_hud_layout(in, ops);
  if (lag != nullptr && !in.intermission) {  // a game joined: the graph, and the notice when
                                             // nothing answers; the level's end draws neither
    ge::gen3::LagShown li;
    li.time = static_cast<int>(std::lround(t * 1000.0));
    li.graph = show_lag;
    // A column a pixel of the graph's square, at the field's width as drawn (q3_hud_draw.hpp).
    const int field_w = on.wide ? std::min(width, height * 4 / 3) : width;
    li.columns = std::max(1, 48 * field_w / 640);
    li.interrupted = unanswered >= ge::gen3::kLagUnanswered;
    hud::q3_lagometer_layout(lag_feed.memory, li, ops);
  }
  ops.insert(ops.end(), std::make_move_iterator(board_ops.begin()),
             std::make_move_iterator(board_ops.end()));
  draw_q3_hud(dl, art, ops, width, height, &figures);
  engine_lines();
  return true;
}

std::unique_ptr<GameScreen> make_q3_screen(const ScreenSetup& setup) {
  return std::make_unique<Q3GameScreen>(q3_client_module, setup);
}

}  // namespace shooters_edge::client
