// ge:summary Return to Castle Wolfenstein's own screen over a frame of its recordings and servers
// ge:keywords rtcw game-screen hud-window letterbox cutscene-lens play-files crosshair-settings
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "camera/pose.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/sound/directed_music.hpp"
#include "shooters_edge/client/world/map_line.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_pictures.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_program_files.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_pictures.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_connection.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;  // rtcw_module.cpp

namespace {

constexpr float kWide = 640, kHigh = 480;
constexpr float kToldY = 360, kToldCell = 8;        // what a player will come back as
constexpr const char* kBorder = "gfx/2d/backtile";  // the tile round a smaller view
constexpr float kCornerY = 380, kGraph = 52;  // the lower right, and another game's graph in it
constexpr float kBand = 36;  // a scene's black bands: 85 of 100 of the height is seen

// The other games' packs mounted by themselves: some of their pictures have the names of this
// game's. Null while none is open.
std::shared_ptr<const RemixFiles> guests_alone(const RemixFiles& remix) {
  auto out = std::make_shared<RemixFiles>();
  out->state = remix.state;
  out->played = remix.played;
  out->arms = remix.arms;
  std::string why;
  const auto& from = remix.files.vfs.sources;
  const size_t count = std::min(from.size(), remix.other_sources);
  for (size_t i = 0; i < count; ++i) {
    const ge::vfs::Source& src = from[i];
    if (src.kind == ge::vfs::SourceKind::directory)
      ge::vfs::add_directory(&out->files.vfs, src.path, src.game, &why);
    else
      ge::vfs::add_archive(&out->files.vfs, src.path, src.bytes, src.game, &why);
  }
  out->other_sources = out->files.vfs.sources.size();
  return out->other_sources > 0 ? out : nullptr;
}

std::shared_ptr<const SearchPath> guest_files(const std::shared_ptr<const RemixFiles>& guests) {
  return guests ? std::shared_ptr<const SearchPath>(guests, &guests->files) : nullptr;
}

}  // namespace

RtcwGameScreen::RtcwGameScreen(const ClientModule& m, const ScreenSetup& setup)
    : GameScreen(m),
      pages(art, setup.binds, setup.console),
      match_pages(art, setup.console),
      setup_(setup),
      files_(setup.files),
      shared_2d_(setup.shared_2d),
      binds_(setup.binds),
      console_(setup.console) {
  tell_language_files();
  if (setup.console == nullptr) return;
  using ge::console::Args, ge::console::Console;
  setup.console->add_command("notebook",
                             "notebook: Opens the notebook, in a campaign that has one.",
                             [this](Console&, const Args&) { pages.open_notebook(); });
  setup.console->add_command("credits", "credits: Ends the game with its credits.",
                             [this](Console&, const Args&) { pages.roll_credits(); });
}

// The texts of every language are the multiplayer program's: its packs are opened for them alone
// while the campaign's are the ones played.
void RtcwGameScreen::tell_language_files() const {
  if (files_ == nullptr) return hud::rtcw_language_files({});
  hud::rtcw_language_files([played = files_] {
    auto files = std::make_shared<SearchPath>();
    // No such packs: what is played has no other language.
    if (played->multiplayer || !open_rtcw_program(*played, true, *files)) *files = *played;
    return [files](const std::string& path, std::string& text) {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> bytes = find_file(*files, path, store);
      text.assign(bytes.begin(), bytes.end());
      return !bytes.empty();
    };
  });
}

void RtcwGameScreen::set_aside() {
  if (opened_) rtcw_play_files(nullptr);
  tell_language_files();
  opened_ = false;
  pages.close();
  match_pages.close();
  art = {};
  lent_marks_ = {};
  on = {};
  view_share = 100;
}

void RtcwGameScreen::pictures(const ClassicPictures& pics) {
  cache_ = pics.enhanced ? pics.cache : std::filesystem::path{};
  own_things_ = pics.own_things;
  lent_marks_ = pics.crosshair;
  opened_ = false;  // the files are another game's, or their pictures are
  other_ = {};
  other_for_.reset();
  tell_language_files();
}

