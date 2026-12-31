// SHOOTER'S EDGE'S HUDS: six looks over one table of elements (engine/hud/layout.hpp), picked
// by the `hud_style` cvar and each element still the player's to move, resize, fade or hide with
// its `hud_<id>_*` cvars. The shell's own default is MODERN; a classic game loaded makes CLASSIC
// its default (`add_game_look`), the HUD it was made with.
//
//   - CLASSIC: the status bar across the bottom centre, flush with the bottom edge, in art
//     pixels: the armour's icon and figure, the portrait, the health, the ammunition's icon and
//     figure on the bar; above it the inventory bar with the four ammunition counts on its top
//     line, the guns in a row (the one in hand lit, a new one flashing), the keys and powerups in
//     their slots, the runes, and on a frag match the four best players' plates. The bar is
//     scaled by whole numbers (crisp pixel art) and never wider than the screen. Its pieces are
//     the bar's children (`hud_sbar_*`, `hud_ibar_*`).
//   - MODERN: the corners. Health and armour bottom left, each an icon, a big figure and a thin
//     bar, the keys above them; the rounds bottom right with the four ammunition counts and the
//     guns in pairs over them; the powerups down the right edge with their seconds left; the
//     frags top right.
//   - COMPACT: one arch at the bottom centre: health's arc rising from the left and armour's from
//     the right, their figures inside it either side of the weapon in hand, the rounds by its right
//     foot, the keys and the powerups over it; the guns small on the right edge.
//   - ARENA: the competitive look (arena shooters and the classic games' tuned configs): health
//     and armour as big figures either side of the portrait at the bottom centre, each with a
//     thin bar over it; the rounds small under the crosshair; the guns and the four ammunition
//     counts down the right edge; the powerups and their seconds across the top.
//   - TACTICAL: the hero and tactical shooters' look: health's figure bottom left beside its bar
//     with the armour as a segmented shield bar over it; the rounds big bottom right beside the
//     gun in hand, the four ammunition kinds over them and the guns as slots over those; the
//     powerups bottom centre.
//   - MINIMAL: figures only, small and a little faded: health and armour bottom left, the rounds
//     bottom right, the keys and the powerups only while held.
//
// THE OPTIONS, each a cvar: `hud_sbar` is how solid the classic look's two panels are: 1 whole,
// the view over them; under 1 that see-through over a full-height view; 0 gone, the guns owned
// and the ammunition counts in a column on the inventory row's right end (`hud_swap 1`: left);
// `hud_vitals left|right` puts every other look's health and armour on that side; `hud_guns
// ammo|pairs|row` groups the guns (`look`: each look's own); `hud_guns_all 0` shows only the guns
// owned, `hud_ammo_all 0` only the ammunition in hand. The armour's icon shows its type; while the
// classic bars show, the weapon in hand is raised over them (`status_lift`). The frag feed and the
// team overlay (both off until `hud_element <id> show 1` asks for them): § below.
//
// Every look shows the crosshair, the notify feed (top left), scr_chathud's `chat` (lower left)
// and the centre message, and with cl_weapongroups 1 the WEAPON GROUP (`hud_wgroup_*`): a column on
// the right edge that opens on a number key to the group's weapons and folds down into the one in
// hand, a gold `+` on it while its group holds another. A look draws with the HUD's ART (art.hpp):
// the free set, or the player's own classic pictures (its digits, icons, portrait and guns), only
// placed and sized anew.
//
// The figures' colours say what the classic bar said: a figure in the alarm colour is low
// (health or armour 25 or under, ammunition 10 or under); the shield shows "666" over its disc.
//
// ge:summary Shooter's Edge's HUDs: the classic status bar and five other looks, hud_style
// ge:keywords place_chat_px restore_chat scr_chathud_x scr_chathud_y hud_swap cl_hudswap cl_sbar
// ge:keywords hud shooter status-bar inventory-bar classic modern compact hud_style looks hud_sbar
// ge:keywords sbar-background transparent arena tactical minimal shield-bar loadout hud_vitals
// ge:keywords hud_guns hud_guns_all hud_ammo_all grouping pairs status_lift lift health armour ammo
// ge:keywords face portrait weapons keys powerups runes frags crosshair notify centre-message ring
// ge:keywords arcs fill_hud add_cvars layout elements viewsize wgroup weapon-group hud_wgroup
// ge:keywords frag-feed fragfeed hud_fragfeed told_frag team-overlay hud_team team_rows set_roster
// ge:keywords overlay-column sbar_column hud_team_self sbar-opacity keep_overlays_only watching
// ge:keywords hud_watching hud_teamscores teamscores place-line hud_place where-am-i
// ge:skill ui console
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "hud/corner_readouts.hpp"
#include "hud/feed.hpp"
#include "hud/layout.hpp"
#include "shooter/frag_feed.hpp"
#include "shooter/obituaries.hpp"
#include "shooter/team_overlay.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/crosshair.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::hud {

