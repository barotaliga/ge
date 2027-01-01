// The main menu over the game frame by frame: the update that reads the presses and runs the
// pages, the player figure turned on its page, and the menu drawn in either look (game_menu.hpp).
//
// ge:summary The main menu's frame: update by the presses, the player figure turned and drawn, the
// ge:summary menu drawn
// ge:keywords menu game-menu update draw figure player-view pointer escape frame
// ge:skill ui console enhance
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/menu/brightness_row.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/page_letters.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/menu/servers_letters.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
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

namespace ui = ge::ui;

// The page ESCAPE opens: in a level, the game's in-game page when it has one, else the root.
std::string_view GameMenu::first_page(const Host& host) const {
  const std::string_view in_level = table_of(host).in_level;
  return host.in_level && !in_level.empty() && main_.page(in_level) != nullptr ? in_level : "main";
}

void GameMenu::update(const ui::MenuInput& real, bool escape, Host& host, double dt) {
  update_page(real, escape, host, dt);
  wait_for_place();
  // Back at the root from a page of ours a mod's own menus stood behind: theirs again.
  if (open_ && hosted_ && !theirs_ && !ours() && !own_screen_ && !in_gallery_ && !in_servers_ &&
      !in_demos_ && !in_games_ && main_.at_root())
    show(host, first_page(host));
}

