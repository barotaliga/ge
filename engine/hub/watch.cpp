// The hub's Watch and Demo pages and the viewer's files, defined (watch.hpp).
//
// ge:summary The Watch, Demo and Play pages around the web viewer, and the viewer's files, defined
// ge:keywords hub watch demo web-viewer canvas loader viewer-files mime theatre fullscreen
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#include "hub/watch.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <utility>
#include <vector>

#include "core/json_write.hpp"
#include "hops/forward/forward.hpp"
#include "hub/archive.hpp"
#include "hub/board.hpp"
#include "hub/content.hpp"
#include "hub/demo_pictures.hpp"
#include "hub/files_page.hpp"
#include "hub/finer.hpp"
#include "hub/games.hpp"
#include "hub/link.hpp"
#include "hub/map_backends.hpp"
#include "hub/map_tiles.hpp"
#include "hub/page_parts.hpp"
#include "hub/settings_page.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"
#include "hub/waiting.hpp"
#include "web/lock.hpp"

namespace ge::hub {

namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

constexpr size_t kOtherBroadcasts = 6;

// The Watch page is loaded once, since loading it again would start the viewer over. So its words
// about the match (the mode and map, who watches, the scoreboard) are taken from a fresh copy of
// the page every kPageRefreshS seconds while it is in view. A hub that does not answer, or a match
// that is over, leaves the last ones standing.
std::string live_words() {
  return "<script>(function(){function live(){if(document.hidden)return;"
         "fetch(location.pathname,{cache:\"no-store\"}).then(function(r){return "
         "r.ok?r.text():\"\";})"
         ".then(function(t){var d=new DOMParser().parseFromString(t,\"text/html\");"
         "[\"live-match\",\"live-watching\",\"live-score\"].forEach(function(id){"
         "var a=document.getElementById(id),b=d.getElementById(id);"
         "if(a&&b)a.innerHTML=b.innerHTML;});dispatchEvent(new "
         "Event(\"scores\"));}).catch(function(){});}"
         "document.addEventListener(\"visibilitychange\",live);setInterval(live," +
         std::to_string(kPageRefreshS * 1000) + ");})();</script>";
}

// The player the picture follows, marked in the scores beside it: the game says who when it changes
// (web/browser.hpp's `page_following`: his raw name in hex, as the board's rows have it), and the
// mark is put back on scores that were just taken from a fresh copy of the page.
std::string follow_script() {
  return "<script>(function(){var who=document.documentElement.dataset.following||\"\";"
         "function mark(){document.querySelectorAll(\"#live-score [data-p]\").forEach("
         "function(e){e.classList.toggle(\"on\",who!=\"\"&&e.dataset.p==who);});}"
         "addEventListener(\"following\",function(e){who=e.detail;mark();});"
         "addEventListener(\"scores\",mark);mark();})();</script>";
}

// The page's <main>, wide from the first paint for a visitor who chose the theatre before.
std::string watch_main() {
  return "<main class=\"watch\"><script>try{if(localStorage.getItem(\"theatre\")==\"1\")"
         "document.currentScript.parentNode.classList.add(\"theatre\");}catch(e){}</script>";
}

// The Theatre and Fullscreen buttons under the picture, hidden until the script finds a picture to
// size. The script also names the size the picture should be drawn at, in the canvas's `data-w`
// and `data-h`: 1280 x 720 on the ordinary page, else the pixels it covers, at least as many as
// those and at most kMostPixels. The viewer takes it when it can (web/browser.hpp's
// `canvas_resized`); until then the browser scales what it has. A press hands the keys back to the
// canvas, so Space does not press the button again.
std::string size_buttons(const HubSpec& spec) {
  constexpr int kLeastPixels = 1280 * 720, kMostPixels = 2560 * 1440;
  const auto button = [](const char* id, const char* title, const char* path) {
    return std::string("<button class=\"btn glyph\" type=\"button\" id=\"") + id + "\" title=\"" +
           title + "\" aria-label=\"" + title +
           "\" aria-pressed=\"false\"><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"" +
           path + "\"/></svg></button>";
  };
  return "<span class=\"sizes\" id=\"sizes\" hidden>" +
         (spec.finer_files
              ? button("finer", "Finer pictures",
                       "M10 3l2 6 6 2-6 2-2 6-2-6-6-2 6-2zM19 2v5M16.5 4.5h5M19 17v4M17 19h4")
              : std::string()) +
         button("theatre", "Theatre", "M2 6h20v12H2z") +
         button("fullscreen", "Fullscreen", "M3 9V4h5M16 4h5v5M21 15v5h-5M8 20H3v-5") +
         "</span><script>(function(){var c=document.getElementById(\"view\");if(!c)return;"
         "var v=document.getElementById(\"viewer\"),m=v.closest(\"main\"),later=0,"
         "t=document.getElementById(\"theatre\"),f=document.getElementById(\"fullscreen\");"
         "function full(){return document.fullscreenElement==v;}"
         "function fit(){var r=v.getBoundingClientRect(),d=window.devicePixelRatio||1,"
         "w=r.width*d,h=r.height*d,n=w*h;if(!n)return;"
         "if(!full()&&!m.classList.contains(\"theatre\")){w=1280;h=720;}else{"
         "var k=Math.sqrt(Math.min(Math.max(n," +
         std::to_string(kLeastPixels) + ")," + std::to_string(kMostPixels) +
         ")/n);w*=k;h*=k;}"
         "c.dataset.w=Math.round(w/2)*2;c.dataset.h=Math.round(h/2)*2;}"
         "function show(){var on=m.classList.contains(\"theatre\");"
         "t.setAttribute(\"aria-pressed\",on);t.title=on?\"Leave the theatre\":\"Theatre\";"
         "t.setAttribute(\"aria-label\",t.title);f.setAttribute(\"aria-pressed\",full());fit();}"
         "t.onclick=function(){var on=m.classList.toggle(\"theatre\");"
         "try{localStorage.setItem(\"theatre\",on?\"1\":\"0\");}catch(e){}show();c.focus();};"
         "f.onclick=function(){if(full())document.exitFullscreen();"
         "else v.requestFullscreen().catch(function(){});c.focus();};"
         "document.addEventListener(\"fullscreenchange\",show);"
         // A window being dragged asks for one new size, once it stands still.
         "new "
         "ResizeObserver(function(){clearTimeout(later);later=setTimeout(fit,200);}).observe(v);"
         "var g=document.getElementById(\"finer\");if(g){function tell(){"
         "g.setAttribute(\"aria-pressed\",!!Module.geFiner);"
         "g.title=Module.geFiner?\"Finer pictures: on\":\"Finer pictures: off\";"
         "g.setAttribute(\"aria-label\",g.title);}g.onclick=function(){"
         "Module.geFiner=!Module.geFiner;try{localStorage.setItem(\"finer\","
         "Module.geFiner?\"1\":\"0\");}catch(e){}tell();c.focus();};tell();}"
         "f.hidden=!document.fullscreenEnabled;document.getElementById(\"sizes\").hidden=false;"
         "show();})();</script>";
}

// The viewer told to take the finer files (`--finer`), unless the visitor turned them off with the
// button above; one who never chose gets them, but not on a connection the browser is to save.
std::string finer_script(const HubSpec& spec) {
  if (!spec.finer_files) return "";
  return "<script>(function(){var on=null;try{on=localStorage.getItem(\"finer\");}catch(e){}"
         "var n=navigator.connection;if(on===null)on=n&&n.saveData?\"0\":\"1\";"
         "Module.geFiner=on==\"1\";if(Module.geFiner)Module.arguments.push(\"--finer\");})();"
         "</script>";
}

std::string viewer_name(const HubSpec& spec) {
  return (spec.id.empty() ? std::string("game") : spec.id) + "_viewer";
}

// The player: the viewer that also runs a match in the page.
std::string player_name(const HubSpec& spec) {
  return (spec.id.empty() ? std::string("game") : spec.id) + "_play";
}

bool built(const Site& site, const std::string& name) {
  if (site.viewer_dir.empty()) return false;
  std::error_code ec;
  return fs::is_regular_file(fs::path(site.viewer_dir) / (name + ".js"), ec);
}

// A JSON string safe inside a <script>: '<' written as its escape, so no text closes the tag.
std::string script_str(std::string_view s) {
  const std::string j = core::json_str(s);
  std::string out;
  out.reserve(j.size());
  for (const char c : j) {
    if (c == '<') {
      out += "\\u003c";
    } else {
      out += c;
    }
  }
  return out;
}

// The address's host alone: "1.2.3.4", "[::1]".
std::string host_of(const gn::Address& a) {
  std::string t = gn::to_string(a);
  const size_t colon = t.rfind(':');
  if (colon != std::string::npos) t.resize(colon);
  return t;
}

std::string status_key(const gn::Status& s, std::string_view key) {
  for (const auto& [k, v] : s.keys)
    if (k == key) return v;
  return {};
}

bool is_pack(std::string_view name) {
  const size_t dot = name.rfind('.');
  const std::string_view ext = dot == std::string_view::npos ? "" : name.substr(dot);
  return ext == ".pak" || ext == ".pk3";
}

// The content packs beside the viewer, by name: the order the viewer mounts them (a later one
// searched first, as a game folder's numbered packs).
std::vector<std::string> viewer_packs(const Site& site) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(site.viewer_dir, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (it->is_regular_file(ec) && is_pack(name)) out.push_back(name);
  }
  std::sort(out.begin(), out.end());
  return out;
}

