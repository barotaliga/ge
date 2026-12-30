// A game's own look: skin.hpp says what it is.
//
// ge:summary The hub's skins: letters as glyph cells, a game's stylesheet, its pictures served
// ge:keywords hub skin letters glyph-cells stylesheet caret-colours skin-route
// ge:skill net ui
// ge:test tests/hub_skin_test.cpp
#include "hub/skin.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "hub/api.hpp"
#include "hub/pages.hpp"
#include "hub/stills.hpp"
#include "lab/png.hpp"

namespace ge::hub {

namespace {

constexpr int kPicturesMaxAgeS = 3600;

void hex_byte(std::string& out, unsigned char c) {
  static constexpr char kHex[] = "0123456789abcdef";
  out += kHex[c >> 4];
  out += kHex[c & 15];
}

std::string colour(uint32_t rgb) {
  char out[8];
  std::snprintf(out, sizeof out, "#%06x", rgb & 0xffffffu);
  return out;
}

Answer picture(const CardPicture& p, bool see_through) {
  Answer a;
  a.max_age_s = kPicturesMaxAgeS;
  std::vector<uint8_t> bytes;
  if (see_through) {
    bytes = lab::encode_png_rgba(p.width, p.height, p.rgba);
    a.type = "image/png";
  } else {
    bytes = card_jpeg(p);
    a.type = "image/jpeg";
  }
  a.body.assign(bytes.begin(), bytes.end());
  return a;
}

}  // namespace

std::string skin_game(const HubSpec& spec, const Stills* stills, const net::Status& s) {
  std::string game = spec.stills.game_of ? spec.stills.game_of(s) : std::string();
  if (game.empty() && spec.game_of) game = spec.game_of(s);
  if (!game.empty() || stills == nullptr) return game;
  for (const std::string& g : spec.games) {
    if (stills->holds(g, s.map)) return g;
  }
  return "";
}

namespace {
// Whether raw[i] starts a `^digit` colour, which a tinted sheet's names carry.
bool colour_at(const GameSkin& skin, std::string_view raw, size_t i) {
  return skin.tint && raw[i] == '^' && i + 1 < raw.size() && raw[i + 1] != '^';
}
}  // namespace

std::string said_name(const GameSkin* skin, std::string_view raw) {
  std::string said;
  for (size_t i = 0; i < raw.size(); i++) {
    if (skin != nullptr && colour_at(*skin, raw, i)) {
      i++;
    } else {
      said += raw[i];
    }
  }
  return said;
}

std::string letters_html(const GameSkin* skin, std::string_view raw, bool alt) {
  if (skin == nullptr) return html_escape(raw);
  // The name said whole; the letters are its picture. A tinted sheet's `^digit` picks a colour.
  std::string cells;
  char tint = 0;
  bool word = false;
  const auto space = [&] {
    if (word) cells += "</b>";
    word = false;
  };
  for (size_t i = 0; i < raw.size(); i++) {
    auto c = static_cast<unsigned char>(raw[i]);
    if (colour_at(*skin, raw, i)) {
      tint = static_cast<char>('0' + ((raw[i + 1] - '0') & 7));
      i++;
      continue;
    }
    if ((c & 0x7f) == ' ') {
      space();
      cells += "<i class=\"sp\"> </i>";
      continue;
    }
    if (alt && !skin->tint) c |= 0x80;
    if (!word) cells += "<b>";
    word = true;
    cells += "<i class=\"g";
    hex_byte(cells, c);
    if (tint) {
      cells += " c";
      cells += tint;
    }
    const std::string text = html_escape(raw.substr(i, 1));
    cells += "\">" + text + "</i>";
  }
  space();
  return "<span class=\"gl\" role=\"img\" aria-label=\"" + html_escape(said_name(skin, raw)) +
         "\">" + cells + "</span>";
}

std::string skin_class(std::string_view game) { return "skin s-" + html_escape(game); }

std::string skin_link(std::string_view game) {
  return "<link rel=\"stylesheet\" href=\"/skin/" + html_escape(game) + ".css\">";
}

std::string fine_tag(const GameSkin& skin) {
  return skin.fine > 0 ? "?fine" + std::to_string(skin.fine) : "";
}

std::string skin_css(std::string_view game, const GameSkin& skin) {
  const std::string at = ".s-" + std::string(game), url = "url(/skin/" + std::string(game) + "/";
  const char* crisp = skin.smooth ? "auto" : "pixelated";  // the banner and the tile
  const char* letters = skin.smooth || skin.fine > 0 ? "auto" : "pixelated";
  std::string css =
      at + ",html.skin" + at + "[class]{--bg:" + colour(skin.ground) +
      ";--panel:" + colour(skin.panel) +
      ";--panel2:color-mix(in srgb,var(--panel) 80%,var(--line));--ink:" + colour(skin.ink) +
      ";--dim:" + colour(skin.dim) + ";--line:" + colour(skin.line) +
      ";--accent:" + colour(skin.accent) + ";--accent-ink:#fff;--hot:" + colour(skin.ink) +
      ";--px:" + letters + ";color-scheme:dark}\n";
  if (skin.letters.width >= 16) {
    char gap[32], pitch[32];
    std::snprintf(pitch, sizeof pitch, "%.6g", double(skin.pitch));
    std::snprintf(gap, sizeof gap, "-%d.%02dem", skin.spacing / 100, skin.spacing % 100);
    const std::string sheet = "var(--sheet," + url + "letters.png" + fine_tag(skin) + "))";
    // Said for a card on another game's page too: that rule is the stronger one, and it takes back
    // everything the page's own letters set.
    css += at + " .gl i,.skin " + at + " .gl i{margin-right:" + gap +
           ";image-rendering:" + letters + ";--gp:" + pitch + ";";
    css += skin.tint
               ? "background-image:none;-webkit-mask-image:" + sheet + ";mask-image:" + sheet +
                     ";background-color:var(--c,var(--ink))}\n"
               : "background-image:" + sheet +
                     ";-webkit-mask-image:none;mask-image:none;background-color:transparent}\n";
  }
  if (skin.tile.width > 0) {
    css += "html" + at +
           " body{background-image:linear-gradient(rgba(0,0,0,.25),rgba(0,0,0,.25))," + url +
           "tile.jpg);background-size:auto," +
           std::to_string(skin.tile.width * (skin.smooth ? 1 : 2)) + "px;image-rendering:" + crisp +
           "}\n";
  }
  if (skin.banner.width > 0) {
    css += "html" + at + " .banner{display:block;image-rendering:" + crisp + ";background:";
    // An emblem fades into the page at both sides; a texture runs the whole width.
    css +=
        skin.banner_tiles
            ? "linear-gradient(transparent,rgba(0,0,0,.7))," + url + "banner.jpg) center/auto 256px"
            : "linear-gradient(90deg,var(--bg) calc(50% - 125px),transparent calc(50% - 50px),"
              "transparent calc(50% + 50px),var(--bg) calc(50% + 125px)),linear-gradient("
              "transparent 55%,rgba(0,0,0,.6))," +
                  url + "banner.jpg) center/auto 118% no-repeat var(--bg)";
    css += "}\n";
  }
  return css;
}

void wear_page(std::string& page, std::string_view game) {
  const size_t root = page.find("<html"), end = page.find("</head>"), body = page.find("<body>");
  if (root == std::string::npos || end == std::string::npos || body == std::string::npos) return;
  page.insert(body + 6, "<div class=\"banner\" aria-hidden=\"true\"></div>");
  page.insert(end, skin_link(game));
  page.insert(root + 5, " class=\"" + skin_class(game) + "\"");
}

std::string page_game(const HubSpec& spec, const Stills* stills, std::string_view picked,
                      const std::set<std::string>& on) {
  if (stills == nullptr) return "";
  if (!picked.empty() && stills->skin(picked)) return std::string(picked);
  if (on.size() == 1 && stills->skin(*on.begin())) return *on.begin();
  for (const std::string& g : spec.games)
    if (on.count(g) != 0 && stills->skin(g)) return g;
  for (const std::string& g : spec.games)
    if (stills->skin(g)) return g;
  for (const std::string& g : on)
    if (stills->skin(g)) return g;
  return "";
}

void dress_page(Answer& page, const Poller& p, const HubSpec& spec, const Stills* stills,
                std::string_view target) {
  if (stills == nullptr || page.type != "text/html") return;
  const size_t root = page.body.find("<html"), end = page.body.find('>', root);
  if (root == std::string::npos || end == std::string::npos ||
      page.body.substr(root, end - root).find("class=\"skin") != std::string::npos ||
      page.body.find("<header>") == std::string::npos)
    return;
  std::set<std::string> on;
  for (const HubNode& n : p.nodes) {
    if (!n.have || n.kind != net::NodeKind::game) continue;
    if (std::string g = skin_game(spec, stills, n.status); !g.empty()) on.insert(std::move(g));
  }
  const std::string game = page_game(spec, stills, query_param(target, "game"), on);
  if (!game.empty()) wear_page(page.body, game);
}

bool skin_picture_name(std::string_view name) {
  return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

namespace {
// The board picture `name` ("p/<picture>.png") asks for, null when the skin has none.
const CardPicture* board_picture(const GameSkin& skin, std::string_view name) {
  constexpr std::string_view kAt = "p/", kPng = ".png";
  if (name.rfind(kAt, 0) != 0 || name.size() <= kAt.size() + kPng.size() ||
      name.substr(name.size() - kPng.size()) != kPng)
    return nullptr;
  const auto it =
      skin.pictures.find(name.substr(kAt.size(), name.size() - kAt.size() - kPng.size()));
  return it == skin.pictures.end() ? nullptr : &it->second;
}
}  // namespace

bool skin_answer(const Stills* stills, std::string_view path, Answer& out) {
  constexpr std::string_view kSkin = "/skin/", kCss = ".css";
  if (stills == nullptr || path.rfind(kSkin, 0) != 0) return false;
  std::string_view rest = path.substr(kSkin.size());
  const size_t slash = rest.find('/');
  if (slash == std::string_view::npos) {
    if (rest.size() <= kCss.size() || rest.substr(rest.size() - kCss.size()) != kCss) return false;
    rest.remove_suffix(kCss.size());
    const GameSkin* skin = stills->skin(rest);
    if (skin == nullptr) return false;
    out = Answer{};
    out.type = "text/css";
    out.body = skin_css(rest, *skin);
    // While finer letters are on their way the page asks for this again.
    out.max_age_s = stills->fine_awaited(rest) ? 10 : kPicturesMaxAgeS;
    return true;
  }
  const GameSkin* skin = stills->skin(rest.substr(0, slash));
  if (skin == nullptr) return false;
  const std::string_view name = rest.substr(slash + 1);
  if (const auto file = skin->files.find(name);
      file != skin->files.end() && !file->second.empty()) {
    out = Answer{};
    out.type = "image/png";
    out.max_age_s = kPicturesMaxAgeS;
    out.body.assign(file->second.begin(), file->second.end());
    return true;
  }
  const bool letters = name == "letters.png";
  const CardPicture* p = letters                ? &skin->letters
                         : name == "banner.jpg" ? &skin->banner
                         : name == "tile.jpg"   ? &skin->tile
                                                : board_picture(*skin, name);
  if (p == nullptr || p->width <= 0 || p->rgba.size() != size_t(p->width) * size_t(p->height) * 4)
    return false;
  out = picture(*p, letters || name.rfind("p/", 0) == 0);
  return true;
}

}  // namespace ge::hub
