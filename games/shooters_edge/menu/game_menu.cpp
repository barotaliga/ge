// The main menu over the game: opening and closing, the presses, the two looks, and the loaded
// game's enhancing in the background (`enhance`, game_menu.hpp).
//
// ge:summary The main menu over the game: open, close, the pages it hands to, the looks, background
// ge:summary enhancing
// ge:keywords menu game-menu escape togglemenu cr_menu draw update enhance job pointer
// ge:keywords pushmenu popmenu forcemenuoff
// ge:keywords enhance_game take_enhanced fs_enhance_auto screenshots gallery
// ge:skill ui console enhance
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/menu/recorded_board.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if SE_CLASSIC_ENHANCE
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/enhance/source.hpp"
#endif
#include "console/binds.hpp"
#include "console/cvar.hpp"
#include "core/output.hpp"
#include "core/prng.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
#if SE_CLASSIC_ENHANCE
namespace ce = ge::enhance;
#endif

ui::MenuStyle modern_style() {
  ui::MenuStyle s;
  s.logo = "SHOOTER'S EDGE";
  s.help = "ENTER SELECT   ESC BACK";
  s.footer = "DIMMED: NOT IN THE GAME YET";
  s.accent = ui::hex(0xb5542a);
  s.accent_hi = ui::hex(0xd8703c);
  s.slab = ui::hex(0x15100c, 0.62f);
  return s;
}

}  // namespace

GameMenu::GameMenu() : main_(build_menu()), style_(modern_style()) {}

GameMenu::~GameMenu() = default;

const MenuTable& GameMenu::set_table(const MenuTable& table, const ge::vfs::SearchPath* files) {
  table_ = &table;
  art_.pages = own_classic_pages();
  script_.reset();
  // The browser's `file:///` lists read from the game's files.
  const auto read = [files](std::string_view name) -> std::optional<std::string> {
    const ge::vfs::FileRef* f = files != nullptr ? ge::vfs::find(*files, name) : nullptr;
    std::vector<uint8_t> bytes;
    std::string why;
    if (f == nullptr || !ge::vfs::read(*files, *f, &bytes, &why)) return std::nullopt;
    return std::string(bytes.begin(), bytes.end());
  };
  servers_.game.read = read;
  const ge::vfs::FileRef* file = files != nullptr && use_script_ && !table.script.empty()
                                     ? ge::vfs::find(*files, table.script)
                                     : nullptr;
  if (file != nullptr) {
    const auto lookup = [this](std::string_view name, std::string& value) {
      if (con_ == nullptr) return false;
      const std::string asked = "${" + std::string(name) + "}";
      value = con_->expand_text(asked);
      return value != asked;
    };
    if (std::optional<std::string> text = read(table.script)) {
      script_ = std::make_unique<ScriptMenu>();
      script_->read(table.script, *text, table, read, lookup);
      table_ = &script_->table();
      if (con_ != nullptr)
        for (const std::string& w : script_->warnings()) con_->print(w);
    }
  }
  own_table_ = table_;
  pick_table(true);
  save_pictures_.clear();
  own_files_ = files;
  upgrade_ = {};  // the last game's
  load_own_art();
  // A mod's own menus, when the game has the hook and the mod carries them.
  own_screen_.reset();
  hosted_.reset();
  theirs_ = false;
  if (const HostedMenus* hook = game_table(*table_).hosted;
      hook != nullptr && game_files_ != nullptr && con_ != nullptr)
    hosted_ = hook->start({.files = game_files_, .console = con_});
  return *table_;
}

modern::ModernMenu::Known GameMenu::known() const {
  if (con_ == nullptr) return nullptr;
  return [con = con_, classic = quality_auto_.on](std::string_view name) {
    // RENDERER picks which of the original pictures the classic quality shows, and nothing above.
    if (name == "vid_ref" && !classic) {
      const ge::console::Cvar* c = con->cvars().find("vid_classic");
      if (c != nullptr && c->value == "0") return false;
    }
    return con->cvars().find(name) != nullptr || con->cvars().synonym(name) != nullptr ||
           con->has_command(std::string(name));
  };
}

void GameMenu::build_main() {
  main_ = build_menu(*table_, select_game_, packs_);
  screen_page_.build(main_, modern_built_);
  mic_page_.build(main_, modern_built_);
}