enum class Look : uint8_t { classic, modern, compact, arena, tactical, minimal };
inline constexpr int kLooks = 6;

// How a look lays out its guns (`hud_guns`): `ammo` two to a line by the ammunition they share
// (the beam gun, as wide as two, alone), each line led by that ammunition's count and icon;
// `pairs` the same lines with the counts kept apart (the look's stock); `row` one row, or one
// column where the look stands them down an edge.
enum class Grouping : uint8_t { ammo, pairs, row };
std::string_view grouping_name(Grouping g);
// The grouping a word names; `fallback` for a word that names none.
Grouping grouping_from(std::string_view word, Grouping fallback);

std::string_view look_name(Look l);
// The look a word names; the shell's own (modern) for a word that names none.
Look look_from(std::string_view word);

// The HUD's type and colours (the kit's style).
ge::hud::Style hud_style();
// The same for a game's own pictures: a classic game's glyph sheet (`art.glyphs`) writes its
// messages, the centre print and the figures in that game's letters; a set with no sheet keeps
// the charset above.
ge::hud::Style hud_style(const HudArt& art);

// The table and what fills it every frame.
struct Hud {
  ge::hud::Layout layout;
  std::string look = "modern";  // bound to hud_style: the shell's own look by default
  int32_t viewsize = 100;       // bound to viewsize: 110 drops the inventory bar, 120 every bar
  // hud_sbar: how solid the classic look's two panels are (1 whole; under 1 see-through over a
  // full-height view; 0 its pieces alone, the guns in a column)
  double sbar = 1;
  int32_t swap = 0;             // hud_swap: hud_sbar 0's column of guns and counts on the left edge
  std::string vitals = "left";  // hud_vitals: the side health and armour stand on (right: mirrored)
  std::string guns = "look";    // hud_guns: ammo, pairs or row; look: each look's own
  int32_t guns_all = 1;         // hud_guns_all: every gun, those not owned dim (0: owned ones)
  int32_t ammo_all = 1;         // hud_ammo_all: all four counts (0: the kind in hand alone)
  ge::hud::Feed notify{4, 4.0, 0.8, 0.15};
  // The frag feed (above): the loaded game's death lines, the feed, and its settings.
  ge::shooter::ObituaryBook obituaries;
  std::string obituaries_of;  // the game they were read for (the client's `game_hud`)
  ge::shooter::FragFeed fragfeed{4, 4.0, 0.8};
  int32_t fragfeed_lines = 4;  // hud_fragfeed_lines
  double fragfeed_time = 4;    // hud_fragfeed_time, s
  // The players as the viewer knows them (`set_roster`), for the feed's colours and a line that
  // could be read two ways.
  std::array<std::string, ge::shooter::kTeamSlots> names, teams;
  int me = -1;
  std::string killed_by;  // who killed the viewer in the last line that said so, until it is read
  bool teamplay = false;
  // The window prints the centre message itself, in the console's letters and size (the classic
  // look, as the classic games printed it: client/hud/screen_2d.hpp's `draw_classic_centre`); the
  // table's classic centre element stays off.
  bool console_centre = false;
  // Whether the picture is the classic look (r_quality 0), the window's each frame: `sbar_fill` 1.
  bool classic_picture = false;
  // Short names: each slot's name as the feed, the team's rows and the watching line show it,
  // the client's to fill by these two settings ("": the name itself; `shown_name`).
  std::array<std::string, ge::shooter::kTeamSlots> shown;
  int32_t names_short = 0;     // hud_names_short: a team's own tag cut from its names
  std::string names_prefixes;  // hud_names_prefixes: tags cut from any name
  // The team overlay (above): this frame's rows, the client's to fill.
  std::vector<ge::shooter::TeamRow> team_rows;
  // While watching (a recording, TV, a server joined to watch): whose eyes and the match's score,
  // the client's words each frame ("": none). `hud_element watching show`, `hud_element teamscores
  // show`.
  std::string watching, teamscores;
  std::string place;      // where the viewer stands, in words ("": no name for it); the client's
  int32_t team_self = 1;  // hud_team_self: the viewer's own row too
  std::vector<ge::shooter::FragIcon> frag_icons;  // the art's guns by weapon word (fill_hud)
  ge::hud::Feed* chat = nullptr;      // the chat lines on screen (scr_chathud), the client's
  ge::hud::ReadoutSettings readouts;  // scr_showspeed, scr_clock (the top-right corner)
  ge::hud::CrosshairSettings
      crosshair;       // crosshair, crosshair_color, crosshair_size, crosshair_alpha
  std::string centre;  // the centre message; empty for none
  double centre_until = 0;
  // When each bit of the status's items word last rose (the client's clock): a gun's pickup
  // flash; and the word as last filled.
  std::array<double, 32> rose_at = [] {
    std::array<double, 32> a{};
    a.fill(-1e9);
    return a;
  }();
  uint32_t items_seen = 0;
  // Quake's cl_sbar_fill (games/q1/client/q1_cvars.cpp; 0 off, 1 in the classic picture, 2 always):
  // the classic status bar's rows tiled across the whole screen's width with the packs' backtile
  // where the bar is narrower than the screen (`draw_bar_fill`). Another game leaves it 0.
  int32_t sbar_fill = 0;
};