void RtcwGameScreen::remix_reset(const RemixFiles& remix) {
  lent_.reset();  // it reads the old ones
  guests_ = remix.state.on ? guests_alone(remix) : nullptr;
  opened_ = false;
  lent_bar_ = {};
  lent_art_ = {};
  lent_pictures_ = {};
  lent_read_ = false;
  remix_ = remix.files.vfs.sources.empty() ? nullptr : &remix;
  read_over();
}

// Quake III Arena's screen draws its own bar whole; the older games' are drawn by whoever draws
// this one's (`worn_over`), off Quake's pictures here or Quake II's there.
void RtcwGameScreen::read_over() {
  worn_status_ = {};
  worn_art_ = {};
  over_ = {};
  over_items_.clear();
  if (!guests_ || guests_->arms == nullptr) return;
  over_items_ = guests_->arms->items;
  if (over_items_ == "q1") {
    worn_art_ = load_classic_pictures(guests_->files, false).hud;
    worn_art_.finish();
  }
  if (over_items_ != "q3") return;
  for (const ClientModule* m : client_modules()) {
    if (m->id != over_items_ || m->make_screen == nullptr) continue;
    ScreenSetup setup = setup_;
    setup.console = nullptr;
    lent_ = m->make_screen(setup);
    lent_->remix_reset(*guests_);
  }
}

bool RtcwGameScreen::tell_over(const RtcwDemoView& view, double t) {
  over_.status = nullptr;
  if (view.worn == nullptr || over_items_ != ge::classic::rtcw_worn_id(*view.worn)) return false;
  if (over_items_ == "q3" && !lent_) return false;
  if (!worn_status_.step({.worn = view.worn,
                          .release = view.release,
                          .player = &view.player,
                          .time_ms = view.time_ms,
                          .taken_item = view.taken_item,
                          .taken_since = view.hud.taken_since},
                         t))
    return false;
  return true;
}

void RtcwGameScreen::follow_program(bool of_match) {
  if (files_ == nullptr || other_for_ == of_match) return;
  other_for_ = of_match;
  const bool had = !other_.vfs.sources.empty();
  other_ = {};
  const bool has = files_->multiplayer != of_match && open_rtcw_program(*files_, of_match, other_);
  if (!has) other_ = {};
  if (has || had) opened_ = false;
}

bool rtcw_sound_there(const SearchPath& files, const SearchPath* worn, std::string_view name) {
  std::vector<uint8_t> store;
  return !ge::classic::content::find_sound(files, name, store).empty() ||
         (worn != nullptr && !ge::classic::content::find_sound(*worn, name, store).empty());
}

void RtcwGameScreen::open_files() {
  if (opened_ || files_ == nullptr) return;
  opened_ = true;
  const SearchPath& shown = other_.vfs.sources.empty() ? *files_ : other_;
  std::filesystem::path cache = cache_;
  if (&shown == &other_ && !cache.empty())
    cache = other_.multiplayer ? ge::classic::program_dir(cache, true) : cache.parent_path();
  open_rtcw_hud_art(art, shown, std::move(cache));
  if (own_things_) art.open = rtcw_own_pictures(std::move(art.open));
  if (guests_) art.open = rtcw_worn_pictures(guest_files(guests_), std::move(art.open));
  auto files = std::make_shared<RtcwPlayFiles>();
  files->open = [from = shown](const std::string& name, std::string& out) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(from, name, store);
    out.assign(bytes.begin(), bytes.end());
    return !bytes.empty();
  };
  files->has = [from = shown, worn = guest_files(guests_)](const std::string& name) {
    return rtcw_sound_there(from, worn.get(), name);
  };
  files->tags = std::make_shared<RtcwTagModels>(files->open);
  files->words = art.words;
  std::string why;  // a script the packs lack is silent
  read_rtcw_sound_book(files->open, &files->sounds, &why);
  read_rtcw_voices(files->open, &files->voices, &why);
  pages.read(files->open);
  match_pages.read(files->open);
  rtcw_play_files(std::move(files));
}