// What the page's viewer is told of the files it gets: that they come locked (web/unlock.hpp), and
// whose own copy the visitor may have here (web/own_files.hpp).
// `content`: the pack it draws from, which its tickets name (lock.hpp).
std::string own_files_words(const Site& site, const HubSpec& spec,
                            const std::vector<std::string>& args, std::string_view content) {
  constexpr std::string_view kGame = "--game=";
  std::string game = spec.id;
  for (const std::string& a : args)
    if (a.rfind(kGame, 0) == 0) game = a.substr(kGame.size());
  const std::string_view name = content.substr(std::min(content.rfind('/') + 1, content.size()));
  std::string words = site.locked ? ",geLocked:true" : "";
  words += ",geOwnGame:" + script_str(game);
  if (site.locked) words += std::string(web::kDrawsFrom) + std::string(name.substr(0, 64)) + "\"";
  return words;
}

// The picture's place: the viewer started with `args`, or the reason there is none.
// `content`: the only pack handed on (what a demo or a map needs, content.hpp); else every pack
// beside the viewer, then `last` ("" none) over them all (a live match's map from a folder).
std::string viewer_slot(const Site& site, const HubSpec& spec, const std::vector<std::string>& args,
                        const LoadingLook& look, const std::string& no_viewer,
                        const std::string& content = "", bool play = false,
                        const std::string& last = "") {
  if (!no_viewer.empty()) return loading_stop(spec, look, no_viewer, "");
  const std::string name = play ? player_name(spec) : viewer_name(spec);
  if (!built(site, name)) {
    return loading_stop(spec, look,
                        "This hub does not serve the game's viewer yet, so the picture is not "
                        "here. Open it in the game with the button below.",
                        "");
  }
  std::string list;
  for (const std::string& a : args) list += (list.empty() ? "" : ",") + script_str(a);
  if (!content.empty()) {
    list += "," + script_str("--pack=/" + content);  // only what the demo needs (content.hpp)
  } else if (!several_games(site) &&
             !site.free()) {  // else the viewer asks for each map's files by its name
    for (const std::string& pack : viewer_packs(site))
      list += "," + script_str("--pack=/viewer/" + pack);
    if (!last.empty()) list += "," + script_str("--pack=/" + last);
  }
  // The wasm (the most of a first visit) fetched by the page itself, so the bar follows it; the
  // viewer's script then starts on those bytes. `X-Ge-Size` is the file's, before any gzip: what
  // the page counts as the bytes come. No version stands in the addresses: the browser asks each
  // time whether its copy is still the hub's (viewer_file), so the page is the same whichever
  // viewer was built.
  std::string h = "<div class=\"viewer\" id=\"viewer\">";
  h += "<canvas id=\"view\" width=\"1280\" height=\"720\"></canvas>" + loading_scene(spec, look);
  h += "<div class=\"load\"><p id=\"viewer-status\">Downloading the game...</p>";
  h += "<progress id=\"viewer-bar\" max=\"1\" value=\"0\"></progress><i class=\"run\"></i></div>";
  // The game clears its line when it first draws: the loading screen goes, and what the line says
  // after that is a strip along the picture's foot.
  h += "<script>(function(){var line=document.getElementById(\"viewer-status\");"
       "new MutationObserver(function(m,o){if(!m.some(function(r){return !r.addedNodes.length;}))"
       "return;"
       "document.getElementById(\"viewer\").classList.add(\"drawn\");o.disconnect();})"
       ".observe(line,{childList:true});})();</script>";
  h += "<noscript><p class=\"none\">The viewer needs script; open it in the game "
       "instead.</p></noscript>";
  h += "<script>var Module={canvas:document.getElementById(\"view\"),arguments:[" + list + "]" +
       own_files_words(site, spec, args, content) + "};</script>" + page_settings_script() +
       (site.free() ? "" : finer_script(spec));
  // A viewer that stops (the game's own abort, an error it did not catch) leaves its last line
  // standing, as if it were still at it: say that it stopped, at what, and what it said last.
  h +=
      "<script>(function(){var line=document.getElementById(\"viewer-status\"),said=\"\","
      "over=false;Module.printErr=function(t){said=String(t);console.error(t);};"
      "function stopped(why){if(over)return;over=true;var at=line.textContent.trim();"
      "var words=said||String(why&&why.message||why||\"\");"
      "document.getElementById(\"viewer-bar\").hidden=true;line.className=\"none stopped\";"
      "line.textContent=\"The game stopped\"+(at?\" at \\u201c\"+at+\"\\u201d\":\"\")+"
      "(words?\": \"+words.slice(0,240):\"\")+\". Load the page again to retry, or open it in the "
      "game with the button below.\";}"
      "Module.onAbort=stopped;"
      "addEventListener(\"error\",function(e){if(e.error||e.message)stopped(e.error||e.message);});"
      "addEventListener(\"unhandledrejection\",function(e){stopped(e.reason);});})();</script>";
  h += "<script>(function(){var bar=document.getElementById(\"viewer-bar\"),"
       "line=document.getElementById(\"viewer-status\"),total=0,"
       "got=0,parts=[];function mb(n){return (n/1048576).toFixed(1);}"
       // A browser gives WebGPU only to a secure page (https, or localhost on the same machine):
       // anywhere else the picture cannot start, and the line says what to open instead.
       "if(!window.isSecureContext||!navigator.gpu){bar.hidden=true;line.className=\"none\";"
       "line.textContent=window.isSecureContext?\"This browser has no WebGPU, so it cannot draw "
       "the game. Open this page in a browser with WebGPU, or play it in the game below.\":"
       "\"This page is not secure (plain http on \"+location.hostname+\"), and a browser draws "
       "the game only on a secure page. Open the hub at https:// or, on the hub's own machine, "
       "at http://localhost\"+(location.port?\":\"+location.port:\"\")+\"/. Or play it in the "
       "game below.\";return;}"
       "function start(){var s=document.createElement(\"script\");s.src=\"/viewer/" +
       name +
       ".js\";s.onerror=function(){line.className=\"none stopped\";line.textContent=\"The viewer "
       "could not be loaded from this hub. Load the page again to "
       "retry.\";};document.body.appendChild(s);}"
       "fetch(\"/viewer/" +
       name +
       ".wasm\").then(function(r){if(!r.ok||!r.body)throw 0;"
       "total=+r.headers.get(\"X-Ge-Size\")||0;var rd=r.body.getReader();"
       "function step(){return rd.read().then(function(d){if(d.done)return;parts.push(d.value);"
       "got+=d.value.length;if(total){bar.max=total;bar.value=Math.min(got,total);}"
       "line.textContent=\"Downloading the game (once)... \"+mb(got)+(total?\" of "
       "\"+mb(total):\"\")+"
       "\" MB\";return step();});}return step();}).then(function(){var b=new Uint8Array(got),"
       "at=0;parts.forEach(function(p){b.set(p,at);at+=p.length;});Module.wasmBinary=b;"
       "bar.hidden=true;line.textContent=\"Downloaded. Starting the "
       "game...\";start();},function(){bar.hidden=true;start();});})();</script></div>";
  return h + free_note(site);
}