void GameMenu::set_microphone(ui::MicDesk* desk) {
  mic_page_.set_desk(desk);
  build_main();
}

void GameMenu::set_screen(ui::ScreenDesk* desk) {
  screen_page_.set_desk(desk);
  build_main();
}

bool GameMenu::pick_table(bool anew) {
  const bool wanted = modern_on_ && script_ == nullptr && game_table(*own_table_).modern != nullptr;
  if (!anew && wanted == modern_built_ && (!wanted || !modern_.stale(known()))) return false;
  const std::vector<std::string> up = main_.stack();
  const std::string focus = main_.focused() != nullptr ? main_.focused()->id : std::string();
  const MenuTable* built = wanted ? modern_.build(*own_table_, known()) : nullptr;
  if (!wanted) modern_.clear();
  table_ = built != nullptr ? built : own_table_;
  modern_built_ = wanted;
  art_.modern = built != nullptr;
  build_main();
  options_.apply(main_);
  if (anew) return true;
  for (size_t i = 1; i < up.size() && main_.page(up[i]) != nullptr; i++) main_.open(up[i]);
  main_.focus(focus);
  return true;
}

// The game's own look, its pictures read from the files its pages came from.
void GameMenu::load_own_art() {
  own_art_.reset();
  const OwnLook* own = table_ != nullptr ? game_table(*table_).look : nullptr;
  if (own == nullptr || own->load == nullptr || own_files_ == nullptr) return;
  own_art_ = load_look(
      *own,
      [files = own_files_, game = game_files_](std::string_view path, std::vector<uint8_t>& store) {
        // The player's own pictures come before the packs'.
        if (game != nullptr && &game->vfs == files)
          return ge::classic::content::find_art(*game, path, store);
        const ge::vfs::FileRef* f = ge::vfs::find(*files, path);
        if (f == nullptr || !ge::vfs::read(*files, *f, &store, nullptr)) store.clear();
        return std::span<const uint8_t>(store);
      },
      upgrade_);
}

void GameMenu::set_upgrade(PictureUpgrade upgrade) {
  if (!upgrade && !upgrade_) return;
  upgrade_ = std::move(upgrade);
  load_own_art();
}

void GameMenu::set_select_game(bool on) {
  select_game_ = on;
  build_main();
}

const ClassicPages* GameMenu::own_classic_pages() const {
  const OwnLook* look = table_ != nullptr ? game_table(*table_).look : nullptr;
  return look != nullptr ? look->classic : nullptr;
}

void GameMenu::set_art(ClassicArt art) {
  // The player's sizes outlive the pictures.
  const bool modern = art_.modern;
  const ui::MenuSize size = art_.size;
  const float scale = art_.scale, lobby = art_.lobby_scale, scores = art_.scores_scale;
  art_ = std::move(art);
  art_.scale = scale;
  art_.size = size;
  art_.lobby_scale = lobby;
  art_.scores_scale = scores;
  art_.modern = modern;
  art_.pages = own_classic_pages();
}

void GameMenu::load_refused(std::string why) { games_.set_note(std::move(why)); }

void GameMenu::set_game(std::string basedir) {
  game_ = std::move(basedir);
  games_.set_note({});  // the first run's, a refused folder's: a game is open now
}

bool GameMenu::classic() const { return art_.menu_ready() && !ours(); }

bool GameMenu::ours() const {
  const ge::console::Cvar* menus = con_ != nullptr ? con_->cvars().find("cr_menu") : nullptr;
  return menus != nullptr && menus->value == ge::classic::kOwnThings;
}

bool GameMenu::roll_page() const {
  const OwnLook* look = game_table(*table_).look;
  return art_.menu_ready() && look != nullptr && look->classic != nullptr &&
         !look->classic->roll_page.empty() && main_.top().id == look->classic->roll_page;
}

const OwnLook* GameMenu::look_up() const {
  if (worn_) return worn_.look;
  return art_.worn ? nullptr : game_table(*table_).look;
}

const void* GameMenu::look_art() const {
  if (worn_) return worn_.art.get();
  return art_.worn ? nullptr : own_art_.get();
}