// The player's own picture (`crosshair_image`), its longer side as long as a mark of the game's;
// nullptr: none is named, or its file does not read.
const hud::RtcwLentMark* RtcwGameScreen::players_mark(const ge::hud::CrosshairSettings& set,
                                                      RtcwHudArt& into) {
  const ge::ui::Image none;
  bool shown = false;
  const ge::ui::Image* const drawn = ge::hud::crosshair_picture(set, none, 1, {}, &shown).image;
  const std::string name = drawn == &set.picture && !set.picture.empty()
                               ? "players-crosshair/" + std::to_string(set.picture.revision)
                               : "";  // no file: put in here
  if (name != own_mark_.name) {
    into.pictures.erase(own_mark_.name);
    own_mark_ = {.name = name};
    if (!name.empty()) {
      const float side = hud::RtcwHudSwitches{}.crosshair_size /
                         float(std::max(set.picture.width, set.picture.height));
      own_mark_.w = float(set.picture.width) * side;
      own_mark_.h = float(set.picture.height) * side;
    }
  }
  if (name.empty()) return nullptr;
  if (!into.pictures.contains(name)) into.pictures[name].image = set.picture;
  return &own_mark_;
}

const hud::RtcwLentMark* RtcwGameScreen::lent_mark(RtcwHudArt& into, int32_t n) {
  if (lent_marks_.empty() || n == 0) return nullptr;
  // This game's default number shows the other's default mark, its first (classic_pictures.hpp).
  const ge::ui::Image& mark = lent_marks_.mark(n - hud::RtcwHudSwitches{}.crosshair + 1);
  mark_.name = "lent-crosshair/" + std::to_string(n);  // no file: put in here
  mark_.w = float(mark.width) / lent_marks_.density;
  mark_.h = float(mark.height) / lent_marks_.density;
  if (!into.pictures.contains(mark_.name)) into.pictures[mark_.name].image = mark;
  return &mark_;
}

void RtcwGameScreen::aim(const ge::hud::CrosshairSettings* shown, RtcwHudArt& into,
                         hud::RtcwHudInput& in) {
  const hud::RtcwLentMark* own = nullptr;
  if (shown == nullptr) {
    in.on.crosshair = 0;
  } else {
    own = players_mark(*shown, into);
    in.on.crosshair_size = std::clamp(on.crosshair_size * float(shown->size), 1.0f, kHigh);
    in.on.crosshair_alpha = float(shown->alpha);
    // Another game's mark, a picture of the player's or a shared style is drawn whole where this
    // one's own is half seen through.
    if (own != nullptr || !lent_marks_.empty())
      in.on.crosshair_alpha =
          std::min(in.on.crosshair_alpha / hud::RtcwHudSwitches{}.crosshair_alpha, 1.0f);
    in.on.crosshair_styled = ge::hud::draws_crosshair_style(*shown);
    if (in.on.crosshair_styled) {
      into.crosshair_style.style = shown->style;
      into.crosshair_style.size = shown->size;
      into.crosshair_style.gap = shown->gap;
      into.crosshair_style.thickness = shown->thickness;
      into.crosshair_style.outline = shown->outline;
      into.crosshair_style.alpha =
          std::min(shown->alpha / double(hud::RtcwHudSwitches{}.crosshair_alpha), 1.0);
      into.crosshair_style.colour = shown->colour;
    }
    in.on.crosshair_x = on.crosshair_x + float(shown->offset[0]);
    in.on.crosshair_y = on.crosshair_y + float(shown->offset[1]);
  }
  in.mark = own != nullptr && in.on.crosshair != 0 ? own : lent_mark(into, in.on.crosshair);
}

void RtcwGameScreen::open_lent(const RemixFiles& remix) {
  if (std::exchange(lent_read_, true)) return;
  open_rtcw_hud_art(lent_art_, remix.files, cache_);
}

void RtcwGameScreen::draw_lent(ge::ui::DrawList& dl, const LentShown& shown, int width,
                               int height) {
  const int draw_2d = shared_2d_ != nullptr ? shared_2d_->draw2d : 2;
  lent_bar_.step(*shown.status, shown.held, shown.centre, shown.t);
  hud::RtcwHudInput in;
  in.player = &lent_bar_.player;
  in.memory = &lent_bar_.memory;
  in.worn = &lent_bar_.worn;
  in.tires = false;
  in.words = &lent_art_.words;
  in.time = lent_bar_.time;
  in.on = on;
  in.on.draw_2d = on.draw_2d && draw_2d != 0;
  in.on.status = on.status && draw_2d != 1;
  aim(shown.crosshair, lent_art_, in);
  ops.clear();
  hud::rtcw_hud_ops(lent_art_.file, in, ops);
  for (hud::RtcwHudOp& op : ops)
    if (op.side == hud::RtcwHudOp::Side::right && op.at.y > kCornerY) op.at.x -= shown.corner;
  if (shown.extras && hud::rtcw_hud_items_up(in))
    rtcw_lent_extras(*shown.status, lent_pictures_, shown.frags, lent_art_, ops);
  draw_rtcw_hud(dl, lent_art_, ops, width, height);
}