std::string scheme_of(const HubSpec& spec) { return link_scheme(spec.id); }

Answer not_found(const HubSpec& spec, const char* title, const std::string& why, const char* on) {
  return html(404,
              head(spec, title, false) + nav(spec, on) + "<main><h2>" + title + "</h2><p>" + why +
                  "</p></main>" + foot(),
              0);
}

// `a` in `game`'s own look when it has one (skin.hpp).
Answer worn(const GameSkin* skin, const std::string& game, Answer a) {
  if (skin != nullptr) wear_page(a.body, game);
  a.game = game;
  return a;
}

// The argument that says which game the viewer plays; none on a hub of one game.
void add_game_arg(const Site& site, const std::string& game, std::vector<std::string>& args) {
  if (several_games(site) && !game.empty()) args.push_back("--game=" + game);
}

// What a page that draws from `game`'s files can do now: go on, wait while they are opened
// (`wait`), or show why there is no picture (`no_viewer`). A hub of one game always goes on.
struct FilesGate {
  bool wait = false;
  std::string no_viewer;
};
FilesGate files_gate(const Site& site, const std::string& game) {
  FilesGate g;
  if (!several_games(site)) return g;
  const GameFiles f = site.games->files(game);
  g.wait = f.state == FilesState::opening;
  if (f.state == FilesState::none) g.no_viewer = html_escape(f.why);
  return g;
}
constexpr const char* kOpening = "Opening the game's files...";

// Why a hub of several games has no picture of `map` when its pack could not be made.
// One it does not hold, or one whose files could not be packed (the reason is in the hub's log).
std::string no_map_words(const std::string& map, const ContentPack& pack) {
  if (map_name_ok(map) && pack.missing_maps.empty())
    return "The files for the map " + html_escape(map) +
           " could not be made ready on this hub. Its log says why.";
  return "The picture needs the map " + html_escape(map) + ", which this hub does not have.";
}

