// THE HUD AS DATA: a game declares its HUD once as a table of ELEMENTS (its speed, its health
// bar, its wanted stars, its news column), writes each element's CONTENT once a frame, and the
// layout places and draws them with the kit's widgets (hud.hpp). Where an element sits and how
// big it is drawn are the element's PLACE, eight properties a player sets with one command
// (`hud_element`, `add_hud_console`), so a player moves, resizes, hides and fades any element from
// a cfg or the console without the game's code knowing (docs/hud.md).
//
// AN ELEMENT is a widget `Kind`, a default place (one of the nine anchors, an offset as a share
// of the safe area, a scale and an opacity) and the kind's shape (a bar's length, the pips' size,
// the feed's column). Elements that share an anchor STACK in table order (hud.hpp's `Stack`):
// hiding one closes the gap, and an element's own offset moves it alone. Two rules keep the
// centre clear of the corners, each an element's option:
//   - `under_corners`: an element on the top or bottom row's middle anchor that would meet a box
//     of its row's corner stacks drops past both (the taller one's height and a gap), so a narrow
//     screen's air clock goes under the corners' columns instead of over them;
//   - `under`: an element kept at least a gap below another element's box while that one shows.
//
// THE CONTENT is what the game writes once a frame, by the element's index: whether it shows
// now, its words (value, caption, unit), its level (a bar's 0..1, or -1..1 centred), its pips
// (count, lit, blinking off), its colour, and for a feed the feed and the clock. The layout
// never reads the game: a snapshot in, pixels out, so a lab, a test or a replay draws the HUD
// with no game running.
//
// THE PLAYER'S PLACES (`add_hud_console`): one command, `hud_element <id> <property> <value>`,
// where the property is one of
//   show      0 hides it
//   anchor    top_left, top, top_right, left, center, right, bottom_left, bottom, bottom_right
//   x, y      its offset, a share of the safe area's width and height (y down); on a parent, in
//             the parent's drawn units
//   scale     its size, times the frame's scale
//   alpha     its opacity, 0..1
//   parent    an element's id to hang from ("" none), declared before it
//   attach    the point of its own box set on the parent's anchor point
// `hud_element` alone lists the elements, `hud_element <id>` prints one's place. What the player
// sets this way (typed, or from a cfg) is THE PLAYER'S LAYOUT: the config cfg_save writes keeps it
// as `hud_element` lines (a save part, console.hpp), and `hud_save <name>` / `hud_load <name>`
// write and read it alone as a HUD LAYOUT FILE (`huds/<name>.cfg`: `hud_reset`, then the lines).
// A game that moves an element for a mode calls `Layout::set_place` from code, which the config
// never keeps. A line for an element no HUD on this console has is KEPT as written (saved back,
// and applied when a HUD that has it is registered), so one config serves every game of a series.
// For the whole HUD: `hud_scale`, `hud_alpha` and `hud_margin` (reference px from the screen's
// safe edge). `hud_reset [<id> [<property>]]` puts the game's place back.
// The older form, a cvar per property (`hud_<id>_<property>`, `add_hud_cvars`), stays until every
// game has moved to the command.
//
// ge:summary The HUD as data: elements, their places set by hud_element, per-frame content, drawing
// ge:keywords hud layout element elements content place anchor offset scale alpha show cvars
// ge:keywords hud_scale hud_alpha hud_margin hud_reset under-corners stack customizable
// ge:keywords player-layout add_hud_cvars parent attach child picture digits strip ring unit
// ge:keywords snap fit pixel-art status-bar mirror swap-side left-handed fixed_side flush
// ge:keywords hud_element hud_save hud_load hud-layout-file layout-file add_hud_console set_place
// ge:skill ui console
// ge:test tests/hud_layout_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "hud/feed.hpp"
#include "hud/hud.hpp"
#include "hud/instruments.hpp"
#include "hud/pictures.hpp"