bool RtcwGameScreen::draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* /*rules*/,
                                 const SearchPath& files, const RemixFiles& remix,
                                 const hud::Status& st, bool others,
                                 const ge::hud::CrosshairSettings* crosshair,
                                 std::string_view centre, double t, int width, int height) {
  // Quake's rules wear them in their own slots, Quake II's by number (`Status::lent`).
  const bool slots = remix.worn != nullptr && remix.worn->items == module->id;
  const bool numbered = remix.arms != nullptr && remix.arms->items == module->id && st.lent.set;
  if ((!slots && !numbered) || remix.files.vfs.sources.empty()) return false;
  if (!lent_read_) lent_pictures_ = rtcw_beside_pictures(files);
  open_lent(remix);
  LentShown shown{.status = &st, .crosshair = crosshair, .centre = centre, .t = t, .frags = others};
  if (slots) shown.held = remix.worn->held;
  draw_lent(dl, shown, width, height);
  return true;
}

// That screen draws its own crosshair, words, powers and scores, and its connection's graph in the
// lower right.
bool RtcwGameScreen::draw_over(ge::ui::DrawList& dl, const WornOver& over, int width, int height) {
  if (over.items != module->id || over.status == nullptr || remix_ == nullptr) return false;
  open_lent(*remix_);
  draw_lent(dl, {.status = over.status, .t = over.status->t, .extras = false, .corner = kGraph},
            width, height);
  return true;
}

bool RtcwGameScreen::draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map,
                                  int width, int height) {
  if (game != module->id) return false;
  // The level's first words are read with the packs' texts and sounds at hand.
  open_files();
  if (map.empty()) return false;
  map.remove_prefix(map.find_last_of('/') + 1);  // no folder: from the start
  return pages.draw_loading(dl, map, width, height) ||
         match_pages.draw_loading(dl, std::string(map.substr(0, map.find('.'))), width, height);
}

bool RtcwGameScreen::draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double /*t*/,
                                  int width, int height) {
  if (shown.game != module->id) return false;
  open_files();
  return match_pages.draw_joining(dl, shown, width, height);
}

bool RtcwGameScreen::demo_fov_y(const DemoState& ds, double /*own*/, bool /*recording*/,
                                int /*width*/, int /*height*/, double& out) const {
  const RtcwDemoView* view = rtcw_demo_view(ds);
  if (view == nullptr) return false;
  constexpr double kLevelOver = 90, kRadians = std::numbers::pi / 180;
  const bool scene = view->camera && view->fov > 0;
  const bool lens = !scene && !ds.intermission && view->lens > 0;
  if (!scene && !lens && !ds.intermission) return false;
  const double across = scene ? double(view->fov) : lens ? double(view->lens) : kLevelOver;
  out = ge::camera::fov_y_of(across * kRadians, kWide / kHigh);
  return true;
}

bool RtcwGameScreen::direct_music(const MusicHear& hear, MusicAsk& ask) {
  const RtcwDemoView* view = hear.shown != nullptr ? rtcw_demo_view(*hear.shown) : nullptr;
  if (view == nullptr) return false;
  const RtcwMusicNow now =
      rtcw_music_follow(music_, view->music, hear.shown->levels, view->time_ms, hear.ended);
  ask = {.file = std::string(now.file),
         .loop = now.again,
         .starts = now.starts,
         .music = now.volume,
         .sounds = now.all};
  return true;
}

int32_t RtcwGameScreen::clock(const RtcwDemoView& view, double t) {
  constexpr double kMost = 100;  // ms: a stream that stopped holds the clock
  if (view.time_ms != told_ms_) told_ms_ = view.time_ms, told_at_ = t;
  return view.time_ms + int32_t(std::clamp((t - told_at_) * 1000, 0.0, kMost));
}