Answer watch_page(const Poller& p, const HubSpec& spec, std::string_view rest, int64_t now_us,
                  const Site& site) {
  // {host:port}/{stream}
  const size_t slash = rest.rfind('/');
  gn::Address node;
  uint32_t stream = 0;
  bool ok = slash != std::string_view::npos && slash + 1 < rest.size() &&
            gn::parse_address(rest.substr(0, slash), node);
  if (ok) {
    for (const char c : rest.substr(slash + 1)) {
      if (c < '0' || c > '9' || stream > 100000000) ok = false;
      stream = stream * 10 + static_cast<uint32_t>(c - '0');
    }
  }
  if (!ok) {
    return not_found(spec, "No broadcast",
                     "A Watch page is /watch/&lt;node address&gt;/&lt;stream&gt;. The live "
                     "broadcasts are on <a href=\"/\">the front page</a>.",
                     "");
  }
  // The game server whose record lists this stream, and the other live broadcasts.
  const HubNode* source = nullptr;
  std::vector<std::pair<int64_t, std::pair<const HubNode*, const gn::StatusStream*>>> others;
  for (const HubNode& n : p.nodes) {
    if (!n.have) continue;
    for (const gn::StatusStream& st : n.status.streams) {
      if (st.node == node && st.stream == stream) {
        source = &n;
      } else {
        others.push_back({interest(spec, n, now_us), {&n, &st}});
      }
      break;  // a server's first stream is the one its card shows
    }
  }
  std::stable_sort(others.begin(), others.end(),
                   [](const auto& a, const auto& b) { return a.first > b.first; });
  const HubNode* tv = poller_find(p, node);
  const std::string web = tv && tv->have ? status_key(tv->status, kWebPortKey) : std::string();
  std::string no_viewer;
  if (!tv || !tv->have) {
    no_viewer =
        "The hub has not heard from this broadcast's node, so it cannot show the "
        "picture here.";
  } else if (web.empty()) {
    no_viewer = "This broadcast takes no viewers in a browser; open it in the game below.";
  }
  const std::string listed = tv && tv->have ? status_key(tv->status, kPlaylistKey) : std::string();
  const std::string shelf = tv && tv->have ? status_key(tv->status, kPlaylistsKey) : std::string();
  const bool channel = !listed.empty() || !shelf.empty();
  const std::string title = source ? source->status.name : channel ? tv->status.name : "Broadcast";
  // The match's map: one the packs lack is fetched (map_backends.hpp) while the page waits; one in
  // a folder beside them (a fetched map) is handed on as its own pack after every pack.
  MapGate gate;
  std::string map_pack, content;
  const std::string game = source && spec.game_of ? spec.game_of(source->status) : std::string();
  if (source && no_viewer.empty() && (several_games(site) || (site.free() && spec.map_files)) &&
      viewer_built(site, spec)) {
    // Several games, or only free content: the match's map alone, from its own game's files.
    const std::string& map = source->status.map;
    const FilesGate files = files_gate(site, game);
    no_viewer = files.no_viewer;
    if (files.wait) {
      gate.state = MapWant::fetching;
      gate.html = kOpening;
      gate.refresh_s = 1;
    } else if (no_viewer.empty()) {
      ContentPack pack;
      std::string why;
      bool packed = map_content(site, spec, map, pack, why, game);
      if (!packed && !pack.missing_maps.empty()) {
        gate = map_gate(spec, game, pack.missing_maps);
        if (gate.state == MapWant::ready) {
          packed = map_content(site, spec, map, pack, why, game);
          gate = MapGate{};
        }
      }
      if (packed) content = content_path(pack.sha);
      if (!packed && gate.state != MapWant::fetching) no_viewer = no_map_words(map, pack);
    }
  } else if (source && no_viewer.empty() && spec.map_files && viewer_built(site, spec) &&
             map_name_ok(source->status.map)) {
    const std::string& map = source->status.map;
    const std::vector<std::string> held = viewer_maps(site);
    if (!std::binary_search(held.begin(), held.end(), map)) {
      gate = map_gate(spec, game, {map});
      if (gate.state == MapWant::ready) gate = MapGate{};
    }
    ContentPack pack;
    std::string why;
    if (gate.state != MapWant::fetching && viewer_folders_hold_map(site, map) &&
        map_content(site, spec, map, pack, why))
      map_pack = content_path(pack.sha);
  }
  const std::string look = source ? skin_game(spec, site.stills, source->status) : std::string();
  const GameSkin* skin = site.stills ? site.stills->skin(look) : nullptr;
  const std::string top = head(spec, said_name(skin, title), false);
  std::string h = top + nav(spec, "") + watch_main();
  h += "<div class=\"head\"><h2>" + letters_html(skin, title) + "</h2>";
  if (source) {
    const gn::Status& s = source->status;
    h += "<p class=\"meta\" id=\"live-match\"><b>" + html_escape(s.mode.empty() ? "-" : s.mode) +
         "</b> · " + html_escape(s.map) + "</p>";
  }
  h += "</div><section class=\"stage\">";
  const LoadingLook scene{source ? source->status.map : std::string(), look, site.stills,
                          source ? &source->status : nullptr};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    h += gate.html;
    std::vector<std::string> args = {"--tv=ws://" + host_of(node) + ":" + web + "/",
                                     "--stream=" + std::to_string(stream)};
    add_game_arg(site, game, args);
    h += viewer_slot(site, spec, args, scene, no_viewer, content, false, map_pack);
  }
  h += "<p class=\"act\"><a class=\"btn watch\" href=\"" + scheme_of(spec) + "://tv/" +
       html_escape(gn::to_string(node)) + "/" + std::to_string(stream) +
       (source ? link_query(spec, source->status) : std::string()) + "\">Watch in the game</a>";
  if (tv && tv->have && channel) {
    h += "<span class=\"small\" id=\"live-watching\">" + status_key(tv->status, "viewers") +
         " watching";
    if (!listed.empty()) h += " · " + html_escape(listed) + " recordings";
    if (!shelf.empty()) h += " · " + html_escape(shelf) + " playlists";
    h += "</span>";
  } else if (tv && tv->have) {
    h += "<span class=\"small\" id=\"live-watching\">" + status_key(tv->status, "viewers") +
         " watching · " + status_key(tv->status, "delay_s") + " s behind</span>";
  }
  h += size_buttons(spec) + "</p>";
  if (!listed.empty()) {
    h += "<p class=\"small\">This channel plays its recordings in order and everyone sees the "
         "same moment. Step off it with Next, Previous, Shuffle or the Playlist, and come back "
         "with Back to live or by loading the page again. The page's address follows what you "
         "watch: copy it to share that moment.</p>";
  }
  if (!shelf.empty()) {
    h += "<p class=\"small\">This channel keeps playlists to browse: press A or the Playlists "
         "button on the picture, pick one and watch it from its start. <a href=\"" +
         watch_path(node, stream) + "#playlists\" target=\"_blank\">Open the playlists</a>.</p>";
  }
  h += "</section><aside>";
  if (source) {
    h += side_scores(spec, source->status, look, skin);
  }
  if (!others.empty()) {
    h += "<h3>Also live</h3><ul class=\"also\">";
    for (size_t i = 0; i < others.size() && i < kOtherBroadcasts; i++) {
      const auto& [n, st] = others[i].second;
      h += "<li><a href=\"" + watch_path(st->node, st->stream) + "\">" +
           html_escape(n->status.name) + "</a> <small>" + html_escape(n->status.mode) + " · " +
           html_escape(n->status.map) + "</small></li>";
    }
    h += "</ul>";
  }
  h += "</aside></main>" + (gate.refresh_s > 0 ? "" : live_words() + follow_script()) + foot(true);
  return worn(skin, look,
              gate.refresh_s > 0 ? loading_page(spec, title, top, std::move(h), gate.refresh_s)
                                 : html(200, std::move(h), kPageRefreshS));
}