// The table: every look's elements, parents before their children.
Hud make_hud();

// Registers hud_style, viewsize and every element's hud_ cvars (`hud` must outlive `con`).
void add_cvars(ge::console::Console& con, Hud& hud);

// A classic game's own default look while it is loaded: its layer meets `hud_style` as the same
// setting with `classic` as its default, so the game opens in the HUD it was made with (Quake's
// status bar; Quake II's and Quake III Arena's own HUDs, their notices the console's lines) where
// the shell opens in the modern corners. `game` names it in the setting's help;
// `only_its_own`: the window draws that game's own bar whatever the look, and the help says so.
void add_game_look(ge::console::Cvars& cvars, std::string_view game, bool only_its_own = false);

// Writes every element's content for this frame from the status and the art: the active look's
// elements on (as the status calls for), every other look's off.
void fill_hud(Hud& hud, const Status& s, const HudArt& art);
// After `fill_hud`: every element off but the chat lines (scr_chathud), the frag feed and the
// team overlay, for a game whose own bar draws the rest (Quake II's).
void keep_overlays_only(Hud& hud);
// After `fill_hud`: the status bars, counts and readouts of the player alone, for a game whose own
// HUD draws the rest while its rules wear Quake's things.
void keep_bars_only(Hud& hud);

// `viewsize` steps the bars away as Quake did: at 100 or under every element shows; at
// 110 the classic look drops its inventory bar (the status bar alone); at 120 every look drops its
// status elements (the bar, the corners, the arcs), leaving the crosshair, the feed and the centre
// message.

// THE FRAG FEED AND THE TEAM OVERLAY (genres/shooter/frag_feed.hpp, team_overlay.hpp), in every
// look and under a game's own bar, each off until the player turns it on (`hud_element fragfeed
// show 1`, `hud_element team show 1`), so a game looks as it always did until asked:
//   - `fragfeed` (top left, under the notify lines): the last deaths as killer, the weapon's
//     picture and victim, read off the lines the server prints by the loaded game's death lines
//     (`Hud::obituaries`, `told_frag`); while it shows, those lines stay out of the notify feed.
//     `hud_fragfeed_lines` (4) and `hud_fragfeed_time` (4 s) size and time it.
//   - `team` (bottom right): a row a teammate: name, place, health and armour, the best weapons'
//     word, the best weapon's rounds (`Hud::team_rows`, which the client writes each frame from
//     the team lines the server sends). `hud_team_self 0` leaves the viewer's own row out.
// Both are placed, sized, faded and hidden by their `hud_fragfeed_*` and `hud_team_*` settings
// like every element; their columns follow the side of the screen they are anchored on.
// `place` (bottom centre, off until asked for) names the place the viewer stands in, by the map's
// own names: "You are in the vault" in an area the map marks, "You are near ra" by its points.
// `watching` and `teamscores` are a watcher's two lines over the middle of the status bar: whose
// eyes with their frags, and the teams' frags; each on until `hud_<id>_show 0`.