namespace ge::hud {

// The widget that draws an element.
enum class Kind : uint8_t {
  readout,  // a value over its caption
  big,      // a big number, its unit, a caption under them
  bar,      // a meter; with a caption, the caption under it
  pips,     // a row of symbols, some lit
  banner,   // a title and a line on a plate
  feed,     // lines that arrive, hold and fade
  picture,  // a picture (pictures.hpp): a panel, an icon, a portrait, a crosshair
  digits,   // a number drawn from a digit sheet, right-aligned in its cells
  strip,    // a row of picture cells: weapons, keys, powerups, counts, frag plates
  ring,     // a meter bent round a centre
  dial,     // a needle gauge, its reading in digits in the face (instruments.hpp)
  wind,     // the felt wind, heading-up, and the weather's mark on the rim
  compass,  // a strip of headings, the current one centred
};

// An anchor's cvar word, and back (nullopt for a word that is none of the nine).
std::string_view anchor_name(Anchor a);
std::optional<Anchor> anchor_from(std::string_view word);

// What the game declares once: an element's id (its cvars' middle word: lower case, digits and
// `_`), kind, default place and shape.
struct ElementSpec {
  std::string_view id;
  Kind kind = Kind::readout;
  Anchor anchor = Anchor::top_left;
  double x = 0, y = 0;  // the offset, a share of the safe area's width and height
  double scale = 1, alpha = 1;
  bool show = true;
  std::string_view help = {};  // what it shows, for its cvars' help
  Meter bar = {};              // kind bar: its length, height, ticks, centred (the fill is content)
  Pips pips = {};              // kind pips: the symbol, its font, size and spacing
  float feed_size = 21;        // kind feed: the type, reference px
  float feed_w = 330;          // kind feed: the column's width at most, reference px
  float feed_share = 1;        // kind feed: and at most this share of the safe area's width
  bool banner_plate = true;    // kind banner: on its soft plate (false: the shadowed text alone)
  Dial dial = {};              // kind dial: its range, knee, red band, ticks, size, settling
  WindGauge wind = {};         // kind wind: its size, the arrow's full length, gale and calm
  Compass compass = {};        // kind compass: its size, span and tick step
  bool under_corners = false;
  std::string_view under = {};  // an element's id
  // PICTURE KINDS (picture, digits, strip): reference px per art pixel, so a 24 px icon at
  // unit 3 is 72 px tall at the reference size. `snap` floors the screen's px per art pixel
  // to a whole number (at least 1) so pixel art stays crisp; `fit` (0: no limit) shrinks the
  // element until it takes at most that share of the safe area's width.
  float unit = 1;
  float fit = 0;
  int digit_cells = 3;  // kind digits: the field's width in cells
  bool snap = false;
  // `fixed_side`: never mirrored (a status bar drawn as Quake drew it). `flush`: an
  // element at a top or bottom anchor drawn against the screen's own edge, past the margin and
  // the insets, so no world shows between it and the edge.
  bool fixed_side = false;
  bool flush = false;
  // A PARENT: an element declared before this one. The child is drawn at the parent's scale
  // times its own, with its `attach` point (its own box's nine points) on the parent's box's
  // `anchor` point, moved by (x, y) in the parent's units (its picture px, or reference px for
  // a printed kind) instead of shares of the safe area; it never stacks. A status bar's pieces
  // are children of its panel: each sits on its spot and each is still moved or hidden alone.
  Anchor attach = Anchor::top_left;
  std::string_view parent = {};
  StripShape strip = {};  // kind strip
  RingShape ring = {};    // kind ring
};

// An element's place's properties (THE PLAYER'S PLACES above), in this order everywhere.
enum class Prop : uint8_t { show, anchor, x, y, scale, alpha, parent, attach };
inline constexpr int kProps = 8;
std::string_view prop_name(Prop p);
std::optional<Prop> prop_from(std::string_view word);

// What the player may change: set by `hud_element` (or bound to the older per-element cvars).
struct ElementPlace {
  bool show = true;
  std::string anchor;
  double x = 0, y = 0, scale = 1, alpha = 1;
  std::string parent, attach;  // the parent's id ("" none) and the attach point's word
};

// What the game writes once a frame.
struct Content {
  bool on = false;  // shown this frame (and the player has not hidden it)
  std::string value, caption, unit;
  float level = 0;
  int count = 0, lit = 0;
  bool blink_off = false;
  ui::Color color{1, 1, 1, 1};
  const Feed* feed = nullptr;
  // The picture kinds' art, which a game may swap (its own pictures or a player's): the picture,
  // the digit sheet (`alt`: its alternate figures), the strip's cells and its counts' face (the
  // style's value face when null), the ring's second-lap colour.
  const ui::Image* image = nullptr;
  const DigitSheet* sheet = nullptr;
  bool alt = false;
  std::vector<Cell> cells;
  const Face* face = nullptr;
  float density = 1;  // the pictures' pixels per art pixel (pictures.hpp)
  // The picture kinds: moved this many art pixels right and down from its place (the player's
  // own nudge, as the crosshair's crosshair_x and crosshair_y).
  float shift_x = 0, shift_y = 0;
  ui::Color over{1, 1, 1, 1};
  double t = 0;  // s, the frame's clock: the feed's, and the dial's needle eases by it
  // The instruments' numbers (instruments.hpp): a dial's value (`value` is its figure), the
  // heading (rad) a wind meter and a compass turn by, the felt and the weather's wind (world,
  // m/s, the way the air blows to), and a compass's marks (must outlive the draw).
  double number = 0;
  double heading = 0;
  double felt_x = 0, felt_z = 0;
  bool weather = false;
  double weather_x = 0, weather_z = 0;
  std::span<const CompassMark> marks;
};

struct Element {
  std::string id, help, parent;
  ElementSpec spec;  // its `id`, `help` and `parent` views point at the strings above; `under`
                     // is cleared
  ElementPlace place;
  ElementPlace game;  // the game's place, from the spec: what a reset puts back
  Content content;
  int under = -1;      // the index of `spec.under`, or -1
  uint8_t player = 0;  // the properties the player set (bit 1 << Prop): what the config keeps
  Needle needle;       // kind dial: where its needle was drawn last
  // Where it was drawn last, for `under`, its children and the edit mode: its box, its scale
  // over the frame's reference size and its unit (screen px per picture pixel, or per reference
  // px for a printed kind).
  ui::Rect drawn;
  float drawn_scale = 1, drawn_unit = 1;
  bool shown = false;
};

class Layout {
 public:
  Layout() = default;
  Layout(const Layout&) = delete;
  Layout& operator=(const Layout&) = delete;
  Layout(Layout&&) noexcept = default;
  Layout& operator=(Layout&&) noexcept = default;