void GameMenu::update_page(const ui::MenuInput& real, bool escape, Host& host, double dt) {
  in_level_ = host.in_level;
  crosshair_ = host.crosshair;
  pointer_x_ = real.pointer_x;
  pointer_y_ = real.pointer_y;
  ui::MenuInput in = real;
  // A recipe's key, after a page it opened is up, never while a key is being bound; on a closed
  // menu only escape counts (it opens it, as the key does), and the rest wait for it to open.
  if (!pressed_.empty() && !toggle_ && pending_ == 0 && waiting_.empty() &&
      (open_ || pressed_.front().back)) {
    in = pressed_.front();
    pressed_.pop_front();
    escape = in.back && !open_;
  }
  dt_ = dt;
  waiting_fresh_ = false;
  const bool picked = open_ && waiting_.empty() && pick_table();  // `menu_modern` changed
  host.table = table_;
  host.quality_auto = quality_auto_.on;
  if (picked) refresh_main(host);
  options_.apply(main_);
  if (open_) screen_page_.refresh();
  if (open_) mic_page_.refresh(main_);
  if (std::exchange(own_asked_, false)) open_own_screen();
  if (own_screen_) {  // the game's own screen has every key while it is up
    if (!game_table(*table_).own_screen->update(own_screen_.get(), in, dt)) hide();
    return;
  }
  if (!waiting_.empty() && !bind_key_.empty()) {  // a recipe's key (`menu_bind`) comes now
    press_key(std::exchange(bind_key_, std::string()), host);
    return;
  }
  bind_key_.clear();
  if (!waiting_.empty()) return;  // the keys are press_key's until one comes
  if (pending_ != 0) {
    const int p = pending_;
    pending_ = 0;
    if (p == 2 || !open_) {
      if (open_) hide();
      return;
    }
    update_page(ui::MenuInput{.back = true}, false, host, dt);
    return;
  }
  if (toggle_) {
    toggle_ = false;
    const bool push = toggle_open_;
    toggle_open_ = false;
    // `togglemenu` is ESCAPE's twin: in a level it opens the game's in-game page too.
    const bool twin = toggle_page_.empty();
    const std::string page = twin ? std::string(first_page(host)) : toggle_page_;
    if (open_ && (twin || page == "main") && !push)
      hide();
    else if (page == "controls" && main_.page("keys") != nullptr)
      show(host, "keys");  // a game whose menu has its own key page (Quake II's)
    else
      show(host, page);
    return;
  }
  if (!open_) {
    if (escape && host.in_level && host.screen_up && host.console != nullptr) {
      host.console->execute("putaway");  // the rules' screen taken down, no menu
      escape_hold_ = 0;
      return;
    }
    if (escape_hold_ >= 0 && !escape) {  // still held past the putaway: the in-game page
      escape_hold_ = host.escape_held && host.in_level ? escape_hold_ + dt : -1;
      if (escape_hold_ < kEscapeHold) return;
      escape_hold_ = -1;
      escape = true;
    }
    if (escape) show(host, first_page(host));
    return;
  }
  if (theirs_ && ours()) show(host, first_page(host));  // `cr_menu se` typed over a mod's menus
  if (theirs_) {
    if (!game_table(*table_).hosted->update(hosted_.get(), in, dt)) hide();
    return;
  }
  if (in_gallery_) {
    update_gallery(in, host);
    return;
  }
  if (in_servers_) {
    update_servers(in, host);
    return;
  }
  if (in_demos_) {
    update_demos(in, host);
    return;
  }
  if (in_games_) {
    update_games(in, host);
    return;
  }
  // The focus where it was before the presses: moved (by a key or the pointer) is a click.
  ui::Menu& driven = main_;
  const std::string page_before = driven.top().id;
  const int focus_before = driven.top().focus;
  const auto moved = [&] {
    return driven.top().id == page_before && driven.top().focus != focus_before;
  };
  const bool help = help_pictures();
  if (help && (in.left || in.right || in.accept)) {
    help_page_ += in.left ? -1 : 1;
    cue(ui::MenuCue::move);
    return;
  }
  // A control's row: BACKSPACE or the delete key clears its keys, as the line under the page says.
  if ((in.del || in.erase) && host.console != nullptr && main_.top().focus >= 0) {
    const ui::Page& page = main_.top();
    const ui::Item& row = page.items[static_cast<size_t>(page.focus)];
    if (const std::string command(bind_command(*table_, page.id, row.id)); !command.empty()) {
      unbind_control(*host.console, command);
      refresh_main(host);
      cue(ui::MenuCue::change);
      return;
    }
  }
  // The setup page's colour picker: a click on a swatch sets the shirt or the pants.
  if (main_.top().id == "setup" && in.click && swatches_.w > 0 && host.console != nullptr) {
    int row = 0;
    const int colour = swatch_hit(swatches_, in.pointer_x, in.pointer_y, &row);
    if (colour >= 0) {
      host.console->execute((row == 0 ? "topcolor " : "bottomcolor ") + std::to_string(colour));
      refresh_main(host);
      cue(ui::MenuCue::move);
      return;
    }
  }
  const ui::Item* held = main_.focused();
  const std::string item_before = held != nullptr ? held->id : std::string();
  // The quit box, and a question in one, answers Y and N as well as its rows.
  ui::MenuInput asked = in;
  if ((main_.top().id == "quit" || main_.top().id == kQuestionBox) &&
      (in.letter == 'y' || in.letter == 'n')) {
    ui::Page& quit = main_.top();
    asked.accept = false;
    for (size_t i = 0; i < quit.items.size(); i++)
      if (in.letter == 'y' && quit.items[i].id == "yes") {
        quit.focus = static_cast<int>(i);
        asked.accept = true;
      }
    asked.back = in.letter == 'n';
  }
  stream_page_.take_typed(main_, asked);  // a stream key never reaches the menu's own rows
  // A menu that stays up with nothing loaded: ESCAPE on its first page is let be, unheard.
  if (host.stays && asked.back && main_.at_root()) return;
  // ESCAPE on the page it opened in a level goes back to the level, not to the root behind it.
  if (asked.back && host.in_level && main_.top().id == table_of(host).in_level) {
    hide();
    return;
  }
  // ENTER on a pick that names a page opens it (a place's bot picked by its head), where the
  // arrows still step through the picks.
  std::vector<ui::MenuEvent> events;
  if (const ui::Item* row = main_.focused(); asked.accept && row != nullptr && row->disabled)
    blocked_ = true;
  if (const ui::Item* pick = main_.focused(); asked.accept && pick != nullptr &&
                                              pick->kind == ui::ItemKind::choice &&
                                              !pick->opens.empty() && !pick->disabled) {
    events.push_back({ui::EventKind::activated, main_.top().id, pick->id});
    main_.open(pick->opens, &events);
    asked.accept = false;
  }
  for (ui::MenuEvent& e : main_.input(asked, hits_)) events.push_back(std::move(e));
  dress_quit(host);
  cue(ui::menu_cue(events, moved()));
  screen_page_.handle(events);
  mic_page_.handle(events);
  for (const ui::MenuEvent& e : events) {
    if (ServerPage::owns(e.page) && host.console != nullptr) {  // OPTIONS > SERVER SETTINGS
      server_page_.event(e, main_, *host.console);
      if (e.kind != ui::EventKind::changed) fill_server(host);
      continue;
    }
    if (screen_page_.owns(e) || mic_page_.owns(e) || crosshair_page_.event(e, host)) continue;
    if (QuestionPage::owns(e.page)) {  // the window's question
      if (question_page_.event(e)) {
        hide();
        return;
      }
      continue;
    }
    if (StreamPage::owns(e.page) && host.console != nullptr) {  // OPTIONS > STREAMING
      stream_page_.event(e, main_, *host.console);
      if (e.kind == ui::EventKind::closed) refresh_main(host);
      continue;
    }
    if (modern_.event(e, main_, host)) {
      refresh_main(host);
      continue;
    }
    if (e.kind == ui::EventKind::activated)
      if (const Entry* row = find_entry(e.page, e.item, table_of(host));
          row != nullptr && !row->sound.empty())
        picked_sounds_.emplace_back(row->sound);
    switch (apply_event(e, main_, host)) {
      case Outcome::close:
      case Outcome::back_at_root:
        hide();
        return;
      case Outcome::bind_key:
        waiting_ = e.item;
        waiting_page_ = e.page;
        waiting_fresh_ = true;
        if (ui::Item* it = main_.top().find(e.item); it != nullptr) {
          it->choices = {"PRESS A KEY"};
          if (!is_controls_page(e.page)) it->hint = "Press the desired key, Escape to cancel";
          it->choice = 0;
        }
        return;
      case Outcome::screenshots:
        show_gallery();
        return;
      case Outcome::servers:
        show_servers();
        return;
      case Outcome::demos:
        show_demos();
        return;
      case Outcome::games:
        show_games();
        if (e.item == "mods") games_.open_playing();  // the game's own list
        return;
      case Outcome::pack:
        start_pack(pack_row_folder(e.page, e.item));
        return;
      case Outcome::none:
        break;
    }
    if (e.kind == ui::EventKind::opened) {
      help_page_ = 0;
      refresh_main(host);
    }
  }
  modern_.refresh(main_, host.console);
  read_settings(main_, host);
  crosshair_page_.dress(main_, host);
  dress_brightness(main_, host);
  update_figure(in, host, dt);
  if (host.console != nullptr) {
    server_page_.after(main_, page_before, item_before, *host.console);
    stream_page_.after(main_, page_before, item_before, *host.console);
    if (StreamPage::owns(main_.top().id))
      stream_page_.fill(main_, *host.console, game_table(*table_).lower_words, classic());
    server_page_.tick(dt, *host.console);
    const size_t repo_maps = host.server_maps != nullptr ? host.server_maps->size() : 0;
    if (server_page_.open() && host.sheet != nullptr &&
        (host.sheet->revision != sheet_seen_ || repo_maps != server_maps_seen_))
      fill_server(host);
  }
}