Answer demo_page(const HubSpec& spec, std::string_view sha, const Site& site) {
  const DemoRow* r = site.archive ? archive_find(*site.archive, std::string(sha)) : nullptr;
  if (!r) {
    return not_found(spec, "No demo",
                     "The hub keeps no demo with that hash. The demos are on <a "
                     "href=\"/demos\">the Demos page</a>.",
                     "Demos");
  }
  const std::string title = r->title.empty() ? map_text(spec, r->map) : r->title;
  const std::string game = spec.demo_game ? spec.demo_game(*r) : std::string();
  const GameSkin* skin = site.stills ? site.stills->skin(game) : nullptr;
  const std::string top = head(spec, title, false);
  std::string h = top + nav(spec, "Demos") + watch_main();
  h += "<div class=\"head\"><h2>" + letters_html(skin, title) + "</h2>";
  h += "<p class=\"meta\"><b>" + html_escape(r->mode.empty() ? "-" : r->mode) + "</b> · " +
       html_escape(map_text(spec, r->map)) + " · " + utc_text(r->start_s);
  if (!r->server.empty()) h += " · " + html_escape(r->server);
  h += "</p></div><section class=\"stage\">";
  ContentPack pack;
  std::string why;
  // A run needs no content: the viewer grows its world again from the log's setup.
  const bool draws = !r->run && viewer_built(site, spec);
  const FilesGate files = draws ? files_gate(site, game) : FilesGate{};
  bool packed = draws && !files.wait && files.no_viewer.empty() &&
                demo_content(site, spec, r->sha, pack, why);
  // A map the pack lacks: the game may fetch it (map_backends.hpp); once in, the pack is made
  // again.
  MapGate gate;
  if (packed && !pack.missing_maps.empty()) {
    gate = map_gate(spec, game, pack.missing_maps);
    if (gate.state == MapWant::ready) {
      content_forget_demo(site, r->sha);
      packed = demo_content(site, spec, r->sha, pack, why);
      gate = packed && !pack.missing_maps.empty() ? map_gate(spec, game, pack.missing_maps)
                                                  : MapGate{};
    }
  }
  if (files.wait) {
    gate.state = MapWant::fetching;
    gate.html = kOpening;
    gate.refresh_s = 1;
  }
  const std::string content = packed ? content_path(pack.sha) : "";
  // A run opens in no game (no link is registered for one): the page is the only place to watch.
  std::string no_viewer =
      r->run && !built(site, viewer_name(spec))
          ? "This hub does not serve the game's viewer yet, so the run cannot be watched here."
          : files.no_viewer;
  if (no_viewer.empty() && draws && !packed && !files.wait && several_games(site))
    no_viewer = "The demo's files could not be made ready here: " + html_escape(why) + ".";
  const LoadingLook scene{r->map, game, site.stills, nullptr};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    if (gate.state != MapWant::ready) h += gate.html;
    std::vector<std::string> args = {(r->run ? "--run=/" : "--demo=/") + row_path(*r)};
    add_game_arg(site, game, args);
    h += viewer_slot(site, spec, args, scene, no_viewer, content);
  }
  h += "<p class=\"act\">";
  if (!r->run) {
    h += "<a class=\"btn watch\" href=\"" + scheme_of(spec) + "://demo/" + r->sha;
    if (link_host(site.host)) h += "?hub=" + site.host;
    h += "\">Play in the game</a>";
  }
  h += save_glyph("/" + row_path(*r));
  if (r->radar) h += "<a class=\"small\" href=\"/radar/" + r->sha + "\">Map</a>";
  h += size_buttons(spec) + "</p></section><aside><h3>Players</h3><ul class=\"also\">";
  for (const DemoPlayer& pl : r->players) {
    h += "<li>" + letters_html(skin, pl.name);
    if (!pl.team.empty()) h += " <small>" + html_escape(pl.team) + "</small>";
    h += "</li>";
  }
  h += "</ul></aside>";
  if (const std::string shots = pictures_html(*r); !shots.empty())
    h += "<section class=\"pictures\">" + shots + "</section>";
  h += "</main>" + foot(true);
  return worn(skin, game,
              gate.refresh_s > 0 ? loading_page(spec, title, top, std::move(h), gate.refresh_s)
                                 : html(200, std::move(h), gate.html.empty() ? 3600 : 0));
}

