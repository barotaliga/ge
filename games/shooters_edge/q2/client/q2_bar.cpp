// Quake II's status bar in the window (q2_bar.hpp).
//
// ge:summary Quake II's status bar drawn in the window from its program and the game's pictures
// ge:keywords q2 status-bar draw_q2_bar run_q2_bar
// ge:skill ui shooter
// ge:test tests/shooters_edge_q2_screen_test.cpp
#include "shooters_edge/q2/client/q2_bar.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <span>
#include <string>
#include <utility>

#include "assets/pcx.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"

namespace shooters_edge::client {

namespace {

// scr_draw2d 0: no 2D drawn (screen_2d.hpp; the defaults draw it).
bool hidden_2d(const Q2Bar& bar) { return bar.shared_2d != nullptr && bar.shared_2d->draw2d == 0; }

constexpr int kNetTroubleMoves = 128;  // moves unanswered before the `net` picture shows

constexpr int kClear = 255;  // the pictures' see-through colour

// gl_gamma_scale_pics: each colour of `image` raised to `gamma` (its sRGB value 0..1), as the
// world's brightness grades the 3D picture; 1 leaves it.
void gamma_picture(ge::ui::Image& image, double gamma) {
  if (gamma == 1 || gamma <= 0) return;
  uint8_t table[256];
  for (int v = 0; v < 256; v++)
    table[v] = static_cast<uint8_t>(std::lround(255 * std::pow(v / 255.0, gamma)));
  for (size_t i = 0; i + 3 < image.rgba.size(); i += 4)
    for (size_t c = 0; c < 3; c++) image.rgba[i + c] = table[image.rgba[i + c]];
}

const BarPicture* picture(Q2Bar& bar, const std::string& path) {
  auto it = bar.pictures.find(path);
  if (it == bar.pictures.end()) {
    BarPicture out;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes =
        bar.files != nullptr ? find_file(*bar.files, path, store) : std::span<const uint8_t>();
    ge::assets::IndexedImage img;
    std::string why;
    if (!bytes.empty() && ge::assets::decode_pcx(bytes, path, &img, &why) && !img.palette.empty()) {
      out.palette.assign(img.palette.begin(), img.palette.end());
      out.image.width = img.width;
      out.image.height = img.height;
      out.image.rgba = ge::assets::pcx_rgba(img);
      for (size_t i = 0; i < img.indices.size(); i++)
        if (img.indices[i] == kClear) out.image.rgba[i * 4 + 3] = 0;
      // Its enhanced copy, by the cache's name for it (the path without ".pcx").
      ge::assets::Image big;
      const std::string name = path.ends_with(".pcx") ? path.substr(0, path.size() - 4) : path;
      if (const uint32_t k =
              ge::classic::cached_picture(bar.cache, name, static_cast<uint32_t>(img.width),
                                          static_cast<uint32_t>(img.height), &big);
          k > 1) {
        out.image.width = big.width;
        out.image.height = big.height;
        out.image.rgba = std::move(big.rgba);
        out.k = static_cast<int>(k);
      }
      gamma_picture(out.image, bar.pics_gamma);
    }
    it = bar.pictures.emplace(path, std::move(out)).first;
  }
  return it->second.image.empty() ? nullptr : &it->second;
}

constexpr int kInventoryRows = 17;

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// The first key bound exactly to `use <name>`, compared without case; "" none.
std::string hotkey(const std::map<std::string, std::string>* binds, std::string_view name) {
  if (binds == nullptr) return {};
  const std::string want = "use " + lower(name);
  for (const auto& [key, command] : *binds)
    if (lower(command) == want) return key;
  return {};
}

std::string right(std::string text, size_t width) {
  if (text.size() > width) text.resize(width);
  return std::string(width - text.size(), ' ') + text;
}

void add_text(std::vector<hud::LayoutOp>& ops, int x, int y, std::string text, bool alt) {
  hud::LayoutOp op;
  op.kind = hud::LayoutOp::Kind::text;
  op.x = x;
  op.y = y;
  op.text = std::move(text);
  op.alt = alt;
  ops.push_back(std::move(op));
}

// The inventory screen (q2_bar.hpp) into `ops`, on a `w` x `h` screen.
void inventory(const Q2Bar& bar, const server::RulesWorld& world, int slot, int selected, int w,
               int h, std::vector<hud::LayoutOp>& ops) {
  const std::vector<int16_t>& counts = world.clients[slot].inventory;
  std::vector<int> held;
  for (size_t n = 1; n < counts.size(); n++)
    if (counts[n] != 0) held.push_back(static_cast<int>(n));
  int at = -1;
  for (size_t i = 0; i < held.size(); i++)
    if (held[i] == selected) at = static_cast<int>(i);
  int top = std::max(at, 0) - kInventoryRows / 2;
  if (static_cast<int>(held.size()) >= kInventoryRows)
    top = std::min(top, static_cast<int>(held.size()) - kInventoryRows);
  top = std::max(top, 0);
  const int ox = (w - 256) / 2, oy = (h - 240) / 2;
  hud::LayoutOp pic;
  pic.name = "inventory";
  pic.x = ox;
  pic.y = oy + 8;
  ops.push_back(std::move(pic));
  add_text(ops, ox + 24, oy + 24, "hotkey ### item", false);
  add_text(ops, ox + 24, oy + 32, "------ --- ----", false);
  int y = oy + 40;
  for (int i = top; i < static_cast<int>(held.size()) && i < top + kInventoryRows; i++, y += 8) {
    const int n = held[static_cast<size_t>(i)];
    std::string scratch;
    const std::string name(q2_world_string(world, 1056 + n, scratch));
    std::string row = right(hotkey(bar.binds, name), 6) + " " +
                      right(std::to_string(counts[static_cast<size_t>(n)]), 3) + " " + name;
    const bool chosen = n == selected;
    if (chosen && (static_cast<int64_t>(bar.now * 10) & 1) != 0)
      add_text(ops, ox + 16, y, std::string(1, '\x0f'), false);
    add_text(ops, ox + 24, y, std::move(row), !chosen);
  }
}

struct Strings {
  const server::RulesWorld& world;
  mutable std::string scratch;
};

// The lag graph (scr_lag_draw) at its corner of the bar's screen, or, while 128 or more moves are
// unanswered, the pack's `net` picture there, shown 768 ms of every 1024.
bool draw_lag(ge::ui::DrawList& dl, Q2Bar& bar, float f, float alpha) {
  const Q2Screen* s = bar.screen;
  if (s == nullptr || hidden_2d(bar) || bar.lag == nullptr || f <= 0) return false;
  const int k = static_cast<int>(f);
  const int whole_w = bar.width / k, whole_h = bar.height / k;  // the smaller screen's, whole px
  const auto w = static_cast<float>(whole_w), h = static_cast<float>(whole_h);
  constexpr auto kSide = static_cast<float>(ge::hud::kLagColumns);
  const float x =
      s->lag_x < 0 ? w + static_cast<float>(s->lag_x) - kSide + 1 : static_cast<float>(s->lag_x);
  const float y =
      s->lag_y < 0 ? h + static_cast<float>(s->lag_y) - kSide + 1 : static_cast<float>(s->lag_y);
  bool drew = false;
  if (s->lag_draw > 0) {
    ge::hud::LagGraphLook look;
    look.min_ms = static_cast<float>(s->lag_min);
    look.max_ms = static_cast<float>(s->lag_max);
    look.box = s->lag_draw > 1;
    look.alpha = alpha;
    ge::hud::draw_lag_graph(dl, *bar.lag, {x * f, y * f, kSide * f, kSide * f}, look);
    drew = true;
  }
  const auto ms = static_cast<int64_t>(bar.now * 1000);
  if (bar.unanswered >= kNetTroubleMoves && (ms & 1023) < 768) {
    if (const BarPicture* img = picture(bar, "pics/net.pcx")) {
      ge::ui::Box b;
      b.rect = {x * f, y * f, img->width() * f, img->height() * f};
      b.image = &img->image;
      b.uv = {0, 0, static_cast<float>(img->image.width), static_cast<float>(img->image.height)};
      b.nearest = img->k == 1;
      b.feather = 0;
      b.opacity = alpha;
      dl.box(b);
      drew = true;
    }
  }
  return drew;
}

}  // namespace

std::string_view q2_world_string(const server::RulesWorld& w, int index, std::string& scratch) {
  const auto in = [](const std::vector<std::string>& list, int n) -> std::string_view {
    return n > 0 && n < static_cast<int>(list.size()) ? std::string_view(list[size_t(n)])
                                                      : std::string_view();
  };
  if (index >= hud::kLayoutImages && index < hud::kLayoutImages + 256)
    return in(w.images, index - hud::kLayoutImages);
  if (index >= 1056 && index < 1056 + 256) return in(w.item_names, index - 1056);
  if (index >= hud::kLayoutSkins && index < hud::kLayoutSkins + ge::shooter::kMaxClients) {
    const server::WorldClient& c = w.clients[index - hud::kLayoutSkins];
    if (!c.active) return {};
    scratch = c.name + "\\male/grunt";
    return scratch;
  }
  return {};
}

bool q2_world_of(const DemoState& ds, server::RulesWorld& out) {
  if (ds.format != DemoFormat::q2 || ds.status_bar.empty()) return false;
  if (ds.player < 0 || ds.player >= ge::shooter::kMaxClients) return false;
  out.status_bar = ds.status_bar;
  out.images = ds.images;
  out.item_names = ds.item_names;
  for (int i = 0; i < ge::shooter::kMaxClients; i++) {
    server::WorldClient& c = out.clients[i];
    c.name = ds.names[static_cast<size_t>(i)];
    c.active = !c.name.empty() || i == ds.player;
  }
  server::WorldClient& me = out.clients[ds.player];
  std::copy(ds.q2_stats.begin(), ds.q2_stats.end(), std::begin(me.numbers.stats));
  me.layout = ds.layout;
  me.inventory = ds.inventory;
  return true;
}

void draw_q2_hit_marker(ge::ui::DrawList& dl, Q2Bar& bar, int64_t hits, int width, int height) {
  if (hits > bar.hits_seen) bar.hit_at = bar.now;  // a new hit: the fade starts over
  bar.hits_seen = hits;                            // (fewer: a new recording or a seek back)
  const float alpha =
      bar.fx != nullptr ? ge::classic::q2_hit_marker_alpha(*bar.fx, bar.now - bar.hit_at) : 0;
  if (alpha <= 0 || hidden_2d(bar)) return;
  const BarPicture* mark = picture(bar, hud::layout_picture_path("marker"));
  if (mark == nullptr) return;  // the pack has no marker picture: none drawn
  const auto u = static_cast<float>(q2_bar_scale(bar, width, height));
  ge::ui::Box b;
  b.fill = ge::ui::solid({1, 0, 0, alpha});
  b.rect = {(static_cast<float>(width) - mark->width() * u) / 2,
            (static_cast<float>(height) - mark->height() * u) / 2, mark->width() * u,
            mark->height() * u};
  b.image = &mark->image;
  b.nearest = mark->k == 1;
  b.feather = 0;
  dl.box(b);
}

void add_q2_turtle(Q2Bar& bar, uint8_t trouble, int width, int height) {
  const int turtle = bar.screen != nullptr ? bar.screen->turtle : 1;
  if (turtle <= 0 || trouble == 0 || hidden_2d(bar)) return;
  const int scale = q2_bar_scale(bar, width, height);
  int y = height / scale - 11 * 8;  // one word a line, eleven lines over the bottom
  // In the game's order. The words for packets lost each way and a move re-run come only with
  // the newer protocols' frame bits, and an entity base can't be overwritten here (every frame
  // keeps its own), so those never show.
  const std::pair<uint8_t, const char*> words[] = {{kQ2FrameSuppressed, "SUPPRESSED"},
                                                   {kQ2FrameBad, "BADFRAME"},
                                                   {kQ2FrameOld, "OLDFRAME"},
                                                   {kQ2FrameNoDelta, "NODELTA"}};
  for (const auto& [bit, word] : words) {
    if ((trouble & bit) == 0 || (bit == kQ2FrameSuppressed && turtle < 2)) continue;
    add_text(bar.ops, 8, y, word, true);  // one letter in
    y += 8;
  }
}

bool draw_recorded_q2_bar(ge::ui::DrawList& dl, Q2Bar& bar, const DemoState& ds, int width,
                          int height, std::string_view centre,
                          const ge::hud::CrosshairSettings* crosshair) {
  if (!bar.recorded) bar.recorded = std::make_shared<server::RulesWorld>();
  if (!q2_world_of(ds, *bar.recorded)) return false;
  run_q2_bar(bar, *bar.recorded, ds.player, ds.frames, width, height);
  if (crosshair != nullptr)
    draw_q2_crosshair(dl, bar, *crosshair, width, height, ds.stats[kStatHealth]);
  add_q2_turtle(bar, ds.q2_trouble, width, height);
  add_q2_screen(bar, 0, centre, width, height);
  draw_q2_bar(dl, bar, q2_bar_scale(bar, width, height));
  draw_q2_hit_marker(dl, bar, ds.hits, width, height);
  return true;
}

void q2_bar_net(Q2Bar& bar, const ge::hud::NetHistory* lag, int unanswered, double now) {
  bar.lag = lag;
  bar.unanswered = unanswered;
  bar.now = now;
}

int q2_bar_scale(const Q2Bar& bar, int width, int height) {
  return screen_scale(width, height, bar.screen != nullptr ? bar.screen->scale : 0);
}

namespace {

// A console command's look at the world, now that a frame has it.
void answer(ge::console::Console& c, const std::vector<std::string>& a,
            const server::RulesWorld& world, int slot, const hud::LayoutInput& in) {
  const std::string& word = a[0];
  const server::WorldClient& me = world.clients[slot];
  // A name made a file's under `folder`: no folder of its own, `.txt` added.
  const auto file_of = [](std::string_view folder, std::string name) {
    for (char& ch : name)
      if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-' && ch != '.')
        ch = '_';
    if (!name.ends_with(".txt")) name += ".txt";
    return std::string(folder) + "/" + name;
  };
  if (word == "dumpclients") {
    for (int i = 0; i < ge::shooter::kMaxClients; i++) {
      const std::string& name = world.clients[i].name;
      if (name.empty()) continue;
      char num[8];
      std::snprintf(num, sizeof num, "%3d", i);
      c.print(std::string(num) + ": " + name);
    }
    return;
  }
  if (word == "dumpstatusbar" || word == "dumplayout") {
    const bool status = word == "dumpstatusbar";
    const std::string& program = status ? world.status_bar : me.layout;
    if (program.empty()) {
      c.print(status ? "No status bar to dump." : "No layout to dump.");
      return;
    }
    const std::string file = file_of("layouts", a[1]);
    if (c.write_file(file, program))
      c.print(std::string("Dumped ") + (status ? "status bar" : "layout") + " program to " + file +
              ".");
    else
      c.print("Error writing " + file);
    return;
  }
  // aashot and aadump: the bar and the layout up, as letters.
  const std::vector<std::string> rows =
      hud::layout_text(in, (in.stats[13] & 1) != 0 ? std::string_view(me.layout) : "");
  if (word == "aadump") {
    for (const std::string& r : rows) c.print(r);
    return;
  }
  std::string file;
  if (a.size() > 1) {
    file = file_of("scoreshots", a[1]);
  } else {
    std::string text;
    for (int n = 0; n < 1000 && file.empty(); n++) {
      char name[32];
      std::snprintf(name, sizeof name, "scoreshots/quake%03d.txt", n);
      if (!c.read_file(name, text)) file = name;
    }
    if (file.empty()) {
      c.print("All scoreshot slots are full.");
      return;
    }
  }
  std::string text;
  for (const std::string& r : rows) text += r + "\n";
  if (c.write_file(file, text))
    c.print("Wrote " + file + ".");
  else
    c.print("Error writing " + file);
}

}  // namespace

void add_q2_bar_commands(ge::console::Console& con, Q2Bar& bar) {
  const auto ask = [&bar](ge::console::Console& c, const ge::console::Args& a) {
    if (bar.ops.empty()) {  // no Quake II bar ran last frame: no level up
      c.print(a[0] == "aashot" || a[0] == "aadump" ? "Must be in a level."
                                                   : "Must be in a level to dump.");
      return;
    }
    bar.asked.push_back(a.words);
    bar.asked_by = &c;
  };
  con.add_command("dumpclients", "dumpclients: Lists each player's slot and name.", ask);
  con.set_command_related("dumpclients", "dumplayout dumpstatusbar");
  for (const char* word : {"dumpstatusbar", "dumplayout"})
    con.add_command(word,
                    std::string(word) + " <file>: Writes the " +
                        (std::string_view(word) == "dumplayout" ? "program of the layout on screen"
                                                                : "status bar's program") +
                        " to layouts/<file>.txt.",
                    [ask](ge::console::Console& c, const ge::console::Args& a) {
                      if (a.size() != 2) {
                        c.print("Usage: " + a[0] + " <filename>");
                        return;
                      }
                      ask(c, a);
                    });
  con.add_command(
      "aashot",
      "aashot [name]: Writes the status bar and the scores as text to scoreshots/<name>.txt.", ask);
  con.set_command_related("aashot", "aadump screenshot");
  con.add_command("aadump", "aadump: Prints the status bar and the scores as text in the console.",
                  ask);
  con.set_command_related("aadump", "aashot");
  const auto items = [&bar] {
    std::vector<std::string> out;
    for (const std::string& name : bar.item_names)
      if (!name.empty() && std::ranges::find(out, name) == out.end()) out.push_back(name);
    std::ranges::sort(out);
    return out;
  };
  for (const char* word : {"use", "drop", "give"}) con.set_arg_values(word, items);
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {{"dumplayout", "dumpstatusbar"},
                                                              {"dumpstatusbar", "dumplayout"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

void run_q2_bar(Q2Bar& bar, const server::RulesWorld& world, int slot, int64_t frame, int width,
                int height) {
  bar.ops.clear();
  bar.width = width;
  bar.height = height;
  bar.layout_up = false;
  if (bar.item_names != world.item_names) bar.item_names = world.item_names;
  if (world.status_bar.empty() || slot < 0 || slot >= ge::shooter::kMaxClients) return;
  // scr_draw2d: 0 none of it; 1 no status bar; 3 no layouts (the scoreboard, the help computer).
  const int draw2d = bar.shared_2d != nullptr ? bar.shared_2d->draw2d : 2;
  if (draw2d == 0) return;
  const int scale = q2_bar_scale(bar, width, height);
  Strings strings{world, {}};
  hud::LayoutInput in;
  in.program = world.status_bar;
  in.stats = std::span<const int16_t>(world.clients[slot].numbers.stats, hud::kLayoutStats);
  in.width = width / scale;
  in.height = height / scale;
  in.frame = frame;
  in.self = slot;
  if (bar.cross) {
    in.scope_scale = static_cast<float>(bar.cross->size);
    in.scope_x = static_cast<int>(bar.cross->offset[0]);
    in.scope_y = static_cast<int>(bar.cross->offset[1]);
  }
  in.ctx = &strings;
  in.string = [](const void* ctx, int index) {
    const auto& s = *static_cast<const Strings*>(ctx);
    return q2_world_string(s.world, index, s.scratch);
  };
  if (draw2d != 1) hud::run_layout(in, bar.ops);  // its text copied out of the strings as read
  if (bar.asked_by != nullptr) {
    ge::console::Console& c = *std::exchange(bar.asked_by, nullptr);
    for (const std::vector<std::string>& a : std::exchange(bar.asked, {}))
      answer(c, a, world, slot, in);
  }
  const server::WorldClient& me = world.clients[slot];
  bar.layout_up = (in.stats[13] & 3) != 0;
  const bool shown = (in.stats[13] & 1) != 0 || bar.f1 == 2;  // F1 in a recording: the last one
  if (shown && !me.layout.empty() && (draw2d != 3 || bar.f1 != 0)) {
    std::vector<hud::LayoutOp> over;  // the screen the rules sent him, over the bar
    in.program = me.layout;
    hud::run_layout(in, over);
    for (hud::LayoutOp& op : over) bar.ops.push_back(std::move(op));
  }
  if ((in.stats[13] & 2) != 0 && !me.inventory.empty())
    inventory(bar, world, slot, in.stats[12], in.width, in.height, bar.ops);
}

void add_q2_screen(Q2Bar& bar, int crosshair, std::string_view centre, int width, int height) {
  if (hidden_2d(bar)) return;
  const int scale = q2_bar_scale(bar, width, height);
  const int w = width / scale, h = height / scale;
  if (crosshair >= 1 && crosshair <= 3) {
    hud::LayoutOp op;
    op.name = "ch" + std::to_string(crosshair);
    if (const BarPicture* img = picture(bar, hud::layout_picture_path(op.name))) {
      op.x = (w - static_cast<int>(img->width())) / 2;
      op.y = (h - static_cast<int>(img->height())) / 2;
      bar.ops.insert(bar.ops.begin(), std::move(op));  // under the bar
    }
  }
  if (centre.empty()) return;
  std::vector<std::string_view> lines;
  for (size_t at = 0; at <= centre.size();) {
    const size_t end = std::min(centre.find('\n', at), centre.size());
    lines.push_back(centre.substr(at, end - at));
    at = end + 1;
  }
  int y = lines.size() <= 4 ? h * 35 / 100 : 48;
  for (const std::string_view line : lines) {
    hud::LayoutOp op;
    op.kind = hud::LayoutOp::Kind::text;
    op.text = std::string(line.substr(0, std::min<size_t>(line.size(), 40)));
    op.x = (w - 8 * static_cast<int>(op.text.size())) / 2;
    op.y = y;
    bar.ops.push_back(std::move(op));
    y += 8;
  }
}

void draw_q2_crosshair(ge::ui::DrawList& dl, Q2Bar& bar, const ge::hud::CrosshairSettings& s,
                       int width, int height, int health) {
  bar.cross = s;  // the next layout's scope follows the same settings
  // Quake II's own `crosshair` numbers its pictures (client/cvar_layers.hpp); Quake's
  // over Quake II's bar (remix) takes its first picture as the game's own mark.
  const int32_t number = s.pictures ? std::max(s.mark, 1) : 1;
  const BarPicture* own =
      picture(bar, hud::layout_picture_path("ch" + std::to_string(std::min(number, 3))));
  static const ge::ui::Image kNone;
  bool shown = false;
  const ge::ui::Image& image = !bar.remix_crosshair.empty() ? bar.remix_crosshair.mark(number)
                               : own != nullptr             ? own->image
                                                            : kNone;
  const float density = !bar.remix_crosshair.empty() ? bar.remix_crosshair.density
                        : own != nullptr             ? static_cast<float>(own->k)
                                                     : 1;
  const ge::hud::Picture p = ge::hud::crosshair_picture(
      s, image, density,
      own != nullptr ? std::span<const uint8_t>(own->palette) : std::span<const uint8_t>(), &shown,
      health);
  if (!shown || hidden_2d(bar)) return;
  const auto u = static_cast<float>(q2_bar_scale(bar, width, height));
  const ge::hud::Size z = ge::hud::measure(p, u);
  const float x = (static_cast<float>(width) - z.w) / 2 + static_cast<float>(s.offset[0]) * u;
  const float y = (static_cast<float>(height) - z.h) / 2 + static_cast<float>(s.offset[1]) * u;
  ge::hud::draw(dl, p, {x, y, z.w, z.h}, u);
}

namespace {

// The letters' picture scr_font names (pics/<name>, .pcx added when it has none); one that is not
// in the packs is said once and the setting set back to conchars.
const BarPicture* font_picture(Q2Bar& bar) {
  const std::string name = bar.screen != nullptr ? bar.screen->font : "conchars";
  if (name != "conchars") {
    const std::string path =
        "pics/" + name + (name.find('.') == std::string::npos ? ".pcx" : std::string());
    if (const BarPicture* p = picture(bar, path)) return p;
    if (bar.console != nullptr) {
      bar.console->print("Couldn't load " + path + ": not found");
      bar.console->cvars().set("scr_font", "conchars", ge::console::Source::local);
    }
  }
  return picture(bar, "pics/conchars.pcx");
}

// viewsize under 100: the border round the smaller view (screen_2d.hpp's `view_rect`)
// tiled with pics/backtile, a tile its own size in the window's pixels from the top left.
bool draw_tile_clear(ge::ui::DrawList& dl, Q2Bar& bar) {
  const int size = bar.screen != nullptr ? bar.screen->viewsize : 100;
  if (size >= 100 || bar.width <= 0 || bar.height <= 0) return false;
  const BarPicture* tile = picture(bar, "pics/backtile.pcx");
  if (tile == nullptr || tile->width() <= 0 || tile->height() <= 0) return false;
  const ViewRect r = view_rect(bar.width, bar.height, size);
  const float tw = tile->width(), th = tile->height();
  const float sx = static_cast<float>(tile->image.width) / tw;
  const float sy = static_cast<float>(tile->image.height) / th;
  const auto fill = [&](float x0, float y0, float x1, float y1) {
    const auto rows = static_cast<int>(std::ceil(y1 / th)),
               cols = static_cast<int>(std::ceil(x1 / tw));
    for (auto j = static_cast<int>(std::floor(y0 / th)); j < rows; ++j)
      for (auto i = static_cast<int>(std::floor(x0 / tw)); i < cols; ++i) {
        const float tx = static_cast<float>(i) * tw, ty = static_cast<float>(j) * th;
        const float ax = std::max(tx, x0), ay = std::max(ty, y0);
        const float bx = std::min(tx + tw, x1), by = std::min(ty + th, y1);
        if (bx <= ax || by <= ay) continue;
        ge::ui::Box b;
        b.fill = ge::ui::solid({1, 1, 1, 1});
        b.rect = {ax, ay, bx - ax, by - ay};
        b.image = &tile->image;
        b.uv = {(ax - tx) * sx, (ay - ty) * sy, (bx - ax) * sx, (by - ay) * sy};
        b.nearest = tile->k == 1;
        b.feather = 0;
        dl.box(b);
      }
  };
  const auto W = static_cast<float>(bar.width), H = static_cast<float>(bar.height);
  const auto x = static_cast<float>(r.x), y = static_cast<float>(r.y);
  const auto x1 = static_cast<float>(r.x + r.w), y1 = static_cast<float>(r.y + r.h);
  fill(0, 0, W, y);    // above
  fill(0, y1, W, H);   // below
  fill(0, y, x, y1);   // left
  fill(x1, y, W, y1);  // right
  return true;
}

// The graph along the bottom of the bar's screen (scr_timegraph, scr_debuggraph; screen_2d.hpp).
bool draw_graph(ge::ui::DrawList& dl, Q2Bar& bar, float f, float alpha) {
  return draw_screen_graph(dl, bar.graph, bar.shared_2d, bar.now, bar.width, bar.height,
                           static_cast<int>(f), alpha);
}

}  // namespace

const ge::ui::Image* q2_font_image(Q2Bar& bar) {
  const BarPicture* p = font_picture(bar);
  return p != nullptr ? &p->image : nullptr;
}

bool draw_q2_bar(ge::ui::DrawList& dl, Q2Bar& bar, int scale) {
  const auto f = static_cast<float>(scale);
  // gl_gamma_scale_pics: the pictures read again when the brightness laid on them changes.
  const double gamma =
      bar.screen != nullptr && bar.screen->gamma_pics && bar.gamma != nullptr ? *bar.gamma : 1;
  if (gamma != bar.pics_gamma) {
    bar.pictures.clear();
    bar.pics_gamma = gamma;
  }
  // gl_bilerp_pics: 0 every picture sharp, 1 the large ones smoothed (the icons and digits under
  // 64 x 64 kept sharp), 2 all of them.
  const int bilerp = bar.screen != nullptr ? bar.screen->bilerp_pics : 0;
  const auto smooth_picture = [bilerp](const BarPicture& img) {
    return bilerp >= 2 || (bilerp == 1 && (img.width() >= 64 || img.height() >= 64));
  };
  const float alpha =
      bar.screen != nullptr ? static_cast<float>(std::clamp(bar.screen->alpha, 0.0, 1.0)) : 1;
  bool drew = draw_tile_clear(dl, bar);
  drew = draw_lag(dl, bar, f, alpha) || drew;
  drew = draw_graph(dl, bar, f, alpha) || drew;
  // gl_fontshadow: each letter drawn first in black that many units down and right; and
  // gl_bilerp_chars: the letters smoothed.
  const int shadow = bar.screen != nullptr ? bar.screen->font_shadow : 0;
  const bool smooth_chars = bar.screen != nullptr && bar.screen->bilerp_chars;
  const auto box = [&](const BarPicture* img, float x, float y, float w, float h, ge::ui::Rect uv,
                       const uint8_t rgba[4], bool smooth = false) {
    ge::ui::Box b;
    b.fill =
        ge::ui::solid({rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, rgba[3] / 255.0f});
    b.rect = {x * f, y * f, w * f, h * f};
    b.image = &img->image;
    b.uv = uv;
    b.nearest = img->k == 1 && !smooth;
    b.feather = 0;
    b.opacity = alpha;
    dl.box(b);
    drew = true;
  };
  const BarPicture* glyphs = nullptr;
  for (const hud::LayoutOp& op : bar.ops) {
    if (op.kind == hud::LayoutOp::Kind::fill) {  // solid, whatever the HUD's alpha
      ge::ui::Box b;
      b.fill = ge::ui::solid(
          {op.rgba[0] / 255.0f, op.rgba[1] / 255.0f, op.rgba[2] / 255.0f, op.rgba[3] / 255.0f});
      b.rect = {static_cast<float>(op.x) * f, static_cast<float>(op.y) * f,
                static_cast<float>(op.w) * f, static_cast<float>(op.h) * f};
      b.feather = 0;
      dl.box(b);
      drew = true;
      continue;
    }
    if (op.kind == hud::LayoutOp::Kind::picture) {
      const BarPicture* img = picture(bar, hud::layout_picture_path(op.name));
      if (img == nullptr && !op.fallback.empty())
        img = picture(bar, hud::layout_picture_path(op.fallback));
      if (img == nullptr) continue;
      box(img, static_cast<float>(op.x), static_cast<float>(op.y),
          op.w > 0 ? static_cast<float>(op.w) : img->width(),
          op.h > 0 ? static_cast<float>(op.h) : img->height(),
          {0, 0, static_cast<float>(img->image.width), static_cast<float>(img->image.height)},
          op.rgba, smooth_picture(*img));
      continue;
    }
    if (glyphs == nullptr) glyphs = font_picture(bar);
    if (glyphs == nullptr) return drew;
    const float cell = static_cast<float>(glyphs->image.width) / 16;
    for (size_t i = 0; i < op.text.size(); i++) {
      auto code = static_cast<uint8_t>(op.text[i]);
      if (op.alt) code = static_cast<uint8_t>(code | 0x80);
      if ((code & 0x7F) == ' ') continue;
      const float x = static_cast<float>(op.x) + 8 * static_cast<float>(i);
      if (op.y <= -8) continue;
      const ge::ui::Rect uv{static_cast<float>(code & 15) * cell,
                            static_cast<float>(code >> 4) * cell, cell, cell};
      if (shadow > 0) {
        static constexpr uint8_t kBlack[4] = {0, 0, 0, 255};
        box(glyphs, x + static_cast<float>(shadow), static_cast<float>(op.y + shadow), 8, 8, uv,
            kBlack, smooth_chars);
      }
      box(glyphs, x, static_cast<float>(op.y), 8, 8, uv, op.rgba, smooth_chars);
    }
  }
  return drew;
}

}  // namespace shooters_edge::client