ui::Menu worn_page(const ui::Menu& menu) {
  ui::Menu out;
  const ui::Page& up = menu.top();
  if (menu.at_root()) {
    out.add_page(up.id) = up;
    return out;
  }
  out.add_page("main");
  ui::Page& page = out.add_page(std::string(kWornPage), up.title);
  page.items = up.items;
  // A question broken into the lines of the played game's box fits no other look: asked in one.
  for (ui::Item& it : page.items)
    if (it.kind == ui::ItemKind::label && it.text.find('\n') != std::string::npos) {
      if (up.id == "quit") it.text = kQuitQuestion;
      std::ranges::replace(it.text, '\n', ' ');
    }
  out.open(kWornPage);
  page.focus = up.focus;
  return out;
}

const ClassicArt* GameMenu::list_art() const {
  if (own())
    if (const OwnLook* look = look_up(); look->lists != nullptr) return look->lists(look_art());
  return classic() && !worn_ ? &art_ : nullptr;
}

void GameMenu::own_backdrop(ge::ui::DrawList& list, int width, int height) const {
  if (!own() || in_level_) return;
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, ge::ui::hex(0x000000));
}

void GameMenu::show(Host& host, std::string_view page) {
  question_page_.leave();  // another page asked for: the question goes unanswered
  pick_table();
  host.table = table_;
  host.quality_auto = quality_auto_.on;
  // A mod's own menus: the first page, the one over a level and the quit box are theirs. Any other
  // was asked for by its name (`menu_servers`, a key bound to a page) and is ours.
  theirs_ = hosted_ != nullptr && !ours() &&
            (page == "main" || page == "quit" || page == first_page(host));
  if (theirs_) {
    if (con_ != nullptr) server_page_.leave(*con_);
    game_table(*table_).hosted->open(hosted_.get(), host.in_level);
    in_gallery_ = in_servers_ = in_demos_ = in_games_ = false;
    open_ = true;
    return;
  }
  in_gallery_ = false;
  in_servers_ = false;
  in_demos_ = false;
  in_games_ = false;
  waiting_.clear();
  // A mission pack taken in or let go since the pages were built: its root row shown or not.
  const bool pack_rows =
      std::any_of(table_->entries.begin(), table_->entries.end(),
                  [](const Entry& e) { return !pack_row_folder(e.page, e.id).empty(); });
  if (std::vector<std::string> packs =
          pack_rows ? installed_packs(nullptr, nullptr) : std::vector<std::string>();
      packs != packs_) {
    packs_ = std::move(packs);
    build_main();
  }
  main_.reset();
  quit_up_ = false;  // a quit box opened here picks a joke anew
  const bool gallery = page == "screenshots";
  if (gallery) page = modern_built_ ? "play" : "options";
  const bool servers = page == "servers";
  if (servers) page = "multi";
  const bool demos = page == "demos";
  if (demos) page = "main";
  const bool games = page == "games";
  if (games) page = "main";
  if (ServerPage::owns(page) && host.console != nullptr) {
    // SERVER SETTINGS opened directly (a bind, the console): its pages filled and the sheet asked
    // for first, as when the player opens it from OPTIONS; a subpage over its first page.
    fill_server(host);
    main_.open(kServerPage);
    server_page_.event({ui::EventKind::opened, std::string(kServerPage), ""}, main_, *host.console);
  }
  if (StreamPage::owns(page) && host.console != nullptr) {  // `menu_stream`, over OPTIONS
    refresh_main(host);
    main_.open(modern_built_ ? "play" : "options");
  }
  if (page == "controls" && modern_built_ && main_.at_root()) main_.open("mouse");
  if (page != "main" && main_.top().id != page) main_.open(page);
  read_typed(main_, main_.top().id, host);
  refresh_main(host);
  main_.top().focus = -1;
  main_.move_focus(0);
  if (StreamPage::owns(page) && host.console != nullptr)
    stream_page_.event({ui::EventKind::opened, std::string(kStreamPage), ""}, main_, *host.console);
  help_page_ = 0;
  open_ = true;
  dress_quit(host);
  cue(ui::MenuCue::enter);
  if (gallery) {
    main_.top().focus = -1;
    main_.focus("screenshots");
    show_gallery();
  }
  if (servers) {
    main_.top().focus = -1;
    main_.focus("join");
    show_servers();
  }
  if (demos) {
    main_.top().focus = -1;
    main_.focus("demos");
    show_demos();
  }
  if (games) {
    main_.top().focus = -1;
    main_.focus("games");
    show_games();
  }
}