int32_t RtcwGameScreen::frames_a_second(double t) {
  // Over the last few frames, so that it can be read.
  double& oldest = drawn_at_[frames_++ % drawn_at_.size()];
  const double took = t - std::exchange(oldest, t);
  return took > 0 && frames_ > drawn_at_.size() ? int32_t(double(drawn_at_.size()) / took) : 0;
}

namespace {

// On an upright video's small screen (demo_upright.hpp): the bars as large as a phone shows them
// well, and the top's things under the seven lines the video may write in its corner.
constexpr RtcwHudRoom kUprightRoom{.grow = 1.9f, .top = 100};

constexpr size_t kClockText = 13;  // when the level's clock started, in either release

// What the menu's strip offers: a joined match's sides and votes, or the campaign's saves.
void tell_menu(const RtcwDemoView& view, bool joined) {
  menu::RtcwMenuNow& now = menu::rtcw_menu_now();
  now.match = joined && view.release == ge::classic::RtcwRelease::kMulti;
  now.players.clear();
  now.votable = hud::kRtcwVoteAll;
  if (!now.match || !view.match.texts) return;
  now.votable = view.match.texts->votable;
  const std::vector<hud::RtcwMatchPlayerText>& players = view.match.texts->players;
  for (size_t n = 0; n < players.size(); ++n)
    if (players[n].side != 0 && int32_t(n) != view.match.own)
      now.players.push_back({int32_t(n), players[n].name});
}

}  // namespace

void RtcwGameScreen::draw_connection(const RtcwDemoView& view, const ge::hud::NetHistory& net,
                                     int unanswered, double t, int width, int height) {
  if (view.time_ms < line_ms_ || view.player.client != line_client_)
    line_.restart(&net, view.time_ms, t);
  line_ms_ = view.time_ms;
  line_client_ = view.player.client;
  line_.frame(net, view.time_ms, view.held_back, t);
  const ge::console::Cvar* here =
      console_ != nullptr ? console_->cvars().find("sv_running") : nullptr;
  const int field = std::min(width, height * int(kWide) / int(kHigh));
  hud::rtcw_hud_connection(line_.memory,
                           {.time = int(std::fmod(t, 1e6) * 1000),
                            .graph = on.connection && (here == nullptr || here->number == 0),
                            .columns = std::max(1, int(ge::gen3::kLagSquare) * field / int(kWide)),
                            .interrupted = unanswered >= ge::gen3::kLagUnanswered},
                           ops);
}