namespace {

// The player page, or another page the game's figures stand on (FigureBook::stands).
bool figure_page(const ui::Menu& menu, const MenuTable& table) {
  const std::string_view top = menu.top().id;
  return top == "setup" || (table.figures != nullptr && table.figures->stands != nullptr &&
                            table.figures->stands(top));
}

}  // namespace

void GameMenu::update_figure(const ui::MenuInput& in, const Host& host, double dt) {
  if (!figure_page(main_, game_table(table_of(host)))) {
    figure_box_ = swatches_ = {};
    return;
  }
  FigureLook look;
  look.q2 = game_table(table_of(host)).own_figures;
  look.skin = host_value(host, "skin");
  double x = 0;
  look.top = ge::console::parse_number(host_value(host, "topcolor"), x) ? static_cast<int>(x) : 0;
  look.bottom =
      ge::console::parse_number(host_value(host, "bottomcolor"), x) ? static_cast<int>(x) : 0;
  look.own = host_value(host, "r_player_model");
  if (look.q2) look.top = look.bottom = -1;  // Quake II's figures wear their skins' own colours
  look.vweps = ge::console::parse_number(host_value(host, "r_drawvweps"), x) && x != 0;
  if (const ui::Item* w = main_.top().find("figweapon"); w != nullptr) look.weapon = w->choice;
  if (const FigureBook* book = game_table(table_of(host)).figures;
      book != nullptr && book->picture != nullptr) {
    const auto [model, skin] = split_look(host_value(host, book->setting), *book);
    look.picture = book->picture(model, skin);
    if (book->mesh != nullptr) {
      look.mesh = book->mesh;
      look.model = model;
      look.model_skin = skin;
    }
  }
  figure_.set_files(host.files, art_.palette);
  figure_.set_look(look);
  figure_.update({.x = in.pointer_x, .y = in.pointer_y, .held = in.pointer_held, .click = in.click},
                 figure_box_, dt);
}

