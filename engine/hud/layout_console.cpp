// The HUD's console: `hud_element` and the player's places, `hud_reset`, the HUD layout files
// (`hud_save`, `hud_load`), the whole HUD's cvars and the player's layout as a save part of the
// config (layout.hpp § THE PLAYER'S PLACES).
//
// ge:summary The HUD's console: hud_element, hud_reset, hud_save, hud_load, the layout save part
// ge:keywords hud_element hud_reset hud_save hud_load hud-layout-file save-part add_hud_console
// ge:keywords player-layout kept-lines one-config series hud_scale hud_alpha
// ge:skill ui console
// ge:test tests/hud_layout_test.cpp
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/cfg.hpp"
#include "core/num_text.hpp"
#include "core/safe_path.hpp"
#include "hud/layout.hpp"

namespace ge::hud {

namespace {

// The folder HUD layout files live in, under the config folder.
constexpr std::string_view kLayoutDir = "huds";
constexpr std::string_view kLayoutHeader =
    "// written by hud_save: a HUD layout (hud_load reads it back; exec runs it the same)";

// Every HUD registered on one console (Console::named_block "hud"): the layouts, and the player's
// lines for elements none of them has.
struct Book {
  struct Held {
    Layout* layout = nullptr;
  };
  std::vector<Held> layouts;
  std::map<std::string, std::map<std::string, std::string>> kept;  // id -> property -> value
};

std::shared_ptr<Book> book_of(console::Console& con) {
  std::shared_ptr<void>& slot = con.named_block("hud");
  if (!slot) slot = std::make_shared<Book>();
  return std::static_pointer_cast<Book>(slot);
}

std::string in_quotes(std::string_view v) { return "\"" + std::string(v) + "\""; }

struct Found {
  Book::Held* held = nullptr;
  int i = -1;
};

// Every element called `id`, in every layout.
std::vector<Found> find_all(Book& b, std::string_view id) {
  std::vector<Found> out;
  for (Book::Held& h : b.layouts)
    if (const int i = h.layout->find(id); i >= 0) out.push_back({&h, i});
  return out;
}

// One `hud_element` line, as the config and a layout file keep it.
std::string element_line(std::string_view id, std::string_view prop, std::string_view value) {
  std::string line = "hud_element ";
  line.append(id).append(" ").append(prop).append(" \"").append(value).append("\"\n");
  return line;
}

unsigned bit(Prop p) { return 1u << static_cast<unsigned>(p); }

// `p` of the found element set as the player's: "" or what is wrong.
std::string player_set(const Found& f, Prop p, std::string_view value) {
  Layout& l = *f.held->layout;
  if (std::string bad = l.set_place(f.i, p, value); !bad.empty()) return bad;
  Element& e = l[static_cast<size_t>(f.i)];
  e.player = static_cast<uint8_t>(e.player | bit(p));
  return {};
}

// The player's lines: each property they set of every layout, then the lines kept for elements no
// layout has.
std::string player_lines(const Book& b) {
  std::string out;
  for (const Book::Held& h : b.layouts) {
    for (size_t i = 0; i < h.layout->size(); ++i) {
      const Element& e = (*h.layout)[i];
      const auto keep = [&](Prop pr) {
        if ((e.player & bit(pr)) != 0)
          out += element_line(e.id, prop_name(pr), h.layout->place_text(static_cast<int>(i), pr));
      };
      keep(Prop::parent);  // first: x and y are read in the units it gives them
      for (int p = 0; p < kProps; ++p)
        if (static_cast<Prop>(p) != Prop::parent) keep(static_cast<Prop>(p));
    }
  }
  for (const auto& [id, props] : b.kept)
    for (const auto& [prop, value] : props) out += element_line(id, prop, value);
  return out;
}

// What `hud_element <id>` prints: each property, its value, and the game's when the player's
// differs.
void print_place(console::Console& c, const Found& f) {
  const Layout& l = *f.held->layout;
  const Element& e = l[static_cast<size_t>(f.i)];
  c.print(e.id + (e.help.empty() || e.help == e.id ? "" : ": " + e.help));
  for (int p = 0; p < kProps; ++p) {
    const Prop pr = static_cast<Prop>(p);
    const std::string now = l.place_text(f.i, pr), game = l.default_text(f.i, pr);
    c.print("  " + std::string(prop_name(pr)) + " " + in_quotes(now) +
            (now == game ? "" : " (the game's " + in_quotes(game) + ")"));
  }
}

// A property's number, -1 when the word names none. Held as an int rather than an optional:
// GCC's -O3 flow check calls an optional's byte maybe-uninitialized across the loops below.
int prop_number(std::string_view word) {
  const std::optional<Prop> p = prop_from(word);
  return p ? static_cast<int>(*p) : -1;
}

void element_cmd(console::Console& c, const console::Args& a, Book& b) {
  if (a.size() == 1) {
    for (const Book::Held& h : b.layouts)
      for (size_t i = 0; i < h.layout->size(); ++i) {
        const Element& e = (*h.layout)[i];
        c.print(e.id + (e.help.empty() || e.help == e.id ? "" : ": " + e.help));
      }
    return;
  }
  const std::string& id = a[1];
  const std::vector<Found> found = find_all(b, id);
  const int only = a.size() > 2 ? prop_number(a[2]) : -1;
  if (a.size() > 2 && only < 0) {
    c.error("hud_element: \"" + a[2] + "\" is no property of an element",
            "use show, anchor, x, y, scale, alpha, parent or attach");
    return;
  }
  if (a.size() > 4) {
    c.error("hud_element takes one value", "quote a value with spaces");
    return;
  }
  if (found.empty()) {
    if (a.size() < 4) {
      c.error("hud_element: this HUD has no element \"" + id + "\"",
              "type hud_element to list the elements");
      return;
    }
    // A line for an element of another game's HUD: kept as written, saved back, applied when a
    // HUD that has the element is registered. A file's line is kept quietly; a typed one says so.
    b.kept[id][a[2]] = a[3];
    if (a.where.file.empty())
      c.print("hud_element: no element \"" + id + "\" in this HUD; kept for a HUD that has one");
    return;
  }
  if (only < 0) {
    print_place(c, found.front());
    return;
  }
  if (a.size() == 3) {
    const Found& f = found.front();
    c.print("hud_element " + id + " " + a[2] + " " +
            in_quotes(f.held->layout->place_text(f.i, static_cast<Prop>(only))));
    return;
  }
  for (const Found& f : found)
    if (std::string bad = player_set(f, static_cast<Prop>(only), a[3]); !bad.empty()) {
      std::string what = "hud_element ";
      what.append(id).append(" ").append(a[2]).append(": ").append(bad);
      c.error(what, "type help hud_element");
      return;
    }
}

void reset_cmd(console::Console& c, const console::Args& a, Book& b) {
  const int only = a.size() > 2 ? prop_number(a[2]) : -1;
  if (a.size() > 2 && only < 0) {
    c.error("hud_reset: \"" + a[2] + "\" is no property of an element",
            "use show, anchor, x, y, scale, alpha, parent or attach");
    return;
  }
  const bool one = a.size() > 1;
  if (one && find_all(b, a[1]).empty() && b.kept.count(a[1]) == 0) {
    c.error("hud_reset: no HUD element \"" + a[1] + "\"", "type hud_element to list the elements");
    return;
  }
  for (Book::Held& h : b.layouts)
    for (size_t i = 0; i < h.layout->size(); ++i) {
      Element& e = (*h.layout)[i];
      if (one && e.id != a[1]) continue;
      for (int q = 0; q < kProps; ++q) {
        const Prop pr = static_cast<Prop>(q);
        if (only >= 0 && q != only) continue;
        h.layout->reset_place(static_cast<int>(i), pr);
      }
    }
  if (!one) {
    b.kept.clear();
  } else if (auto k = b.kept.find(a[1]); k != b.kept.end()) {
    if (only >= 0) k->second.erase(std::string(prop_name(static_cast<Prop>(only))));
    if (only < 0 || k->second.empty()) b.kept.erase(k);
  }
}

// huds/<name>.cfg, or empty with a line said when the name leads out of the folder.
std::string layout_path(console::Console& c, const console::Args& a, const char* verb) {
  if (a.size() != 2) {
    c.error(a[0] + " needs a name", "write " + a[0] + " <name>");
    return {};
  }
  std::string path = std::string(kLayoutDir) + "/" + console::cfg_file_name(a[1]);
  if (!core::stays_inside(path)) {
    c.error(
        std::string("couldn't ") + verb + " " + path + ": the name leads out of the game's folders",
        "name a layout without a drive, a leading / or ..");
    return {};
  }
  return path;
}

// Registers the commands (once per console: later layouts join the same book) and binds the
// whole HUD's cvars into `layout`.
void register_layout(console::Console& con, Layout& layout) {
  const std::shared_ptr<Book> book = book_of(con);
  book->layouts.push_back({&layout});
  // The lines kept for this layout's elements, applied now (the player's).
  for (auto k = book->kept.begin(); k != book->kept.end();) {
    if (layout.find(k->first) < 0) {
      ++k;
      continue;
    }
    for (const auto& [prop, value] : k->second)
      if (const std::optional<Prop> p = prop_from(prop))
        player_set({&book->layouts.back(), layout.find(k->first)}, *p, value);
    k = book->kept.erase(k);
  }
  console::Cvars& cv = con.cvars();
  const auto text = [](double v) { return core::num::to_string(v); };
  cv.bind({.name = "hud_scale",
           .fallback = "1",
           .flags = console::kArchive,
           .help = "The whole HUD's size, times the frame's.",
           .min = 0.25,
           .max = 4,
           .values = "0.25..4: that many times the frame's size (1 the default)",
           .related = "hud_alpha hud_margin hud_scores_scale"},
          &layout.scale);
  cv.bind({.name = "hud_alpha",
           .fallback = "1",
           .flags = console::kArchive,
           .help = "How opaque the whole HUD is.",
           .min = 0,
           .max = 1,
           .values = "0: unseen; 0..1: that opacity; 1: solid (the default)",
           .related = "hud_scale hud_style"},
          &layout.alpha);
  const std::string margin = text(layout.margin);
  cv.bind({.name = "hud_margin",
           .fallback = margin,
           .flags = console::kArchive,
           .help = "The pixels at the reference size between the screen's safe edge and the HUD.",
           .min = 0,
           .max = 200,
           .values = "0..200: that many pixels",
           .related = "hud_scale"},
          &layout.margin);
  Book* b = book.get();
  con.add_command(
      "hud_element",
      "hud_element [<id> [<property> [<value>]]]: Lists the HUD's elements, prints one's place, or "
      "sets one property of it: show, anchor, x, y, scale, alpha, parent or attach. What you set "
      "is kept in your config.",
      [book](console::Console& c, const console::Args& a) { element_cmd(c, a, *book); });
  con.set_command_values(
      "hud_element",
      "show: 0 hidden, 1 shown; anchor: where it hangs, one of the nine points (top_left, top, "
      "top_right, left, center, right, bottom_left, bottom, bottom_right); x: -1..1, a share of "
      "the "
      "width (on a parent, its units); y: -1..1, a share of the height, positive downwards; "
      "scale: 0.25..4 times the HUD's size; alpha: 0..1 its opacity; parent: an element's id it "
      "hangs from, \"\" none; attach: the point of its own box set on the parent's");
  con.set_command_related("hud_element", "hud_reset hud_save hud_load hud_scale");
  con.add_command(
      "hud_reset",
      "hud_reset [<id> [<property>]]: Puts one property of a HUD element, one element, or the "
      "whole HUD back in the game's place.",
      [book](console::Console& c, const console::Args& a) { reset_cmd(c, a, *book); });
  con.set_command_related("hud_reset", "hud_element hud_style");
  con.add_command("hud_save",
                  "hud_save <name>: Writes your HUD layout alone to huds/<name>.cfg, to load again "
                  "or to share.",
                  [book](console::Console& c, const console::Args& a) {
                    const std::string path = layout_path(c, a, "write");
                    if (path.empty()) return;
                    const std::string body =
                        std::string(kLayoutHeader) + "\nhud_reset\n" + player_lines(*book);
                    if (!c.write_file(path, body)) {
                      c.error("couldn't write " + path, "check the folder exists and is writable");
                      return;
                    }
                    c.print("wrote " + path);
                  });
  con.set_command_related("hud_save", "hud_load hud_element");
  con.add_command("hud_load",
                  "hud_load <name>: Puts the HUD back in the game's place, then reads the layout "
                  "huds/<name>.cfg.",
                  [](console::Console& c, const console::Args& a) {
                    const std::string path = layout_path(c, a, "read");
                    if (path.empty()) return;
                    std::string file_text;
                    if (!c.read_file(path, file_text)) {
                      c.error("no HUD layout " + path, "write one with hud_save " + a[1]);
                      return;
                    }
                    c.exec_file(path, a.source);
                  });
  con.set_command_related("hud_load", "hud_save hud_element");
  con.add_save_part("hud", [b] { return player_lines(*b); });
}

}  // namespace

void add_hud_console(console::Console& con, Layout& layout) { register_layout(con, layout); }

}  // namespace ge::hud