void GameMenu::fill_server(const Host& host) {
  sheet_seen_ = host.sheet != nullptr ? host.sheet->revision : 0;
  const ge::console::Cvar* pw =
      host.console != nullptr ? host.console->cvars().find("rcon_password") : nullptr;
  server_page_.owner(pw != nullptr && !pw->value.empty());
  server_maps_seen_ = host.server_maps != nullptr ? host.server_maps->size() : 0;
  server_page_.fill(main_, host.sheet, server_page_maps(host.maps, host.server_maps),
                    game_table(*table_).lower_words, classic());
}

void GameMenu::open_own_screen() {
  const OwnScreen* hook = game_table(*table_).own_screen;
  if (hook == nullptr) {
    if (con_ != nullptr) con_->print("This game has no screen of its own to show.");
    return;
  }
  own_screen_ =
      hook->open({.files = game_files_, .console = con_, .words = own_words_, .upgrade = upgrade_});
  if (own_screen_) open_ = true;
}

void GameMenu::hide() {
  own_screen_.reset();
  if (con_ != nullptr) server_page_.leave(*con_);
  stream_page_.leave();
  question_page_.leave();
  if (open_) mic_page_.leave(main_);
  if (open_) cue(ui::MenuCue::back);
  open_ = false;
  quit_up_ = false;
  waiting_.clear();
  in_gallery_ = false;
  in_servers_ = false;
  in_demos_ = false;
  in_games_ = false;
}

std::vector<std::string> GameMenu::installed_packs(std::string* id, std::string* install) const {
  std::vector<std::string> out;
  const std::vector<GameRow> rows = games_.list();
  const GameRow* game = nullptr;  // the loaded game's own row, or its pack's
  for (const GameRow& r : rows)
    if (r.playing) game = &r;
  if (game == nullptr) return out;
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(game->id);
  for (const GameRow& r : rows)
    if (r.id == game->id && r.install == game->install && !r.pack.empty() && p != nullptr &&
        ge::classic::content::find_pack(*p, r.pack) != nullptr)
      out.push_back(r.pack);
  if (id != nullptr) *id = game->id;
  if (install != nullptr) *install = game->install;
  return out;
}

void GameMenu::start_pack(std::string_view folder) {
  std::string id, install;
  const std::vector<std::string> packs = installed_packs(&id, &install);
  if (std::find(packs.begin(), packs.end(), folder) == packs.end()) return;
  game_ask_ = {
      .asked = true, .browse = false, .id = id, .install = install, .pack = std::string(folder)};
  cue(ui::MenuCue::enter);
}

void GameMenu::show_setup(Host& host, std::string note) {
  show(host);
  show_games();
  games_.set_note(std::move(note));
}

void GameMenu::ask(Host& host, Question question) {
  show(host, "options");  // one of our own pages, whatever menus the mod loaded has
  main_.reset();
  question_page_.ask(main_, std::move(question), game_table(*table_).lower_words);
}

void GameMenu::show_games() {
  cue(ui::MenuCue::enter);
  in_games_ = true;
  games_.open();
}

void GameMenu::update_games(const ui::MenuInput& in, Host& host) {
  if (in.up || in.down) cue(ui::MenuCue::move);
  const GamesAction did = games_.input(in);
  if (did == GamesAction::none) return;
  const bool left = did == GamesAction::leave;
  cue(left || did == GamesAction::out ? ui::MenuCue::back : ui::MenuCue::enter);
  if (left) {
    in_games_ = false;
    refresh_main(host);
  } else if (did == GamesAction::open || did == GamesAction::browse) {
    // The window's to do: the row's game opened, or a folder asked for.
    const GameRow row = games_.chosen();
    const bool browse = did == GamesAction::browse;
    game_ask_ = {.asked = true,
                 .browse = browse,
                 .id = row.id,
                 .install = browse ? std::string() : row.install,
                 .pack = browse ? std::string() : row.pack};
  }
}