// The maps to play: those the packs beside the viewer hold that the game shows.
std::vector<std::string> play_maps(const HubSpec& spec, const Site& site) {
  std::vector<std::string> maps = viewer_maps(site);
  if (spec.map_shown) std::erase_if(maps, [&](const std::string& m) { return !spec.map_shown(m); });
  return maps;
}

// `/play`: the maps the packs beside the viewer hold, each a Play page.
// The maps of `site`'s several games as tiles: a heading a game, or `only` that one's.
std::string play_lists(const Site& site, const std::string& only, std::set<std::string>& games,
                       int& waiting) {
  std::string h;
  for (const HubGame& g : site.games->list()) {
    if (!g.map_files || !g.played_in_page || (!only.empty() && g.id != only)) continue;
    const GameFiles f = site.games->files(g.id);
    if (f.state == FilesState::open && f.maps->empty()) continue;
    if (f.state == FilesState::none && only.empty()) continue;
    if (only.empty()) h += "<h3>" + html_escape(g.name) + "</h3>";
    if (f.state != FilesState::open) {
      h += "<p class=\"none\">" +
           (f.state == FilesState::opening ? std::string(kOpening) : html_escape(f.why)) + "</p>";
      continue;
    }
    std::vector<MapTile> tiles;
    for (const std::string& m : *f.maps) tiles.push_back({g.id, m, "/play/" + g.id + "/" + m});
    h += map_tiles(site.stills, tiles, waiting);
    games.insert(g.id);
  }
  return h;
}

// A map of the visitor's own asked for by its name, on a hub that sends only free content.
std::string own_map_form(const Site& site, const std::string& only) {
  std::string h =
      "<form class=\"search\" action=\"/play\"><input name=\"map\" required "
      "maxlength=\"32\" pattern=\"[a-z0-9_\\-]+\" placeholder=\"A map of your own\" "
      "aria-label=\"A map of your own\">";
  if (several_games(site)) {
    h += "<select name=\"game\" aria-label=\"Its game\">";
    for (const HubGame& g : site.games->list())
      if (g.map_files && g.played_in_page)
        h += "<option value=\"" + html_escape(g.id) + "\"" + (g.id == only ? " selected" : "") +
             ">" + html_escape(g.name) + "</option>";
    h += "</select>";
  }
  return h + "<button>Play</button></form>" + free_note(site);
}

Answer play_list(const HubSpec& spec, const Site& site, const std::string& only) {
  std::string h = nav(spec, "Play") + "<main><h2>Play</h2>";
  std::set<std::string> games;  // those on the page, whose looks it needs
  int waiting = 0;              // pictures still to be drawn: the page asks again until they are
  const std::vector<std::string> maps =
      several_games(site) ? std::vector<std::string>() : play_maps(spec, site);
  const std::string lists =
      several_games(site) ? play_lists(site, only, games, waiting) : std::string();
  if (!built(site, player_name(spec)) || (maps.empty() && lists.empty() && !site.free())) {
    h += "<p class=\"none\">This hub does not serve the game to play in a browser yet. Join a "
         "server from <a href=\"/\">the front page</a> in the game instead.</p>";
  } else {
    h += "<p>Play a match against bots here in the page, on any map this hub holds. The game "
         "runs in your browser; only the map's own files are downloaded.</p>";
    std::vector<MapTile> tiles;
    for (const std::string& m : maps) {
      std::string game;  // the first whose content holds it
      for (const std::string& g : spec.games)
        if (game.empty() && site.stills && site.stills->holds(g, m)) game = g;
      tiles.push_back({game, m, "/play/" + m});
      games.insert(game);
    }
    if (site.free()) h += own_map_form(site, only);
    if (!tiles.empty()) h += map_tiles(site.stills, tiles, waiting);
    h += lists;
  }
  h += "</main>" + foot();
  h.insert(0, head(spec, "Play", waiting > 0, waiting > 0 ? 10 : 0));
  std::string links;
  for (const std::string& g : games)
    if (site.stills && site.stills->skin(g)) links += skin_link(g);
  h.insert(h.find("</head>"), links);
  return html(200, std::move(h), waiting > 0 ? 0 : several_games(site) ? 30 : 3600);
}

// `/play/{map}`, or `/play/{game}/{map}` on a hub of several games (which takes the first too,
// for the first game that holds the map): a match on it in the page, its files in one pack.
Answer play_page(const HubSpec& spec, std::string_view map, const Site& site) {
  std::string game;
  std::vector<std::string> maps;
  if (several_games(site)) {
    const size_t slash = map.find('/');
    game = slash == std::string_view::npos ? site.games->holding(map)
                                           : std::string(map.substr(0, slash));
    if (slash != std::string_view::npos) map = map.substr(slash + 1);
    const GameFiles f = site.games->files(game);
    if (f.state == FilesState::opening && map_name_ok(map)) {
      const std::string title(map), top = head(spec, title, false);
      return loading_page(
          spec, title, top,
          top + nav(spec, "Play") + "<main class=\"watch\"><section class=\"stage\">" +
              loading_wait(spec, {title, game, site.stills, nullptr}, {kOpening, 0, 0}) +
              "</section></main>" + foot(),
          1);
    }
    if (f.maps != nullptr) maps = *f.maps;
  } else {
    maps = play_maps(spec, site);
  }
  const std::string at = "/play/" + (game.empty() ? std::string() : game + "/");
  // On a hub that sends only free content any map may be the visitor's own.
  const HubGame* const played = several_games(site) ? site.games->find(game) : nullptr;
  const bool own_map = site.free() && (!several_games(site) || played != nullptr);
  if (played != nullptr && !played->played_in_page) {
    return not_found(spec, "Not played in a page",
                     html_escape(played->name) +
                         " is only watched here. The games to play are on <a "
                         "href=\"/play\">the Play page</a>.",
                     "Play");
  }
  if (!map_name_ok(map) || (!own_map && std::find(maps.begin(), maps.end(), map) == maps.end())) {
    return not_found(spec, "No such map",
                     "The hub holds no map by that name. The maps are on <a "
                     "href=\"/play\">the Play page</a>.",
                     "Play");
  }
  const std::string title = std::string(map);
  std::string look = game;  // the game whose content holds the map
  for (const std::string& g : spec.games)
    if (look.empty() && site.stills && site.stills->holds(g, map)) look = g;
  const GameSkin* skin = site.stills ? site.stills->skin(look) : nullptr;
  std::string h = head(spec, title, false) + nav(spec, "Play") + watch_main();
  h += "<div class=\"head\"><h2>" + letters_html(skin, title) + "</h2>";
  h += "<p class=\"meta\"><b>deathmatch</b> · " + html_escape(title) + " · you and " +
       std::to_string(kPlayBots) + " bots</p></div><section class=\"stage\">";
  ContentPack pack;
  std::string why;
  const std::string content =
      built(site, player_name(spec)) && map_content(site, spec, map, pack, why, game)
          ? content_path(pack.sha)
          : "";
  std::vector<std::string> args = {"--play=" + std::string(map),
                                   "--bots=" + std::to_string(kPlayBots)};
  add_game_arg(site, game, args);
  const std::string no_viewer =
      content.empty() && several_games(site) && built(site, player_name(spec))
          ? no_map_words(title, pack)
          : "";
  h += viewer_slot(site, spec, args, {title, look, site.stills, nullptr}, no_viewer, content, true);
  h += "<p class=\"act\">" + play_buttons(spec, true) + size_buttons(spec) + "</p>";
  h += "<p class=\"small\">Click the picture to play: W A S D move, the mouse looks, the left "
       "button fires, SPACE jumps, 1 to 8 or the wheel pick a weapon, TAB shows the scores, "
       "Escape lets the mouse go. On a phone or a tablet the left thumb walks, the right one "
       "looks, and the round buttons at the right fire, jump and change weapon.</p>";
  h += "</section><aside><h3>Other maps</h3><ul class=\"also\">";
  for (const std::string& m : maps)
    if (m != map)
      h += "<li><a href=\"" + at + html_escape(m) + "\">" + html_escape(m) + "</a></li>";
  h += "</ul></aside></main>" + foot();
  return worn(skin, look, html(200, std::move(h), 3600));
}