void GameMenu::draw_figure(ui::DrawList& list) {
  if (figure_box_.w < 8 || figure_box_.h < 8) return;
  const ui::Image* pic =
      figure_.picture(static_cast<int>(figure_box_.w), static_cast<int>(figure_box_.h));
  if (pic != nullptr) {
    ui::Box b;
    b.rect = figure_box_;
    if (figure_.still()) {  // a square picture, centred in the figure's place
      const float side = std::min(figure_box_.w, figure_box_.h) * 0.6f;
      b.rect = {figure_box_.x + (figure_box_.w - side) / 2,
                figure_box_.y + (figure_box_.h - side) / 2, side, side};
    }
    b.image = pic;
    b.uv = {0, 0, static_cast<float>(pic->width), static_cast<float>(pic->height)};
    b.feather = 0;
    list.box(b);
  }
  if (swatches_.w <= 0) return;
  const ui::Item* top = main_.top().find("topcolor");
  const ui::Item* bottom = main_.top().find("bottomcolor");
  for (int row = 0; row < 2; ++row) {
    const int chosen = row == 0 ? (top ? top->choice : -1) : (bottom ? bottom->choice : -1);
    for (int c = 0; c < 14; ++c) {
      const ui::Rect r = swatch_rect(swatches_, row, c);
      // A colour's swatch shows its row's bright end, as a shirt in it looks lit.
      const int index = c < 8 ? c * 16 + 4 : c * 16 + 11;
      if (c == chosen) list.rect(r, ui::hex(0xffffff, 1));
      list.rect(ge::ui::inset(r, c == chosen ? r.w * 0.18f : r.w * 0.08f), art_.colour(index));
    }
  }
}

bool GameMenu::help_pictures() const {
  return classic() && main_.top().id == "help" && help_pages(art_) > 0;
}

bool GameMenu::draws_pointer() const {
  if (open_ && theirs_) return true;  // a mod's own menus draw theirs
  if (!open_ || in_gallery_ || !own() || pointer() != nullptr) return false;
  return look_up()->pointer != nullptr;
}

OwnLookFrame GameMenu::own_frame(int width, int height, double t) const {
  OwnLookFrame frame{.width = width, .height = height, .t = t, .in_level = in_level_};
  frame.size = options_.size();
  if (!art_.modern) frame.size = {};  // the game's own menu stays as large as it was made
  return frame;
}

void GameMenu::draw(ui::DrawList& list, int width, int height, double t) {
  art_.size = options_.size(/*whole_pixels=*/true);
  if (!art_.modern) art_.size.scale = 1;  // the game's own menu stays as large as it was made
  draw_page(list, width, height, t);
  if (open_ && !own_screen_ && !theirs_ && !in_gallery_ && !in_servers_ && !in_demos_ &&
      !in_games_) {
    draw_crosshair_preview(list, main_, hits_, crosshair_, crosshair_page_.colours(), width,
                           height);
    if (own() || classic() || roll_page()) {
      draw_brightness_picture(list, main_, hits_, width, height);
      mic_page_.draw(list, main_, hits_, width, height);
    }
  }
  if (!theirs_ && draws_pointer() && pointer_x_ >= 0)
    look_up()->pointer(look_art(), list, pointer_x_, pointer_y_, own_frame(width, height, t));
}