void GameMenu::show_demos() {
  cue(ui::MenuCue::enter);
  in_demos_ = true;
  // Back from a demo it started, the page stands as it was.
  if (std::exchange(demos_stand_, false)) return;
  ge::replay::RecordingsSetup with = demos_with_ ? demos_with_() : ge::replay::RecordingsSetup{};
  if (!with.named_board)
    with.named_board = [this](ui::DrawList& list, const ui::Rect& box,
                              const ge::replay::RecordingFacts& f, int lit,
                              std::vector<ge::replay::RecordingName>& names) {
      const ClassicArt* art = list_art();
      return art != nullptr && draw_recorded_board(list, box, *art, f, lit, names);
    };
  demos_.open(std::move(with));
}

void GameMenu::update_demos(const ui::MenuInput& in, Host& host) {
  using ge::replay::RecordingsResult;
  const ListKeys more = std::exchange(list_keys_, {});
  ge::replay::RecordingsInput press{.up = in.up,
                                    .down = in.down,
                                    .left = in.left,
                                    .right = in.right,
                                    .page_up = more.page_up,
                                    .page_down = more.page_down,
                                    .home = more.home,
                                    .end = more.end,
                                    .accept = in.accept && in.letter != ' ',  // SPACE is a letter
                                    .back = in.back,
                                    .erase = in.erase > 0,
                                    .remove = in.del,
                                    .folders = more.tab,
                                    .relist = in.refresh,
                                    .typed = in.typed,
                                    .wheel = more.wheel,
                                    .pointer = {in.pointer_x, in.pointer_y},
                                    .pointer_moved = in.pointer_moved,
                                    .click = in.click};
  if (press.typed.empty() && in.letter != 0) press.typed = std::string(1, in.letter);
  const auto on = [&](const ui::Rect& r) {
    return press.click && r.w > 0 && press.pointer.x >= r.x && press.pointer.x < r.right() &&
           press.pointer.y >= r.y && press.pointer.y < r.bottom();
  };
  if (const bool back = on(demo_corners_.back); back || on(demo_corners_.play)) {
    press.click = false;
    (back ? press.back : press.accept) = true;
  }
  const auto shown = [this] { return std::pair(demos_.view(), demos_.side()); };
  const auto before = shown();
  RecordingsResult did = demos_.input(press);
  for (int more_off = 1; more_off < in.erase; more_off++) {
    ge::replay::RecordingsInput off;
    off.erase = true;
    demos_.input(off);
  }
  if (in.up || in.down || in.left || in.right)
    cue(ui::MenuCue::move);
  else if (did == RecordingsResult::leave || (shown() != before && in.back))
    cue(ui::MenuCue::back);
  else if (did == RecordingsResult::pick_folder || shown() != before)
    cue(ui::MenuCue::enter);

  demo_folder_ask_ = demo_folder_ask_ || did == RecordingsResult::pick_folder;
  if (did == RecordingsResult::play) {
    demo_ask_ = demos_.chosen().path;
    demo_start_ = demos_.start();
    demo_copies_ = demos_.chosen_copies();
    demos_stand_ = true;
    hide();
  }
  if (did == RecordingsResult::leave) {
    in_demos_ = false;
    refresh_main(host);
  }
}

void GameMenu::show_servers() {
  cue(ui::MenuCue::enter);
  in_servers_ = true;
  if (!servers_.open() && con_ != nullptr) con_->print("join a game: " + servers_.note());
}

// A full server waited for (Q on JOIN A GAME) is asked on with the page closed, and joined once a
// place on it is free.
void GameMenu::wait_for_place() {
  if (!in_servers_ && (servers_.waiting() || servers_.quick_joining())) servers_.frame(dt_);
  const std::optional<ge::net::Address> open = servers_.take_opened();
  if (!open || con_ == nullptr) return;
  const std::string address = ge::net::to_string(*open);
  con_->print("A place is free on " + address + ": joining it.");
  con_->append("connect " + address + "\n");
}

void GameMenu::update_servers(const ui::MenuInput& in, Host& host) {
  servers_.frame(dt_);
  if (in.up || in.down || in.left || in.right) cue(ui::MenuCue::move);
  switch (servers_.input(in)) {
    case ge::serverlist::BrowserResult::leave:
      cue(ui::MenuCue::back);
      in_servers_ = false;
      if (hosted_)  // opened from the mod's own menus, which are what is under it
        show(host, first_page(host));
      else
        refresh_main(host);
      return;
    case ge::serverlist::BrowserResult::join:  // the console has the command: a join, or a watch
      if (servers_.hide_on_join()) hide();     // sb_autohide
      return;
    case ge::serverlist::BrowserResult::door:
      // A door drawn beside the list (SPECIFY, CREATE): the row of the page under it pressed.
      cue(ui::MenuCue::enter);
      in_servers_ = false;
      refresh_main(host);
      if (main_.focus(servers_.door())) pressed_.push_front(ui::MenuInput{.accept = true});
      return;
    case ge::serverlist::BrowserResult::none:
      return;
  }
}