// `/join/{host:port}`: the game server played in the page, through a forwarder that takes pages
// (its WebTransport endpoint, the certificate trusted by the hash its record names), with the
// pack of the map the server is on.
Answer join_page(const Poller& p, const HubSpec& spec, std::string_view rest, const Site& site) {
  gn::Address server;
  const HubNode* n = gn::parse_address(rest, server) ? poller_find(p, server) : nullptr;
  if (n == nullptr || !n->have || n->kind != gn::NodeKind::game) {
    return not_found(spec, "No such server",
                     "The hub has not heard from a server at that address. The servers are on "
                     "<a href=\"/\">the front page</a>.",
                     "");
  }
  const gn::Status& s = n->status;
  const HubNode* fwd = poller_page_forward(p, server);
  std::string no_viewer;
  std::vector<std::string> args;
  if (fwd == nullptr) {
    no_viewer =
        "No forwarder this hub knows takes players from a browser to this server, so it "
        "cannot be played here. Join it in the game below.";
  } else {
    // WebTransport first; the WebSocket for a browser without it (the page tries them in turn).
    const std::string to = "/play?to=" + gn::to_string(server);
    const std::string wt = status_key(fwd->status, ge::forward::kWebTransportKey);
    const std::string cert = ge::forward::status_cert(fwd->status);
    const std::string ws = status_key(fwd->status, ge::forward::kWebSocketKey);
    if (!wt.empty() && !cert.empty())
      args = {"--join=https://" + host_of(fwd->address) + ":" + wt + to, "--cert=" + cert};
    if (!ws.empty()) args.push_back("--join=ws://" + host_of(fwd->address) + ":" + ws + to);
  }
  ContentPack pack;
  std::string why;
  const std::string game = spec.game_of ? spec.game_of(s) : std::string();
  bool can = plays_maps(spec) && built(site, player_name(spec));
  const FilesGate files = can && no_viewer.empty() ? files_gate(site, game) : FilesGate{};
  if (!files.no_viewer.empty()) no_viewer = files.no_viewer;
  can = can && !files.wait && files.no_viewer.empty();
  add_game_arg(site, game, args);
  bool packed = can && map_content(site, spec, s.map, pack, why, game);
  // The server's map lacking: the game may fetch it (map_backends.hpp), the pack made once it is
  // in.
  MapGate gate;
  if (can && !packed && !pack.missing_maps.empty()) {
    gate = map_gate(spec, game, pack.missing_maps);
    if (gate.state == MapWant::ready) {
      packed = map_content(site, spec, s.map, pack, why, game);
      gate = !packed && !pack.missing_maps.empty() ? map_gate(spec, game, pack.missing_maps)
                                                   : MapGate{};
    }
  }
  if (files.wait) {
    gate.state = MapWant::fetching;
    gate.html = kOpening;
    gate.refresh_s = 1;
  } else if (can && !packed && no_viewer.empty() && several_games(site) &&
             gate.state != MapWant::fetching) {
    no_viewer = no_map_words(s.map, pack);
  }
  const std::string content = packed ? content_path(pack.sha) : "";
  const std::string look = skin_game(spec, site.stills, s);
  const GameSkin* skin = site.stills ? site.stills->skin(look) : nullptr;
  const std::string top = head(spec, said_name(skin, s.name), false);
  std::string h = top + nav(spec, "") + watch_main();
  h += "<div class=\"head\"><h2>" + letters_html(skin, s.name) + "</h2>";
  h += "<p class=\"meta\"><b>" + html_escape(s.mode.empty() ? "-" : s.mode) + "</b> · " +
       html_escape(s.map) + "</p></div><section class=\"stage\">";
  const LoadingLook scene{s.map, look, site.stills, &s};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    if (gate.state != MapWant::ready) h += gate.html;
    h += viewer_slot(site, spec, args, scene, no_viewer, content, true);
  }
  h += "<p class=\"act\"><a class=\"btn\" href=\"" + scheme_of(spec) + "://join/" +
       html_escape(gn::to_string(server)) + link_query(spec, s) + "\">Join in the game</a>" +
       play_buttons(spec, false) + size_buttons(spec) + "</p>";
  h += "<p class=\"small\">Click the picture to play: W A S D move, the mouse looks, the left "
       "button fires, SPACE jumps, 1 to 8 or the wheel pick a weapon, TAB shows the scores, "
       "Escape lets the mouse go. On a phone or a tablet the left thumb walks, the right one "
       "looks, and the round buttons at the right fire, jump and change weapon.</p>";
  h += "</section><aside>" + side_scores(spec, s, look, skin) + "</aside></main>" +
       follow_script() + foot(true);
  return worn(skin, look,
              gate.refresh_s > 0 ? loading_page(spec, s.name, top, std::move(h), gate.refresh_s)
                                 : html(200, std::move(h), kPageRefreshS));
}