  // Declares an element; returns its index. Every `under` names an element declared before it.
  int add(const ElementSpec& spec);
  int find(std::string_view id) const;  // -1 when none
  size_t size() const { return elements_.size(); }
  Element& operator[](size_t i) { return elements_[i]; }
  const Element& operator[](size_t i) const { return elements_[i]; }
  Content& content(int i) { return elements_[static_cast<size_t>(i)].content; }

  // One property of element `i`'s place set from its words, as `hud_element` reads them: "" when
  // it took, else what is wrong (the value it refused and what it takes), the place unchanged.
  // Clears nothing of `player`: the console's command marks what the player set.
  std::string set_place(int i, Prop p, std::string_view value);
  // A property's value as words (`set_place` reads them back the same), and its game default.
  std::string place_text(int i, Prop p) const;
  std::string default_text(int i, Prop p) const;
  // Element `i`'s place (or one property of it) back to the game's, and no longer the player's.
  void reset_place(int i);
  void reset_place(int i, Prop p);

  // The whole HUD: its scale over the frame's, its opacity, and the margin (reference px) its
  // frame keeps from the screen's safe edge. Bound to hud_scale, hud_alpha, hud_margin.
  double scale = 1, alpha = 1;
  double margin = 20;
  // MIRRORED: the whole HUD swapped to the other side of the screen, every element but the
  // `fixed_side` ones on the other column's anchor, attach point and x, its strips' lines run the
  // other way and its rings reflected (a game binds it to a cvar such as `hud_side`).
  bool mirror = false;
  // THE VIEW'S CENTRE RISEN, px: a 3D view whose lens is shifted up (render/view.hpp's
  // FrameView::shift_y, a view over a status bar) takes the elements anchored at the middle with
  // no parent up with it, so the crosshair stays where the shots go.
  float view_rise = 0;

  // The frame the layout draws in: `style`'s, with this layout's margin and scale.
  Frame frame(int width, int height, const Style& style, Insets insets = {}) const;

  // Every element whose content is on and whose place shows, in table order; returns each box
  // by the element's id, for the layout check.
  std::vector<Placed> draw(ui::DrawList& dl, const Frame& f, const Style& st);

 private:
  std::deque<Element> elements_;  // stable addresses: the cvars are bound into them
};

// Registers the HUD's console on `con` for `layout` (which must outlive `con`): `hud_element`,
// `hud_reset`, `hud_save`, `hud_load`, the whole HUD's cvars and the player's layout as a save
// part. Several layouts may share one console: the commands reach every one. Call once per
// layout, after its last `add`; lines kept for its elements are applied then.
void add_hud_console(console::Console& con, Layout& layout);
// The same, with the older per-element cvars (`hud_<id>_<property>`) bound too; `hud_element`
// then sets those cvars (archived, as `seta` would), and the config keeps them as cvars. Goes
// once every game uses `add_hud_console`.
void add_hud_cvars(console::Console& con, Layout& layout);

}  // namespace ge::hud