void GameMenu::show_gallery() {
  cue(ui::MenuCue::enter);
  in_gallery_ = true;
  gallery_.scan();  // a screenshot taken since the last look
  gallery_.reset();
}

void GameMenu::update_gallery(const ui::MenuInput& in, Host& host) {
  ge::capture::GalleryInput gi;
  gi.up = in.up;
  gi.down = in.down;
  gi.left = in.left;
  gi.right = in.right;
  gi.accept = in.accept;
  gi.back = in.back;
  gi.del = in.del;
  // O, or a click on the footer's SHOW IN FINDER: the selected file (or the folder) shown in the
  // system's file manager by the console's `reveal` (platform/reveal.hpp).
  const bool on_reveal = in.click && gallery_page_.hit_reveal(in.pointer_x, in.pointer_y);
  gi.reveal =
      (in.letter == 'o' || on_reveal) && gallery_.mode() != ge::capture::GalleryMode::confirm;
  if (in.pointer_moved || in.click)
    gi.pointed = gallery_page_.hit_entry(in.pointer_x, in.pointer_y).value_or(-1);
  gi.click = in.click && gi.pointed >= 0 && !on_reveal;
  if (in.up || in.down || in.left || in.right) cue(ui::MenuCue::move);
  if (in.accept || gi.click) cue(ui::MenuCue::enter);
  const ge::capture::GalleryAction did = gallery_.input(gi);
  if (did == ge::capture::GalleryAction::leave) {
    cue(ui::MenuCue::back);
    in_gallery_ = false;
    refresh_main(host);
    return;
  }
  if (did == ge::capture::GalleryAction::reveal && host.console != nullptr) {
    cue(ui::MenuCue::enter);
    host.console->execute("reveal \"" + gallery_.reveal_target() + "\"");
  }
  gallery_.poll();
}

void GameMenu::refresh_main(const Host& host) {
  refresh(main_, host, classic());
  save_pictures_.dress(main_, host, game_files_);
  if (host.console != nullptr)
    stream_page_.fill(main_, *host.console, game_table(*table_).lower_words, classic());
  crosshair_page_.dress(main_, host);
}

#if SE_CLASSIC_ENHANCE
namespace {

std::vector<ce::Borrowed> lent_by(const std::vector<BorrowedGame>& games) {
  std::vector<ce::Borrowed> out;
  out.reserve(games.size());
  for (const BorrowedGame& g : games) out.push_back({g.install, g.name, g.things, g.map});
  return out;
}

}  // namespace

bool GameMenu::enhance_game(std::string* error) {
  const auto refuse = [&](std::string why) {
    *error = std::move(why);
    return false;
  };
  if (game_.empty()) return refuse("No game is loaded. Pick one on SELECT GAME first.");
  if (!enhances()) return refuse(game_name() + " cannot be enhanced yet.");
  // A path that is not there is refused at once, with the reason the open gives (no pack is read
  // for it); an install is opened and hashed on the run's own thread.
  if (std::error_code ec; !std::filesystem::exists(game_, ec)) {
    ce::Source src;
    std::string why;
    if (!ce::open_source(game_, &src, &why)) return refuse(why);
  }
  if (ge::classic::cache_root_for(game_).empty())
    return refuse("There is no folder on this computer to keep the enhanced files in.");
  ce::Wants wants;
  wants.install = game_;
  wants.name = game_name();
  wants.borrowed = lent_by(borrowed_);
  const ge::console::Cvar* living = con_ != nullptr ? con_->cvars().find("r_living") : nullptr;
  wants.light = living != nullptr && living->value == "0";  // nothing else reads the rebaked light
  // A pack that does not open fails its run's first stage, its reason in the news.
  enhancing_->start(std::move(wants), {});  // each game's into its own cache
  return true;
}