Answer viewer_file(const HubSpec& spec, std::string_view name, const Site& site) {
  const auto refuse = [&](const std::string& why) {
    Answer a;
    a.code = 404;
    a.type = "text/plain; charset=utf-8";
    a.body = why + "\n";
    return a;
  };
  const size_t dot = name.rfind('.');
  const std::string ext = dot == std::string_view::npos ? "" : std::string(name.substr(dot));
  const bool plain = !name.empty() && name.find("..") == std::string_view::npos &&
                     std::all_of(name.begin(), name.end(), [](char c) {
                       return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                              (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
                     });
  const char* type = ext == ".js"     ? "text/javascript"
                     : ext == ".wasm" ? "application/wasm"
                     : ext == ".data" ? "application/octet-stream"
                     : ext == ".json" ? "application/json"
                     : is_pack(name)  ? "application/octet-stream"
                                      : nullptr;
  if (!plain || type == nullptr) {
    return refuse(
        "the viewer's files are names of letters, digits, '_', '-' and '.', ending .js, "
        ".wasm, .data, .json, .pak or .pk3");
  }
  if (is_pack(name) && site.free()) {
    return refuse(
        "this hub does not send all of a game's files; the page takes the rest from your own copy");
  }
  if (site.viewer_dir.empty()) {
    return refuse("this hub serves no viewer: start it with --viewer=<dir>, the build's " +
                  viewer_name(spec) + " folder");
  }
  // The build's gzip copy beside the file when the reader takes it (the wasm is a third the size).
  const fs::path file = fs::path(site.viewer_dir) / std::string(name);
  Answer a;
  if (!is_pack(name)) {
    std::error_code ec;
    const uintmax_t whole = fs::file_size(file, ec);
    // Cast: the browser build's file clock counts in 128 bits, which to_string does not take.
    const auto made =
        static_cast<long long>(fs::last_write_time(file, ec).time_since_epoch().count());
    if (!ec) {
      a.whole = static_cast<size_t>(whole);
      a.etag = "W/\"" + std::to_string(whole) + "-" + std::to_string(made) + "\"";
      if (site.have == a.etag) {
        a.code = 304;
        return a;
      }
    }
  }
  std::ifstream f;
  if (site.gzip && !is_pack(name)) {  // a pack goes out locked (lock.hpp), not packed twice
    f.open(file.string() + ".gz", std::ios::binary);
    if (f.is_open()) a.encoding = "gzip";
  }
  if (!f.is_open()) f.open(file, std::ios::binary);
  if (!f.is_open()) return refuse("no " + std::string(name) + " in the hub's viewer folder");
  a.type = type;
  if (is_pack(name)) a.lock = web::viewer_lock_id(name);
  a.body.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  if (is_pack(name)) a.max_age_s = kViewerMaxAgeS;
  return a;
}

}  // namespace

std::string channels_html(const Poller& p) {
  std::string rows;
  for (const HubNode& n : p.nodes) {
    if (!n.have || n.kind != gn::NodeKind::tv) continue;
    const std::string count = status_key(n.status, kPlaylistKey);
    const std::string shelf = status_key(n.status, kPlaylistsKey);
    if (count.empty() && shelf.empty()) continue;
    rows += "<li><a href=\"" + watch_path(n.address, 0) + "\">" + html_escape(n.status.name) +
            "</a> <small>";
    if (!count.empty()) rows += html_escape(count) + " recordings · ";
    if (!shelf.empty())
      rows += "<a href=\"" + watch_path(n.address, 0) + "#playlists\">" + html_escape(shelf) +
              " playlists</a> · ";
    rows += html_escape(status_key(n.status, "viewers")) + " watching</small></li>";
  }
  return rows.empty() ? rows : "<h3>Channels</h3><ul class=\"also\">" + rows + "</ul>";
}

std::string watch_path(const gn::Address& node, uint32_t stream) {
  return "/watch/" + html_escape(gn::to_string(node)) + "/" + std::to_string(stream);
}

bool viewer_built(const Site& site, const HubSpec& spec) { return built(site, viewer_name(spec)); }

bool player_built(const Site& site, const HubSpec& spec) { return built(site, player_name(spec)); }

bool watch_answer(const Poller& p, const HubSpec& spec, std::string_view target, int64_t now_us,
                  const Site& site, Answer& out) {
  std::string path = target_path(target);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  if (finer_answer(path, site, out) || content_answer(path, site, out, &spec)) return true;
  if (plays_maps(spec) && path == "/play") {
    if (const std::string map = query_param(target, "map"); site.free() && !map.empty()) {
      const std::string game = picked_game(spec, target);
      out = play_page(spec, (game.empty() ? "" : game + "/") + map, site);
      return true;
    }
    out = play_list(spec, site, picked_game(spec, target));
    return true;
  }
  const std::pair<std::string_view, int> kinds[] = {
      {"/watch/", 0}, {"/demo/", 1}, {"/viewer/", 2}, {"/play/", 3}, {"/join/", 4}};
  for (const auto& [prefix, kind] : kinds) {
    if (path.rfind(prefix, 0) != 0) continue;
    if (kind == 3 && !plays_maps(spec)) continue;
    const std::string_view rest = std::string_view(path).substr(prefix.size());
    out = kind == 0   ? watch_page(p, spec, rest, now_us, site)
          : kind == 1 ? demo_page(spec, rest, site)
          : kind == 2 ? viewer_file(spec, rest, site)
          : kind == 3 ? play_page(spec, rest, site)
                      : join_page(p, spec, rest, site);
    return true;
  }
  return false;
}

}  // namespace ge::hub