void GameMenu::draw_save_picture(ui::DrawList& list, int width, int height) const {
  const ui::Item* row = main_.focused();
  if (row == nullptr || row->picture == nullptr) return;
  const ge::console::Cvar* mode = con_ != nullptr ? con_->cvars().find("vid_classic") : nullptr;
  if (mode != nullptr && mode->value != "0") return;  // the page as the game first drew it
  const ui::Image& picture = *row->picture;
  ui::Box b;
  b.rect = save_picture_box(hits_, picture, width, height);
  if (b.rect.w <= 0) return;
  b.image = &picture;
  b.uv = {0, 0, static_cast<float>(picture.width), static_cast<float>(picture.height)};
  b.feather = 0;
  list.box(b);
}

void GameMenu::draw_page(ui::DrawList& list, int width, int height, double t) {
  problems_.clear();
  if (!open_) return;
  if (own_screen_) {
    game_table(*table_).own_screen->draw(own_screen_.get(), list, width, height, t);
    return;
  }
  if (theirs_) {
    game_table(*table_).hosted->draw(hosted_.get(), list, width, height, t);
    return;
  }
  if (in_gallery_) {
    gallery_page_.draw(list, gallery_, style_);
    problems_ = gallery_page_.problems();
    return;
  }
  if (in_servers_) {
    const OwnLook* look = own() && !worn_ ? look_up() : nullptr;
    // The picture SPACE will show is found or drawn while the selection rests on its server.
    if (const int at = servers_.selected();
        servers_.preview.picture && at >= 0 && at < static_cast<int>(servers_.rows().size()))
      servers_.preview.picture(
          servers_.list()
              .entries[static_cast<size_t>(servers_.rows()[static_cast<size_t>(at)])]
              .info.map);
    if (servers_.previewing()) {
      if (look != nullptr && look->server_preview != nullptr)
        look->server_preview(look_art(), list, servers_, own_frame(width, height, t));
      else if (const ClassicArt* art = look == nullptr ? list_art() : nullptr; art != nullptr)
        draw_server_preview(list, servers_, classic_letters(list, *art, width, height, t), width,
                            height);
      else
        draw_server_preview(list, servers_, modern_letters(list, style_, width, height), width,
                            height);
      return;
    }
    if (look != nullptr && look->servers != nullptr) {
      look->servers(look_art(), list, servers_, own_frame(width, height, t));
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      servers_.draw_classic(list, *art, width, height, t);
    } else {
      own_backdrop(list, width, height);
      ServersSheet sheet;
      sheet.letters = modern_letters(list, style_, width, height);
      draw_servers_letters(list, servers_, std::move(sheet), width, height);
    }
    problems_ = servers_.problems();
    return;
  }
  if (in_demos_) {
    const OwnLook* look = own() && !worn_ ? look_up() : nullptr;
    const bool caret = (static_cast<int>(std::floor(t * 4)) & 1) == 0;
    if (look != nullptr && look->letters != nullptr) {
      using View = ge::replay::RecordingsView;
      demo_corners_ = {.plays = demos_.view() == View::list && demos_.selection() != nullptr,
                       .back = {},
                       .play = {}};
      OwnLookFrame frame = own_frame(width, height, t);
      if (demos_.view() != View::board) frame.corners = &demo_corners_;
      demos_.draw(list, look->letters(look_art(), list, frame), caret);
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      const ui::Rect all{0, 0, static_cast<float>(width), static_cast<float>(height)};
      list.rect(all, ui::hex(0x000000, 0.8f));
      demos_.draw(list, lend_letters(classic_letters(list, *art, width, height, t)), caret);
    } else
      demos_.draw(list, style_, caret);
    problems_ = demos_.problems();
    return;
  }
  if (in_games_) {
    const OwnLook* look = own() && !worn_ ? look_up() : nullptr;
    if (look != nullptr && look->games != nullptr) {
      look->games(look_art(), list, games_, own_frame(width, height, t));
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      games_.draw_classic(list, *art, width, height, t);
    } else
      games_.draw(list, width, height, style_);
    problems_ = games_.problems();
    return;
  }
  if (own() && !help_pictures()) {
    problems_.clear();
    const MenuTable& own_table = game_table(*table_);
    OwnLookFrame frame = own_frame(width, height, t);
    frame.level_page = in_level_ && main_.top().id == own_table.in_level;
    if (worn_)
      worn_.look->draw(worn_.art.get(), list, worn_page(main_), frame, &hits_);
    else
      own_table.look->draw(own_art_.get(), list, main_, frame, &hits_);
    if (figure_page(main_, own_table) && figure_.ready() && look_up()->figure != nullptr) {
      figure_box_ = look_up()->figure(frame);
      swatches_ = {};
      draw_figure(list);
    }
    return;
  }
  if (classic() || roll_page()) {
    if (main_.top().id != shown_page_) {
      shown_page_ = main_.top().id;
      shown_at_ = t;
    }
    const OwnLook* look = game_table(*table_).look;
    if (const ClassicPages* own_pages = look != nullptr ? look->classic : nullptr;
        own_pages != nullptr) {
      const ge::console::Cvar* ref = con_ != nullptr ? con_->cvars().find("vid_ref") : nullptr;
      const ClassicPageFrame frame{
          width, height, t, t - shown_at_, ref != nullptr && ref->value == "soft", help_page_};
      if (own_pages->draw(list, main_, art_, frame, &hits_)) {
        // The player page's live figure where the game's page stands it.
        if (main_.top().id == "setup" && figure_.ready() && own_pages->figure != nullptr) {
          figure_box_ = own_pages->figure(art_, frame);
          swatches_ = {};
          if (figure_box_.w > 0) draw_figure(list);
        }
        draw_save_picture(list, width, height);
        return;
      }
    }
    const ClassicLayout l = layout_classic(main_, art_, width, height);
    hits_ = l.items;
    problems_ = classic_problems(main_, l, width, height);
    const bool setup = main_.top().id == "setup" && figure_.ready();
    if (setup) {
      const SetupFigureBox box = setup_figure_box(main_.top(), l, art_);
      figure_box_ = box.figure;
      swatches_ = box.swatches;
    }
    draw_classic(list, main_, art_, l, t, setup);
    if (setup) draw_figure(list);
    draw_save_picture(list, width, height);
    return;
  }
  ui::Menu& m = main_;
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)},
            ui::hex(0x000000, 0.55f));
  // A game's own words may be longer than ours: a page whose rows run out of their slabs is written
  // smaller, down to two thirds.
  ui::MenuStyle style = style_;
  style.size = options_.size();
  ui::MenuLayout layout = ui::layout_menu(m, width, height, style);
  problems_ = ui::layout_problems(m, layout, style);
  while (!problems_.empty() && style.item_size > style_.item_size * 0.67f) {
    style.item_size *= 0.95f;
    layout = ui::layout_menu(m, width, height, style);
    problems_ = ui::layout_problems(m, layout, style);
  }
  hits_ = layout.items;
  if (settle_)
    view_.settle(m, layout);
  else
    view_.frame(m, layout, dt_);
  settle_ = false;
  view_.draw(list, m, layout, style);
  if (m.top().id == "setup" && figure_.ready()) {
    // The modern look: the figure where a row's picture stands, the swatches under it.
    const ui::Rect p = layout.preview;
    const bool colours = m.top().find("topcolor") != nullptr;
    const float sw = colours ? std::min(p.w, p.h * 0.6f) : 0;
    swatches_ =
        colours ? ui::Rect{p.x + (p.w - sw) / 2, p.bottom() - sw / 7, sw, sw / 7} : ui::Rect{};
    figure_box_ = {p.x, p.y, p.w, p.h - (colours ? sw / 7 + 8 : 0)};
    draw_figure(list);
  }
}

}  // namespace shooters_edge::menu
