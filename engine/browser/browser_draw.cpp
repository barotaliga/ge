// JOIN A GAME drawn on the engine's list page, in the letters it is lent: the servers with the
// picked one's match beside them, the filters or the columns in that panel's place, and one server
// over the whole window with its map's picture behind it.
//
// ge:summary JOIN A GAME drawn: rows by group, the picked server's panel, filters, columns, a look
// ge:keywords server-browser draw-browser list-page letters-lent filter-chips filters-panel
// ge:keywords columns-panel server-look map-picture-behind last-seen people-and-bots keys-line
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp tests/browser_views_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "browser/browser_state.hpp"

namespace ge::browser {
namespace {

using ui::LetterRole;
using ui::ListPage;
using ui::PagePen;
using ui::PageRow;
using ui::Rect;

constexpr ui::Color kDim{0, 0, 0, 0.62f};

std::string joined(std::vector<std::string> parts) {
  std::erase(parts, std::string());
  std::string out;
  for (const std::string& p : parts) out.append(out.empty() ? "" : ", ").append(p);
  return out;
}

std::string counted(int n, const std::string& one) {
  return std::to_string(n) + " " + one + (n == 1 ? "" : "s");
}

int bots_on(const net::ServerInfo& in) { return in.players - net::people(in); }

const net::ServerEntry* picked(const ServerBrowser& page) {
  const auto at = static_cast<size_t>(std::max(0, page.selected()));
  if (at >= page.rows().size()) return nullptr;
  return &page.list().entries[static_cast<size_t>(page.rows()[at])];
}
int picked_index(const ServerBrowser& page) {
  return page.rows()[static_cast<size_t>(std::max(0, page.selected()))];
}

// WORDS

std::vector<std::string> standing(const ServerBrowser& page) {
  const int heard = net::server_list_answered(page.list());
  const auto known = static_cast<int>(page.list().entries.size());
  std::string counts = counted(static_cast<int>(page.rows().size()), "server");
  if (page.hidden() > 0) counts += ", " + std::to_string(page.hidden()) + " hidden";
  if (page.refreshing())
    counts += ", asking (" + std::to_string(heard) + " of " + std::to_string(known) + " answered)";
  std::vector<std::string> out{counts + ", sorted by " + page.sort_words()};
  if (const std::string f = page.filter_label(); !f.empty()) out.push_back("Filters: " + f);
  return out;
}

std::vector<std::string> nothing(const ServerBrowser& page) {
  if (const int n = page.hidden(); n > 0)
    return {"Every server is filtered out.", counted(n, "server") +
                                                 " answered. TAB shows what "
                                                 "hides them."};
  if (page.refreshing()) return {"Looking for servers.", "On the LAN and at the masters."};
  if (!page.asks_masters())
    return {"No servers found.",
            "None answered on the LAN. Name masters with sb_masters, or servers with sb_servers."};
  return {"No servers found.", "None answered on the LAN or at the masters."};
}

// Where its match stands: the phase, the time left.
std::string state_words(const net::ServerInfo& in, const net::Status& now) {
  std::string phase = in.state;
  if (phase.empty() && now.phase != net::StatusPhase::unknown)
    phase = net::status_phase_name(now.phase);
  if (now.time_left_s < 0) return phase;
  const std::string s = std::to_string(now.time_left_s % 60);
  return joined(
      {phase, std::to_string(now.time_left_s / 60) + (s.size() < 2 ? ":0" : ":") + s + " left"});
}

std::string who_words(const net::ServerInfo& in) {
  const int bots = bots_on(in);
  return joined(
      {std::to_string(net::people(in)) + "/" + std::to_string(in.max_players) + " players",
       bots > 0 ? counted(bots, "bot") : "",
       in.spectators > 0 ? std::to_string(in.spectators) + " watching" : ""});
}

std::string wants_words(const ServerBrowser& page, int index) {
  const ServerFacts facts = page.facts(index);
  std::vector<std::string> all;
  if (facts.locked) all.emplace_back("Needs a password");
  if (facts.map_missing) all.emplace_back("You lack the map");
  all.insert(all.end(), facts.needs.begin(), facts.needs.end());
  if (facts.watchable) all.emplace_back("Can be watched");
  return joined(std::move(all));
}

// Shown as it last was: when that is so, and whether it is silent now.
std::string seen_words(const ServerBrowser& page, int index) {
  const net::ServerEntry& e = page.list().entries[static_cast<size_t>(index)];
  if (!page.stale(index)) return {};
  return e.silent ? "As it was last seen. It does not answer now." : "As it was last seen.";
}

// THE SCORES

const std::vector<ui::PageColumn>& score_columns() {
  static const std::vector<ui::PageColumn> all = [] {
    std::vector<ui::PageColumn> c(4);
    c[0].id = "name", c[0].head = "PLAYER", c[0].rests = true;
    c[1].id = "team", c[1].head = "TEAM", c[1].goes = 2, c[1].most = 12;
    c[2].id = "score", c[2].head = "SCORE", c[2].right = true;
    c[3].id = "ping", c[3].head = "PING", c[3].goes = 1, c[3].right = true;
    return c;
  }();
  return all;
}

struct Scores {
  std::vector<ui::PageColumn> columns = score_columns();
  std::vector<PageRow> rows;
  int teams = 0;  // of them, first
};
Scores scores_of(const ServerBrowser& page, const net::ServerEntry& e, const net::Status& now) {
  Scores out;
  const auto add = [&](std::string name, std::string team, std::string score, std::string ping) {
    PageRow row;
    row.cells = {std::move(name), std::move(team), std::move(score), std::move(ping)};
    out.rows.push_back(std::move(row));
  };
  for (const net::StatusTeam& t : now.teams) {
    add(t.name, "", std::to_string(t.score), "");
    out.rows.back().lit = true;
    out.teams++;
  }
  if (out.teams > 0) out.rows.back().rule = true;
  for (const int i : page.preview_order()) {
    const net::ServerPlayer& who = e.info.roster[static_cast<size_t>(i)];
    add((page.is_friend(who.name) ? "* " : "") + who.name, who.team,
        who.spectator ? "watches" : std::to_string(who.frags),
        who.bot ? "bot" : std::to_string(who.ping_ms));
    out.rows.back().faded = who.spectator;
  }
  const bool sides = std::any_of(e.info.roster.begin(), e.info.roster.end(),
                                 [](const net::ServerPlayer& p) { return !p.team.empty(); });
  if (!sides) {
    out.columns.erase(out.columns.begin() + 1);
    for (PageRow& r : out.rows) r.cells.erase(r.cells.begin() + 1);
  }
  return out;
}

void put_scores(PagePen& pen, Scores scores, const Rect& box, const char* nobody) {
  std::vector<PageRow>& rows = scores.rows;
  if (rows.empty()) {
    pen.words({box.x, box.y}, box.w, nobody, LetterRole::faded);
    return;
  }
  const size_t fits = pen.table_fits(box), all = rows.size();
  if (fits == 0) return;
  if (all > fits) rows.resize(fits - 1);
  const std::vector<Rect> at = pen.table(box, scores.columns, rows);
  const float under = at.empty() ? box.y + 1.2f * pen.letters.line : at.back().bottom();
  if (all > fits)
    pen.words({box.x + pen.em * 0.6f, under}, box.w,
              "and " + std::to_string(all - rows.size()) + " more", LetterRole::faded);
}

constexpr const char* kNobody = "Nobody is there.";

// THE PANEL

void server_panel(PagePen& pen, const ServerBrowser& page, const ServerBrowser::State& st,
                  const Rect& box) {
  const net::ServerEntry* e = picked(page);
  if (e == nullptr) return;
  const int index = picked_index(page);
  if (st.map_behind(pen.out, box, e->info.map)) pen.out.rect(box, kDim, 0);
  const net::Status now = page.record(index);
  const float pad = pen.em * 0.8f, line = pen.letters.line, wide = box.w - 2 * pad;
  float y = box.y + pad;
  const auto say = [&](const std::string& words, LetterRole role) {
    if (words.empty() || y + line > box.bottom()) return;
    pen.words({box.x + pad, y}, wide, words, role);
    y += line;
  };
  say(e->info.name, LetterRole::lit);
  say(joined({e->info.map, e->info.mode, state_words(e->info, now)}), LetterRole::value);
  say(who_words(e->info), LetterRole::plain);
  if (box.h > line * 11) {
    say(wants_words(page, index), LetterRole::plain);
    say(page.route_words(index), LetterRole::plain);
    say(seen_words(page, index), LetterRole::faded);
    say(net::to_string(e->address), LetterRole::faded);
  }
  y += line * 0.4f;
  put_scores(pen, scores_of(page, *e, now), {box.x + pad, y, wide, box.bottom() - pad - y},
             kNobody);
}

// Two cells a row beside the list, under a heading. The rows' boxes.
std::vector<Rect> choice_panel(PagePen& pen, const Rect& box, const std::string& head,
                               const std::vector<PageRow>& rows, int first, int at) {
  const float line = pen.letters.line;
  pen.words({box.x, box.y}, box.w, head, LetterRole::plain);
  std::vector<ui::PageColumn> two(2);
  two[0].id = "what", two[0].rests = true;
  two[1].id = "is", two[1].right = true;
  return pen.table({box.x, box.y + 1.2f * line, box.w, box.h - 1.2f * line}, two, rows,
                   static_cast<size_t>(std::max(0, first)), static_cast<size_t>(std::max(0, at)),
                   false);
}

int panel_fits(const PagePen& pen, const Rect& box) {
  const float line = pen.letters.line;
  return std::max(1, static_cast<int>(pen.table_fits({0, 0, box.w, box.h - 1.2f * line}, false)));
}

// Held so that `at` is one of `fits` rows from `top` on.
int held(int& top, int at, int count, int fits) {
  top = std::clamp(top, at - fits + 1, std::max(at, 0));
  return top = std::clamp(top, 0, std::max(0, count - fits));
}

std::vector<PageRow> filter_table(const ServerBrowser& page) {
  std::vector<PageRow> out;
  for (const FilterRow& f : page.filter_rows()) {
    PageRow row;
    row.cells = {capitals(f.name), f.value};
    row.lit = f.on;
    out.push_back(std::move(row));
  }
  return out;
}

std::vector<PageRow> column_table(const ServerBrowser::State& st) {
  const std::vector<ui::PageColumn> all = server_columns();
  std::vector<PageRow> out;
  for (const auto& line : ui::column_choice_lines(st.columns, all, st.no_room, SIZE_MAX)) {
    PageRow row;
    row.cells = {line.left, line.right};
    row.faded = line.role == LetterRole::faded;
    out.push_back(std::move(row));
  }
  return out;
}

// THE LIST

struct Chip {
  Press press{};
  int index = 0;
};

// The saved searches by number key, then the game's filters: its name, or what it hides while it
// hides something.
std::vector<Chip> chips_into(const ServerBrowser& page, std::vector<ui::PageButton>& buttons) {
  std::vector<Chip> chips;
  int slot = 0;
  for (const SavedFilter& f : page.saved_filters()) {
    if (!f.words.empty()) {
      buttons.push_back({std::to_string(slot + 1) + " " + capitals(f.name), f.on});
      chips.push_back({Press::saved, slot});
    }
    slot++;
  }
  for (int i = 0; i < static_cast<int>(page.filters().size()); ++i) {
    const std::string on = page.filter_words(i);
    const std::string& name = page.filters()[static_cast<size_t>(i)].name;
    buttons.push_back({capitals(on.empty() ? name : on), !on.empty()});
    chips.push_back({Press::filter, i});
  }
  return chips;
}

PageRow row_of(const ServerBrowser& page, const std::vector<ui::PageColumn>& columns, size_t at) {
  const std::vector<int>& rows = page.rows();
  const int index = rows[at];
  PageRow row;
  for (const ui::PageColumn& c : columns) row.cells.push_back(server_cell(page, index, c.id));
  row.faded = page.stale(index);
  row.rule = at + 1 < rows.size() && page.group(index) != page.group(rows[at + 1]);
  return row;
}

std::string news_of(const ServerBrowser& page) {
  if (std::string note = page.note(); !note.empty()) return note;
  if (const auto w = page.waiting())
    return "Waiting for a place on " + w->name + ". " + page.key_words(Press::wait) + " stops.";
  return {};
}

ui::PageLetters printable_letters(const ui::MenuStyle& style, float unit) {
  ui::PageLetters l = ui::style_letters(style, unit);
  l.shown = [](std::string_view text) { return printable(text); };
  return l;
}

}  // namespace

bool ServerBrowser::State::map_behind(ui::DrawList& out, const Rect& box,
                                      const std::string& map) const {
  if (map.empty() || !game.map_picture) return false;
  out.push_clip(box);
  const bool drew = game.map_picture(out, box, map);
  out.pop_clip();
  return drew;
}

void ServerBrowser::State::draw_look(ServerBrowser& page, ui::DrawList& out,
                                     const ui::PageLetters& letters, const BrowserDress& dress) {
  const net::ServerEntry* e = picked(page);
  if (e == nullptr) return;
  const int index = picked_index(page);
  const net::Status now = page.record(index);
  Scores scores = scores_of(page, *e, now);
  ui::LookPage look;
  look.frame = dress.frame;
  look.title = e->info.name;
  look.left = joined({e->info.map, e->info.mode, state_words(e->info, now)});
  look.right = joined({who_words(e->info), page.latency_text(index) + " ms"});
  look.standing = seen_words(page, index);
  look.picture = [&](ui::DrawList& onto, const Rect& box) {
    return map_behind(onto, box, e->info.map);
  };
  if (game.board)
    look.board = [&](ui::DrawList& onto, const Rect& box) {
      return game.board(onto, box, e->info);
    };
  look.heads = std::move(scores.columns);
  look.people = std::move(scores.rows);
  look.nobody = kNobody;
  const int who = page.preview_player();
  look.picked =
      who < 0 ? -1 : scores.teams + std::min(player, int(page.preview_order().size()) - 1);
  std::string chosen;
  if (who >= 0) {
    const std::string& name = e->info.roster[static_cast<size_t>(who)].name;
    chosen = "Player: " + name + (page.is_friend(name) ? ", a friend" : "");
  }
  look.foot = joined({net::to_string(e->address), chosen, wants_words(page, index)});
  look.news = news_of(page);
  look.keys = page.keys();
  look.check = true;
  faults = ui::draw_look_page(out, letters, look).faults;
}

void ServerBrowser::draw(ui::DrawList& out, const ui::PageLetters& letters,
                         const BrowserDress& given) {
  State& st = *st_;
  st.row_boxes.clear();
  st.buttons.clear();
  st.faults.clear();
  st.read_columns();
  BrowserDress dress = given;
  if (dress.frame.w <= 0)
    dress.frame = {0, 0, static_cast<float>(out.width()), static_cast<float>(out.height())};
  if (st.view == BrowserView::preview) return st.draw_look(*this, out, letters, dress);

  ListPage p;
  p.frame = dress.frame;
  p.title = dress.title;
  p.standing = standing(*this);
  p.typed = st.typed;
  p.typing = st.searching;
  p.caret = dress.caret;
  p.hint = st.searching ? "a player, a map, a mod or a mode"
                        : key_words(Press::find) + " to find a player, a map, a mod or a mode";
  const std::vector<Chip> chips = chips_into(*this, p.buttons);
  p.columns = ui::chosen_columns(st.columns, server_columns());
  // Nothing under a head tells nobody anything: BOTS stands only while a server has some.
  if (std::none_of(st.rows.begin(), st.rows.end(), [&](int i) {
        return bots_on(st.list.entries[static_cast<size_t>(i)].info) > 0;
      }))
    std::erase_if(p.columns, [](const ui::PageColumn& c) { return c.id == "bots"; });
  p.rows = st.rows.size();
  p.picked = static_cast<size_t>(std::max(0, st.pick));
  p.row = [&](size_t i) { return row_of(*this, p.columns, i); };
  p.first = [&](size_t fits) {
    return static_cast<size_t>(
        held(st.top, st.pick, static_cast<int>(st.rows.size()), static_cast<int>(fits)));
  };
  p.nothing = nothing(*this);
  p.news = news_of(*this);
  p.keys = keys();
  p.check = true;
  std::vector<Rect> in_panel;
  const auto beside = [&](const std::string& head, std::vector<PageRow> rows, int& top, int at) {
    p.side_needed = true;
    p.side = [&, head, rows = std::move(rows), at](PagePen& pen, const Rect& box) {
      const int from = held(top, at, static_cast<int>(rows.size()), panel_fits(pen, box));
      in_panel = choice_panel(pen, box, head, rows, from, at);
    };
  };
  if (st.view == BrowserView::filters)
    beside("FILTERS", filter_table(*this), st.filter_top, st.filter_at);
  else if (st.view == BrowserView::columns)
    beside("COLUMNS", column_table(st), st.column_top, st.column_at);
  else if (st.k.show.facts && !st.rows.empty())
    p.side = [&](PagePen& pen, const Rect& box) { server_panel(pen, *this, st, box); };

  const ui::PageBoxes drew = ui::draw_list_page(out, letters, p);
  st.faults = drew.faults;
  st.row_boxes = st.view == BrowserView::list ? drew.rows : in_panel;
  st.no_room = drew.no_room;
  if (st.view != BrowserView::list) return;
  if (drew.search.w > 0) st.buttons.push_back({Press::find, drew.search, {}, -1});
  for (size_t i = 0; i < std::min(chips.size(), drew.buttons.size()); i++)
    st.buttons.push_back({chips[i].press, drew.buttons[i], {}, chips[i].index});
}

void ServerBrowser::draw(ui::DrawList& out, const ui::MenuStyle& style) {
  const auto w = static_cast<float>(out.width()), h = static_cast<float>(out.height());
  out.rect({0, 0, w, h}, {0, 0, 0, 0.72f});
  draw(out, printable_letters(style, std::min(w, h) / 720), BrowserDress{});
}

}  // namespace ge::browser