// The players this frame, as the viewer knows them: each slot's name and team as the server
// prints them, the viewer's own slot (-1 none) and whether teams play.
void set_roster(Hud& hud, std::span<const std::string> names, std::span<const std::string> teams,
                int me, bool teamplay);
// The name the HUD shows for the roster's `name` (`Hud::shown`), the name itself when the roster
// has none of that name or no short one.
std::string_view shown_name(const Hud& hud, std::string_view name);
// A line the server printed (not chat), at `t` on the HUD's clock: when the loaded game's death
// lines read it as a death, it goes on the frag feed. True when the feed shows it, so the caller
// keeps the line out of the notify feed.
bool told_frag(Hud& hud, std::string_view line, double t);
// Whether the player has the team overlay on (`hud_element team show`): the client fills
// `team_rows` only then.
bool team_overlay_on(const Hud& hud);
// The same for the line that names the place the viewer stands in (`hud_element place show`): the
// client writes `Hud::place` only then.
bool place_line_on(const Hud& hud);
// The chat lines placed by pixels of a game's own 2D drawing (Quake II's scr_chathud_x and _y),
// `scale` screen px each, on frame `f`: `x` from the left; `y` the lines' top from the top, or
// when negative their foot up from the bottom. Returns the player's place (hud_chat_*) it
// replaced, which `restore_chat` puts back after the draw.
ge::hud::ElementPlace place_chat_px(Hud& hud, const ge::hud::Frame& f, double x, double y,
                                    int scale);
void restore_chat(Hud& hud, const ge::hud::ElementPlace& kept);
// The frag feed kept at least `px` down frame `f` (words a caller draws itself in the top left,
// a recording's corner), while it hangs from the top of the screen and from no other element.
// Returns the player's place, which `restore_feed` puts back after the draw.
ge::hud::ElementPlace feed_below(Hud& hud, const ge::hud::Frame& f, float px);
void restore_feed(Hud& hud, const ge::hud::ElementPlace& kept);

// The share of a `height` px screen the classic status bars covered when last drawn (0 with
// hud_sbar 0, another look, or the bars hidden).
float status_lift(const Hud& hud, int height);
// The classic status bar's size when last drawn, screen px a picture pixel (0 with the bar not
// drawn): what the score strip that takes the bar's place is drawn at. Below 0 in a look with no
// such bar, whose figures stand where the strip would lie: none is drawn.
float status_bar_unit(const Hud& hud);

// THE VIEW OVER THE BARS: the lens shift (render/view.hpp's FrameView::shift_y, NDC) that puts
// the view's centre in the middle of what the classic status bars leave, as a view drawn above
// them; the world, its effects and the gun in hand rise together, so a shot leaves the barrel
// where it is drawn at every viewsize. Also raises the crosshair with it (the layout's
// `view_rise`, taken at the layout's next draw). 0 with the bars hidden.
double view_over_bars(Hud& hud, int height);

// cl_sbar_fill's tiles (Hud::sbar_fill): beside the classic status bars drawn last (their rows,
// from the inventory bar's top or the bar's to the screen's foot, the whole width) the art's
// `backtile` tiled from the screen's top left at the bars' own pixel size, nearest sampled. Draws
// nothing when the setting is off for this picture, a bar is see-through (hud_sbar under 1) or not
// shown, or the art has no backtile; true when it drew.
bool draw_bar_fill(ge::ui::DrawList& dl, const Hud& hud, const HudArt& art, int width, int height);

}  // namespace shooters_edge::hud
