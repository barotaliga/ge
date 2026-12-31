// Shooter's Edge's HUDs defined: the looks' names, hud_style, the HUD made and its cvars, and the
// overlays' and chat's places (the table is layout_table.cpp, the fill layout_fill.cpp).
//
// ge:summary Shooter's Edge's HUDs: looks, hud_style, make_hud, the cvars, the overlays' and chat's
// ge:summary places
// ge:keywords hud layout looks hud_style make_hud add_cvars notify centre sizeup sizedown roster
// ge:keywords chat
// ge:skill ui console
// ge:test tests/shooters_edge_hud_test.cpp
#include "shooters_edge/hud/layout.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "shooters_edge/hud/layout_internal.hpp"

namespace shooters_edge::hud {

namespace gh = ge::hud;
namespace ui = ge::ui;

using namespace detail::layout;

namespace {

constexpr std::array<std::string_view, kLooks> kLookNames = {"classic", "modern",   "compact",
                                                             "arena",   "tactical", "minimal"};

}  // namespace

Ammo ammo_of(Weapon w) {
  switch (w) {
    case Weapon::shotgun:
    case Weapon::double_shotgun:
      return Ammo::shells;
    case Weapon::nailgun:
    case Weapon::heavy_nailgun:
      return Ammo::nails;
    case Weapon::grenade_launcher:
    case Weapon::rocket_launcher:
      return Ammo::rockets;
    case Weapon::beam_gun:
      return Ammo::cells;
    case Weapon::melee:
      break;
  }
  return Ammo::none;
}

std::string_view look_name(Look l) { return kLookNames[static_cast<size_t>(l)]; }

namespace {
constexpr std::array<std::string_view, 3> kGroupingNames = {"ammo", "pairs", "row"};
}  // namespace

std::string_view grouping_name(Grouping g) { return kGroupingNames[static_cast<size_t>(g)]; }

Grouping grouping_from(std::string_view word, Grouping fallback) {
  for (size_t i = 0; i < kGroupingNames.size(); ++i)
    if (kGroupingNames[i] == word) return static_cast<Grouping>(i);
  return fallback;
}

Look look_from(std::string_view word) {
  for (size_t i = 0; i < kLookNames.size(); ++i)
    if (kLookNames[i] == word) return static_cast<Look>(i);
  return Look::modern;
}

gh::Style hud_style() {
  gh::Style st;
  const gh::Face face = gh::Face::bitmap(ge::charset::FontId::square);
  st.value_face = st.caption_face = st.big_face = face;
  st.caption = ui::hex(0xe9d9b8);
  st.shadow = ui::hex(0x0a0604, 0.9f);
  st.plate = ui::hex(0x140c08, 0.6f);
  st.track = ui::hex(0xffffff, 0.22f);
  st.good = ui::hex(0x8ee06a);
  st.bad = ui::hex(0xff4a38);
  st.accent = ui::hex(0xffd36a);
  return st;
}

gh::Style hud_style(const HudArt& art) {
  gh::Style st = hud_style();
  if (art.glyphs.empty()) return st;
  const gh::Face face = gh::Face::glyph_sheet(art.glyphs);
  st.value_face = st.caption_face = st.big_face = face;
  return st;
}

Hud make_hud() {
  Hud hud;
  for (const Row& r : rows()) hud.layout.add(r.spec);
  return hud;
}

void add_cvars(ge::console::Console& con, Hud& hud) {
  ge::hud::add_crosshair_cvars(con.cvars(), hud.crosshair);
  ge::hud::add_readout_cvars(con.cvars(), hud.readouts);
  ge::hud::add_draw_commands(con, hud.readouts.draws);  // draw, undraw
  hud.readouts.console = &con;
  // The rest is the shell's own HUD (client/window/cvar_layers.hpp's layers).
  ge::console::CvarLayer shell(con.cvars(), "shell");
  con.cvars().bind(
      {.name = "hud_style",
       .fallback = std::string(look_name(Look::modern)),
       .flags = ge::console::kArchive,
       .help = "The HUD's look.",
       .kind = ge::console::CvarKind::text,
       .values = "classic: the status bar; modern: the corners (the default); compact: an arch at "
                 "the bottom centre; arena: big figures bottom centre, guns and ammunition down "
                 "the right; tactical: shield over health bottom left, the loadout bottom right; "
                 "minimal: small figures",
       .related = "hud_scale hud_alpha viewsize"},
      &hud.look);
  con.cvars().bind(
      {.name = "viewsize",
       .fallback = "100",
       .flags = ge::console::kArchive,
       .help = "How much of the status bars is drawn.",
       .kind = ge::console::CvarKind::integer,
       .min = 100,
       .max = 120,
       .values = "100: every one (the default); 110: the classic look's status bar without its "
                 "inventory bar; 120: none, the crosshair and the messages staying",
       .related = "sizeup sizedown"},
      &hud.viewsize);
  // sizeup and sizedown: viewsize ten more or ten less, held in its own range (the default
  // configs bind them to = and -).
  for (const auto& [word, step] : {std::pair<const char*, int>{"sizeup", 10}, {"sizedown", -10}})
    con.add_command(
        word,
        std::string(word) + ": Makes the view " + (step > 0 ? "bigger" : "smaller") + " by 10.",
        [step](ge::console::Console& c, const ge::console::Args&) {
          if (const ge::console::Cvar* v = c.cvars().find("viewsize"))
            c.cvars().set("viewsize", std::to_string(static_cast<int>(v->number) + step),
                          ge::console::Source::local);
        });
  con.cvars().bind(
      {.name = "hud_sbar",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help = "How solid the classic look's status bar and inventory bar panels are.",
       .kind = ge::console::CvarKind::number,
       .min = 0,
       .max = 1,
       .values = "0: no panels, their pieces alone over the world, the guns in a column; between: "
                 "the panels that see-through over a full-height view (0.5: half); 1: the panels "
                 "whole, the view over them (the default)"},
      &hud.sbar);
  con.cvars().bind({.name = "hud_fragfeed_lines",
                    .fallback = "4",
                    .flags = ge::console::kArchive,
                    .help = "How many lines the frag feed shows at most.",
                    .kind = ge::console::CvarKind::integer,
                    .min = 1,
                    .max = 16,
                    .values = "1: the newest line alone; 4: four lines, the oldest dropped first "
                              "(the default); 16: the most",
                    .related = "hud_element hud_fragfeed_time"},
                   &hud.fragfeed_lines);
  con.cvars().bind({.name = "hud_fragfeed_time",
                    .fallback = "4",
                    .flags = ge::console::kArchive,
                    .help = "How long a line of the frag feed stays before it fades, in seconds.",
                    .kind = ge::console::CvarKind::number,
                    .min = 0.5,
                    .max = 60,
                    .values = "0.5: gone at once; 4: a line stays four seconds, then fades (the "
                              "default); 60: the longest",
                    .related = "hud_element hud_fragfeed_lines"},
                   &hud.fragfeed_time);
  con.cvars().bind({.name = "hud_team_self",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether the team overlay has a row for you too.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: your teammates alone; 1: you too (the default)",
                    .related = "hud_element"},
                   &hud.team_self);
  con.cvars().bind({.name = "hud_names_short",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "Whether a clan's tag is cut from the front of its players' names on "
                            "the frag feed, the team overlay and the watching line.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: every name whole (the default); 1: the front players of a "
                              "team share, up to its last mark, is left out",
                    .related = "hud_names_prefixes hud_element"},
                   &hud.names_short);
  con.cvars().bind({.name = "hud_names_prefixes",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "Tags cut from the front of any player's name on the frag feed, the "
                            "team overlay and the watching line, with spaces between them.",
                    .kind = ge::console::CvarKind::text,
                    .values = "TAGS: a name that starts with one is shown without it, as "
                              "\"[sa] koff.\"; empty: none (the default)",
                    .related = "hud_names_short"},
                   &hud.names_prefixes);
  con.cvars().bind(
      {.name = "hud_swap",
       .fallback = "0",
       .flags = ge::console::kArchive,
       .help = "The side the see-through classic bar's column of guns and ammunition stands on.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: the right edge (the default); 1: the left edge",
       .related = "hud_style"},
      &hud.swap);
  con.cvars().bind(
      {.name = "hud_vitals",
       .fallback = "left",
       .flags = ge::console::kArchive,
       .help =
           "The side of the screen health and armour stand on, in every look but the classic one.",
       .kind = ge::console::CvarKind::text,
       .values = "left: the left (the default); right: the right, the whole look mirrored",
       .related = "hud_style"},
      &hud.vitals);
  con.cvars().bind(
      {.name = "hud_guns",
       .fallback = "look",
       .flags = ge::console::kArchive,
       .help = "How the guns are laid out.",
       .kind = ge::console::CvarKind::text,
       .values = "ammo: two to a line by ammunition, each line led by its count; pairs: the same "
                 "lines, the counts apart; row: one row; look: each look's own (the default)"},
      &hud.guns);
  con.cvars().bind({.name = "hud_guns_all",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether every gun is shown, those not owned dim.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the guns owned alone; 1: every gun (the default)"},
                   &hud.guns_all);
  con.cvars().bind({.name = "hud_ammo_all",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether all four ammunition counts are shown.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the ammunition in hand alone; 1: all four (the default)"},
                   &hud.ammo_all);
  gh::add_hud_console(con, hud.layout);
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {{"sizeup", "sizedown viewsize"},
                                                              {"sizedown", "sizeup viewsize"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

void add_game_look(ge::console::Cvars& cvars, std::string_view game, bool only_its_own) {
  cvars.add(
      {.name = "hud_style",
       .fallback = std::string(look_name(Look::classic)),
       .flags = ge::console::kArchive,
       .help = "The HUD's look.",
       .kind = ge::console::CvarKind::text,
       .values = "classic: " + std::string(game) + "'s own HUD (the default); " +
                 (only_its_own
                      ? "modern, compact, arena, tactical, minimal: looks of the games that draw "
                        "them, as Quake (nothing changes here)"
                      : "modern: the corners; compact: an arch at the bottom centre; arena: "
                        "big figures bottom centre, guns and ammunition down the right; "
                        "tactical: shield over health bottom left, the loadout bottom "
                        "right; minimal: small figures"),
       .overlap = ge::console::Overlap::same,
       .related = "hud_scale hud_alpha viewsize"});
}

void keep_overlays_only(Hud& hud) {
  gh::Layout& L = hud.layout;
  for (size_t i = 0; i < L.size(); ++i)
    if (i != chat && i != fragfeed && i != team && i != watching && i != teamscores && i != place)
      L[i].content.on = false;
}

void keep_bars_only(Hud& hud) {
  gh::Layout& L = hud.layout;
  for (size_t i = frags; i < L.size(); ++i) L[i].content.on = false;
  if (const int cross = L.find("crosshair"); cross >= 0) L[size_t(cross)].content.on = false;
}

void set_roster(Hud& hud, std::span<const std::string> names, std::span<const std::string> teams,
                int me, bool teamplay) {
  for (size_t i = 0; i < hud.names.size(); ++i) {
    // Assigned only when changed: a name's string is not copied every frame.
    const std::string_view n = i < names.size() ? std::string_view(names[i]) : std::string_view();
    const std::string_view t = i < teams.size() ? std::string_view(teams[i]) : std::string_view();
    if (hud.names[i] != n) hud.names[i] = std::string(n);
    if (hud.teams[i] != t) hud.teams[i] = std::string(t);
  }
  hud.me = me;
  hud.teamplay = teamplay;
}

std::string_view shown_name(const Hud& hud, std::string_view name) {
  for (size_t i = 0; i < hud.names.size(); ++i)
    if (hud.names[i] == name) return hud.shown[i].empty() ? name : std::string_view(hud.shown[i]);
  return name;
}

bool told_frag(Hud& hud, std::string_view line, double t) {
  if (hud.obituaries.size() == 0) return false;
  std::optional<ge::shooter::Obituary> o = hud.obituaries.read(line, hud.names);
  if (!o) return false;
  if (hud.me >= 0 && size_t(hud.me) < hud.names.size() && o->victim == hud.names[size_t(hud.me)] &&
      o->killer != o->victim && !o->killer.empty())
    hud.killed_by = o->killer;
  hud.fragfeed.push(std::move(*o), ge::shooter::Roster{hud.names, hud.teams, hud.me, hud.teamplay},
                    t);
  return hud.layout[fragfeed].place.show;
}

bool team_overlay_on(const Hud& hud) { return hud.layout[team].place.show; }

bool place_line_on(const Hud& hud) { return hud.layout[place].place.show; }

gh::ElementPlace place_chat_px(Hud& hud, const gh::Frame& f, double x, double y, int scale) {
  gh::Element& e = hud.layout[chat];
  const gh::ElementPlace kept = e.place;
  const double px = std::max(scale, 1);
  const double sw = std::max(f.safe.w, 1.0f), sh = std::max(f.safe.h, 1.0f);
  e.place.parent.clear();
  e.place.x = (x * px - f.safe.x) / sw;
  if (y < 0) {  // the foot that far up from the screen's bottom
    e.place.anchor = std::string(gh::anchor_name(gh::Anchor::bottom_left));
    e.place.y = (f.height + y * px - (f.safe.y + f.safe.h)) / sh;
  } else {  // the top that far down from the screen's top
    e.place.anchor = std::string(gh::anchor_name(gh::Anchor::top_left));
    e.place.y = (y * px - f.safe.y) / sh;
  }
  e.place.attach = e.place.anchor;
  return kept;
}

void restore_chat(Hud& hud, const gh::ElementPlace& kept) { hud.layout[chat].place = kept; }

gh::ElementPlace feed_below(Hud& hud, const gh::Frame& f, float px) {
  gh::Element& e = hud.layout[fragfeed];
  const gh::ElementPlace kept = e.place;
  const std::optional<gh::Anchor> a = gh::anchor_from(e.place.anchor);
  if (px <= 0 || !e.place.parent.empty() || !a || static_cast<int>(*a) / 3 != 0) return kept;
  const double gap = 4.0 * f.scale, sh = std::max(f.safe.h, 1.0f);
  e.place.y = std::max(e.place.y, (px + gap - f.safe.y) / sh);
  return kept;
}

void restore_feed(Hud& hud, const gh::ElementPlace& kept) { hud.layout[fragfeed].place = kept; }

float status_lift(const Hud& hud, int height) {
  if (hud.sbar < 1 || height <= 0) return 0;  // a see-through bar covers nothing
  const gh::Layout& L = hud.layout;
  const gh::Element& bar = L[sbar];
  if (!bar.shown) return 0;
  float top = bar.drawn.y;
  if (L[ibar].shown) top = std::min(top, L[ibar].drawn.y);
  return std::clamp((static_cast<float>(height) - top) / static_cast<float>(height), 0.0f, 1.0f);
}

float status_bar_unit(const Hud& hud) {
  if (look_from(hud.look) != Look::classic) return -1;
  const gh::Element& bar = hud.layout[sbar];
  return hud.sbar > 0 && bar.shown ? bar.drawn_unit : 0;
}

bool draw_bar_fill(ge::ui::DrawList& dl, const Hud& hud, const HudArt& art, int width, int height) {
  const bool on = hud.sbar_fill >= 2 || (hud.sbar_fill == 1 && hud.classic_picture);
  if (!on || hud.sbar < 1 || art.backtile.empty() || width <= 0 || height <= 0) return false;
  const gh::Layout& L = hud.layout;
  const gh::Element& bar = L[sbar];
  if (!bar.shown || bar.drawn_unit <= 0) return false;
  ui::Rect bars = bar.drawn;
  if (L[ibar].shown) {
    const ui::Rect& i = L[ibar].drawn;
    const float x0 = std::min(bars.x, i.x), y0 = std::min(bars.y, i.y);
    bars = {x0, y0, std::max(bars.right(), i.right()) - x0,
            std::max(bars.bottom(), i.bottom()) - y0};
  }
  const auto W = static_cast<float>(width), H = static_cast<float>(height);
  const float top = std::floor(bars.y);
  if (top >= H) return false;
  // Picture pixels a screen pixel: the bars' own size (an art pixel is drawn_unit screen pixels,
  // `density` picture pixels).
  const float k = art.density / bar.drawn_unit;
  const auto tile = [&](float x0, float x1) {
    if (x1 <= x0) return;
    ui::Box b;
    b.rect = {x0, top, x1 - x0, H - top};
    b.fill = ui::solid({1, 1, 1, 1});
    b.image = &art.backtile;
    b.uv = {x0 * k, top * k, (x1 - x0) * k, (H - top) * k};  // from the screen's top left
    b.tile = true;
    b.nearest = art.density <= 1;
    b.feather = 0;
    dl.box(b);
  };
  tile(0, std::ceil(bars.x));
  tile(std::floor(bars.right()), W);
  return true;
}

double view_over_bars(Hud& hud, int height) {
  const float share = status_lift(hud, height);
  hud.layout.view_rise = share * static_cast<float>(height) * 0.5f;
  return share;
}

}  // namespace shooters_edge::hud