bool RtcwGameScreen::draw_recorded(ge::ui::DrawList& dl, const DemoState& ds,
                                   const ge::hud::NetHistory* lag, int unanswered, double t,
                                   int width, int height, std::string_view /*centre*/,
                                   const ge::hud::CrosshairSettings* crosshair) {
  over_.status = nullptr;
  says_watched_ = false;
  const RtcwDemoView* view = rtcw_demo_view(ds);
  if (view == nullptr) return false;
  follow_program(view->release == ge::classic::RtcwRelease::kMulti);
  open_files();
  tell_menu(*view, lag != nullptr);
  level_over_ = ds.intermission;
  if (const ViewRect seen = view_rect(width, height, view_size());
      view_box(width, height).w <= 0 && seen.w < width) {
    constexpr float kTile = 64;
    const ge::gen3::NamedPicture* tile = ge::gen3::named_picture(art, kBorder);
    draw_view_border(dl, tile != nullptr ? &tile->image : nullptr, kTile, kTile, seen, width,
                     height);
  }
  if (lag != nullptr && view->release == ge::classic::RtcwRelease::kMulti) {
    match_pages.pops_up = on.side_page;
    match_pages.say_by_number = on.say_by_number;
    match_pages.follow(*view, view->time_ms);
  } else if (lag != nullptr) {
    pages.follow(*view, ds.map, ds.levels);
  } else if (view->waits) {
    rtcw_play_starts();
  }
  // The note goes once the notebook was read.
  hud::RtcwHudMemory memory = view->hud;
  if (lag != nullptr) memory.note = pages.pages.notebook.news;
  ops.clear();
  const int draw_2d = shared_2d_ != nullptr ? shared_2d_->draw2d : 2;
  hud::RtcwHudInput in;
  in.player = &view->player;
  in.memory = &memory;
  in.words = &art.words;
  in.time = clock(*view, t);
  in.camera = view->camera;
  in.corner = {.told_ms = view->time_ms, .message = view->message, .command = view->command};
  in.corner.frames = frames_a_second(t);
  if (view->texts && view->texts->size() > kClockText)
    in.corner.begun = std::atoi((*view->texts)[kClockText].c_str());
  in.on = on;
  in.on.draw_2d = on.draw_2d && draw_2d != 0;
  in.on.status = on.status && draw_2d != 1;
  // The page of sides leaves the game a smaller picture, which has no mark.
  aim(match_pages.pages.sides_up() ? nullptr : crosshair, art, in);
  const bool plays = view->release == ge::classic::RtcwRelease::kMulti && view->match.texts;
  constexpr size_t kSideKept = 3;
  says_watched_ = plays && in.on.draw_2d &&
                  ((view->player.move_flags & ge::classic::kRtcwFlagFollow) != 0 ||
                   view->player.persistant[kSideKept] == hud::kRtcwWatchers);
  // An upright video: its own lines for whose eyes these are are of no game.
  const bool upright = aim_at.has_value();
  in.on.named = upright && plays && in.on.draw_2d;
  if (upright) in.on.side_list = 0;  // its room is the news's
  says_watched_ = says_watched_ || in.on.named;
  if (plays) {
    const server::BspMap* world = shared_2d_ != nullptr ? shared_2d_->world : nullptr;
    const RtcwClearLine clear = [world](ge::shooter::Vec3f a, ge::shooter::Vec3f b) {
      if (world == nullptr) return true;
      const ge::shooter::Vec3f end = line_end(*world, a, b);
      return end.x == b.x && end.y == b.y && end.z == b.z;
    };
    match.now.side_menu = match_pages.pages.sides_up();
    match.now.muted = ds.muted | muted;
    if (match.see(*view, ds, clear, in.time, lag != nullptr, binds_) && console_ != nullptr)
      console_->execute("cmd score");
    rtcw_own_hands().match_setup = match_pages.pages.pick.setup();
    in.match = &match.now;
    if (!match_pages.told.empty() && match_pages.told_at >= memory.centre_since) {
      memory.centre = match_pages.told;
      memory.centre_since = match_pages.told_at;
      memory.centre_y = kToldY;
      memory.centre_cell = kToldCell;
    }
    memory.chosen = rtcw_play_weapon(view->release, memory.chosen);
  }
  hud::RtcwHudWorn worn;
  if (rtcw_worn_told(*view, art.open != nullptr && guests_ != nullptr, &worn)) in.worn = &worn;
  // Not over a scene's camera or a briefing, nor over one who only watches.
  in.over = tell_over(*view, t) && in.on.status && in.on.draw_2d && !view->camera && !view->waits &&
            view->player.move_type != ge::classic::kRtcwMoveSpectator && !ds.intermission;
  in.over_corners = over_items_ == "q1";
  if (in.over && over_items_ != "q1") memory.taken.clear();  // its own bar names it
  if (view->camera)
    for (const float y : {0.0f, kHigh - kBand}) {
      hud::RtcwHudOp& band = ops.emplace_back();
      band.kind = hud::RtcwHudOp::Kind::fill;
      band.at = {0, y, kWide, kBand};
      band.tint = {0, 0, 0, 1};
    }
  hud::rtcw_hud_ops(plays ? art.match_file : art.file, in, ops);
  if (lag != nullptr && plays && !ds.intermission && in.on.draw_2d)
    draw_connection(*view, *lag, unanswered, t, width, height);
  draw_rtcw_hud(dl, art, ops, width, height, upright ? kUprightRoom : RtcwHudRoom{});
  if (in.over && lent_) {
    lent_->draw_listen(dl, nullptr, guests_->files, *guests_, worn_status_.status,
                       worn_status_.status.multiplayer, nullptr, "", t, width, height);
  } else if (in.over) {
    over_ = {.items = over_items_,
             .status = &worn_status_.status,
             .art = &worn_art_,
             .match = worn_status_.status.multiplayer};
  }
  draw_screen_graph(dl, graph_, shared_2d_, t, width, height, std::max(1, height / 480));
  return true;
}

std::unique_ptr<GameScreen> make_rtcw_screen(const ScreenSetup& setup) {
  return std::make_unique<RtcwGameScreen>(rtcw_client_module, setup);
}

}  // namespace shooters_edge::client