void GameMenu::set_borrowed(std::vector<BorrowedGame> borrowed) {
  borrowed_ = std::move(borrowed);
  if (!game_.empty() && enhancing_->played() == game_) enhancing_->borrow(lent_by(borrowed_));
}

bool GameMenu::enhancing() const { return enhancing_->working(); }
int GameMenu::enhanced_rounds() const { return enhancing_->rounds(); }

std::optional<Enhanced> GameMenu::take_enhanced() {
  const std::optional<ce::EnhanceQueue::News> news = enhancing_->poll();
  if (!news) return std::nullopt;
  Enhanced made;
  made.pictures = news->pictures, made.world = news->world;
  if (!news->error.empty())
    made.said = "Enhancing " + news->name + " stopped: " + news->error;
  else if (news->done)
    made.said = "Enhancing is done.";
  return made;
}

#else
// A build without classic enhance: no run to start.
bool GameMenu::enhance_game(std::string* error) {
  *error = "This build has no classic enhance.";
  return false;
}

void GameMenu::set_borrowed(std::vector<BorrowedGame> borrowed) { borrowed_ = std::move(borrowed); }

bool GameMenu::enhancing() const { return false; }
int GameMenu::enhanced_rounds() const { return 0; }
std::optional<Enhanced> GameMenu::take_enhanced() { return std::nullopt; }
#endif

bool GameMenu::enhances() const {
  const ge::classic::content::Profile* game =
      table_ != nullptr ? ge::classic::content::find_profile(game_table(*table_).game) : nullptr;
  return game == nullptr || game->archives.empty();
}

std::string GameMenu::game_name() const {
  const ge::classic::content::Profile* game =
      table_ != nullptr ? ge::classic::content::find_profile(game_table(*table_).game) : nullptr;
  return game != nullptr ? std::string(game->what) : "the game";
}

void GameMenu::press_key(std::string_view key, Host& host) {
  if (waiting_.empty() || waiting_fresh_ || host.console == nullptr) return;
  const std::string command(bind_command(*table_, waiting_page_, waiting_));
  waiting_.clear();
  cue(key == "escape" ? ui::MenuCue::back : ui::MenuCue::change);
  if (!command.empty() && (key == "backspace" || key == "del")) {
    unbind_control(*host.console, command);
  } else if (!command.empty() && key != "escape") {
    if (!bind_control(*host.console, command, key))
      host.console->print("controls: '" + std::string(key) + "' names no key to bind");
  }
  refresh_main(host);
}

void GameMenu::dress_quit(const Host& host) {
  ui::Page* quit = main_.page("quit");
  const bool up = open_ && main_.top().id == "quit";
  const bool was = quit_up_;
  quit_up_ = up;
  if (quit == nullptr || !up || was) return;
  // The game's own box (Quake's jokes) once its files are loaded in its own look; the shell's
  // question else.
  const std::span<const QuitJoke> jokes = game_table(*table_).quit_jokes;
  const bool joke = classic() && !jokes.empty() && host.files != nullptr;
  if (joke) {
    if (quit_seed_ == 0)
      quit_seed_ =
          static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count() | 1);
    ge::core::Rng rng = ge::core::make_rng(quit_seed_);
    quit_joke_ = ge::core::int_in(rng, 0, static_cast<int32_t>(jokes.size()) - 1);
    quit_seed_ = rng.a;
  } else {
    quit_joke_ = -1;
  }
  if (ui::Item* ask = quit->find("ask")) {
    std::string text;
    if (quit_joke_ >= 0 && static_cast<size_t>(quit_joke_) < jokes.size()) {
      for (const std::string_view line : jokes[static_cast<size_t>(quit_joke_)])
        text += (text.empty() ? "" : "\n") + std::string(line);
    } else if (const Entry* e = find_entry("quit", "ask", *table_)) {
      text = e->text;
    }
    ask->text = text;
  }
}
std::vector<std::string> GameMenu::take_hosted_sounds() {
  std::vector<std::string> names = std::exchange(picked_sounds_, {});
  if (hosted_ && game_table(*table_).hosted->take_sounds != nullptr)
    game_table(*table_).hosted->take_sounds(hosted_.get(), names);
  if (own_screen_ && game_table(*table_).own_screen->take_sounds != nullptr)
    game_table(*table_).own_screen->take_sounds(own_screen_.get(), names);
  return names;
}

}  // namespace shooters_edge::menu
