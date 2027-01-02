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
#include <functional>
#include <iterator>
#include <set>
#include <utility>
#include <vector>

#include "core/json_write.hpp"
#include "hops/forward/forward.hpp"
#include "hub/archive.hpp"
#include "hub/board.hpp"
#include "hub/carry.hpp"
#include "hub/content.hpp"
#include "hub/demo_pictures.hpp"
#include "hub/files_page.hpp"
#include "hub/finer.hpp"
#include "hub/follow.hpp"
#include "hub/games.hpp"
#include "hub/link.hpp"
#include "hub/map_backends.hpp"
#include "hub/map_groups.hpp"
#include "hub/map_tiles.hpp"
#include "hub/page_parts.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/settings_page.hpp"
#include "hub/side_panel.hpp"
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
         "if(a&&b&&!a.dataset.own)a.innerHTML=b.innerHTML;});dispatchEvent(new "
         "Event(\"scores\"));}).catch(function(){});}"
         "document.addEventListener(\"visibilitychange\",live);setInterval(live," +
         std::to_string(kPageRefreshS * 1000) + ");})();</script>";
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

// What a build's name ends in when it runs in browsers without JSPI (cmake/Web.cmake).
constexpr const char* kOlder = "_older";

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

// A live stream's path made an address of the hub the page came from (carry.hpp): `wss:` on a page
// on https, where a browser refuses `ws:`. The page does it, since a proxy before the hub may
// not say what the visitor typed.
constexpr const char* kOwnAddress =
    ".map(function(a){return a.replace(/^(--(?:tv|join)=)(?=\\/live\\/)/,function(m){return "
    "m+location.protocol.replace(\"http\",\"ws\")+\"//\"+location.host;});})";

}  // namespace

std::string viewer_slot(const Site& site, const HubSpec& spec, const std::vector<std::string>& args,
                        const LoadingLook& look, const std::string& no_viewer,
                        const std::string& content, bool play, const std::string& last) {
  if (!no_viewer.empty()) return loading_stop(spec, look, no_viewer, "");
  const std::string name = play ? player_name(spec) : viewer_name(spec);
  if (!built(site, name)) {
    return loading_stop(spec, look,
                        "This hub does not serve the game's viewer yet, so the picture is not "
                        "here. Open it in the game instead.",
                        "");
  }
  std::string list;
  bool live = false;
  for (const std::string& a : args) {
    list += (list.empty() ? "" : ",") + script_str(a);
    live = live || a.find("=" + std::string(kLivePath)) != std::string::npos;
  }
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
       (live ? kOwnAddress : "") + own_files_words(site, spec, args, content) + "};</script>" +
       page_settings_script(spec) + (site.free() ? "" : finer_script(spec));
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
      "game instead.\";}"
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
       "the game. Open this page in a browser with WebGPU, or play it in the game instead.\":"
       "\"This page is not secure (plain http on \"+location.hostname+\"), and a browser draws "
       "the game only on a secure page. Open the hub at https:// or, on the hub's own machine, "
       "at http://localhost\"+(location.port?\":\"+location.port:\"\")+\"/. Or play it in the "
       "game instead.\";return;}"
       // The program waits through JSPI where the browser has it. One without (an iPhone's before
       // iOS 27) gets the copy that does without it (cmake/Web.cmake).
       "var old=!(window.WebAssembly&&WebAssembly.Suspending&&WebAssembly.promising);" +
       (built(site, name + kOlder)
            ? std::string()
            : std::string("if(old){bar.hidden=true;line.className=\"none\";line.textContent=\"This "
                          "browser is too old to draw the game. Update it (an iPhone or iPad needs "
                          "iOS 27), or open it in the game instead.\";return;}")) +
       "var script=old?\"/viewer/" + name + kOlder + ".js\":\"/viewer/" + name +
       ".js\";"
       "function start(){var "
       "s=document.createElement(\"script\");s.src=script;s.onerror=function(){line."
       "className=\"none stopped\";line.textContent=\"The viewer "
       "could not be loaded from this hub. Load the page again to "
       "retry.\";};document.body.appendChild(s);}"
       "fetch(script.replace(/js$/,\"wasm\")).then(function(r){if(!r.ok||!r.body)throw 0;"
       "total=+r.headers.get(\"X-Ge-Size\")||0;var rd=r.body.getReader();"
       "function step(){return rd.read().then(function(d){if(d.done)return;parts.push(d.value);"
       "got+=d.value.length;if(total){bar.max=total;bar.value=Math.min(got,total);}"
       "line.textContent=\"Downloading the game (once)... \"+mb(got)+(total?\" of "
       "\"+mb(total):\"\")+"
       "\" MB\";return step();});}return step();}).then(function(){var b=new Uint8Array(got),"
       "at=0;parts.forEach(function(p){b.set(p,at);at+=p.length;});Module.wasmBinary=b;"
       "bar.hidden=true;line.textContent=\"Downloaded. Starting the "
       "game...\";start();},function(){bar.hidden=true;start();});})();</script>" +
       look.tools + "</div>";
  return h + free_note(site);
}

namespace {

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
// A Watch page whose TV node has not answered yet asks again this often.
constexpr int kNodeWaitS = 3;
// A Play here page with no way into its server asks again this often: while a hub just started is
// still looking for one (`poller_looking`), and after it has said there is none.
constexpr int kLookAgainS = 3;
constexpr int kNoWayInS = 15;
constexpr const char* kLooking =
    "Looking for a way into this server. This takes a minute after the hub starts.";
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
  MapGate gate;
  if (!tv || !tv->have) {
    // A page opened as the broadcast starts: it asks again until the node has answered.
    gate.state = MapWant::fetching;
    gate.html =
        "The hub has not heard from this broadcast's node yet. The picture starts when it answers.";
    gate.refresh_s = kNodeWaitS;
  } else if (web.empty()) {
    no_viewer = "This broadcast takes no viewers in a browser; open it in the game instead.";
  }
  const std::string listed = tv && tv->have ? status_key(tv->status, kPlaylistKey) : std::string();
  const std::string shelf = tv && tv->have ? status_key(tv->status, kPlaylistsKey) : std::string();
  const bool channel = !listed.empty() || !shelf.empty();
  const std::string title = source ? source->status.name : channel ? tv->status.name : "Broadcast";
  // The match's map: one the packs lack is fetched (map_backends.hpp) while the page waits; one in
  // a folder beside them (a fetched map) is handed on as its own pack after every pack.
  std::string map_pack, content;
  const std::string game = source && spec.game_of ? spec.game_of(source->status) : std::string();
  if (source && web.size() && (several_games(site) || (site.free() && spec.map_files)) &&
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
  } else if (source && web.size() && spec.map_files && viewer_built(site, spec) &&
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
  if (tv && tv->have) {
    h +=
        "<p class=\"meta\" id=\"live-watching\">" + status_key(tv->status, "viewers") + " watching";
    if (!listed.empty()) h += " · " + html_escape(listed) + " recordings";
    if (!shelf.empty()) h += " · " + html_escape(shelf) + " playlists";
    if (!channel) h += " · " + status_key(tv->status, "delay_s") + " s behind";
    h += "</p>";
  }
  h += "</div><section class=\"stage\">";
  const LoadingLook scene{
      source ? source->status.map : std::string(), look, site.stills,
      source ? &source->status : nullptr,
      picture_tools(spec, "", false, "", look, source ? source->status.map : std::string())};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    h += gate.html;
    std::vector<std::string> args = {"--tv=" + live_path(node),
                                     "--stream=" + std::to_string(stream)};
    add_game_arg(site, game, args);
    h += viewer_slot(site, spec, args, scene, no_viewer, content, false, map_pack);
  }
  h += "<p class=\"act\"><a class=\"btn watch\" href=\"" + scheme_of(spec) + "://tv/" +
       html_escape(gn::to_string(node)) + "/" + std::to_string(stream) +
       (source ? link_query(spec, source->status) : std::string()) + "\">Watch in the game</a></p>";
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
  h +=
      "</section><aside>" +
      side_panel(source ? side_scores(spec, source->status, look, skin) : side_empty(), look, skin);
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
  std::string links;
  if (r->radar) links += "<a class=\"btn open\" href=\"/radar/" + r->sha + "\">Map</a>";
  links += save_glyph("/" + row_path(*r));
  const LoadingLook scene{r->map, game, site.stills, nullptr,
                          picture_tools(spec, links, false, "", game, r->map)};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    if (gate.state != MapWant::ready) h += gate.html;
    std::vector<std::string> args = {(r->run ? "--run=/" : "--demo=/") + row_path(*r)};
    add_game_arg(site, game, args);
    h += viewer_slot(site, spec, args, scene, no_viewer, content);
  }
  if (!r->run) {
    h += "<p class=\"act\"><a class=\"btn watch\" href=\"" + scheme_of(spec) + "://demo/" + r->sha;
    if (link_host(site.host)) h += "?hub=" + site.host;
    h += "\">Play in the game</a></p>";
  }
  std::string players = "<h3>Players</h3><ul class=\"also\">";
  for (const DemoPlayer& pl : r->players) {
    players += "<li>" + letters_html(skin, pl.name);
    if (!pl.team.empty()) players += " <small>" + html_escape(pl.team) + "</small>";
    players += "</li>";
  }
  h += "</section><aside>" + side_panel(side_empty(players + "</ul>"), game, skin) + "</aside>";
  if (const std::string shots = pictures_html(*r); !shots.empty())
    h += "<section class=\"pictures\">" + shots + "</section>";
  h += "</main>" + (gate.refresh_s > 0 ? "" : follow_script()) + foot(true);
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

// One game's maps in their groups, each group's tiles under its heading.
std::string grouped_tiles(const Site& site, const std::vector<MapGroup>& groups,
                          const std::function<MapTile(const std::string&)>& tile, int& waiting) {
  std::string h;
  for (const MapGroup& g : groups) {
    std::vector<MapTile> tiles;
    tiles.reserve(g.maps.size());
    for (const std::string& m : g.maps) tiles.push_back(tile(m));
    h += "<section class=\"mapgroup\">";
    if (!g.name.empty()) h += "<h4>" + g.name + "</h4>";
    h += map_tiles(site.stills, tiles, waiting) + "</section>";
  }
  return h;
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
    h += "<section class=\"mapgame\">";
    if (only.empty()) h += "<h3>" + html_escape(g.name) + "</h3>";
    if (f.state != FilesState::open) {
      if (f.state == FilesState::opening) waiting++;  // the page looks again
      h += "<p class=\"none\">" +
           (f.state == FilesState::opening ? std::string(kOpening) : html_escape(f.why)) +
           "</p></section>";
      continue;
    }
    h += grouped_tiles(
             site, map_groups(*f.maps, g.popular_maps, g.built_in_maps),
             [&](const std::string& m) { return MapTile{g.id, m, "/play/" + g.id + "/" + m}; },
             waiting) +
         "</section>";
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
    const auto tile = [&](const std::string& m) {
      std::string game;  // the first whose content holds it
      for (const std::string& g : spec.games)
        if (game.empty() && site.stills && site.stills->holds(g, m)) game = g;
      games.insert(game);
      return MapTile{game, m, "/play/" + m};
    };
    if (site.free()) h += own_map_form(site, only);
    const std::string shown =
        lists +
        grouped_tiles(site, map_groups(maps, spec.popular_maps, spec.built_in_maps), tile, waiting);
    if (!shown.empty())
      h += map_search_field() + map_list_open(waiting > 0) + shown + map_list_shut();
  }
  h += "</main>" + foot();
  h.insert(0, head(spec, "Play", false));
  std::string links;
  // With a script the list takes its pictures in as they come (map_groups.hpp).
  if (waiting > 0)
    links += "<noscript><meta http-equiv=\"refresh\" content=\"" + std::to_string(kMapPicturesS) +
             "\"></noscript>";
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
  h += viewer_slot(site, spec, args,
                   {title, look, site.stills, nullptr,
                    picture_tools(spec, "", true, play_buttons(spec, true), look, title)},
                   no_viewer, content, true);
  h += "<p class=\"small\">Click the picture to play: W A S D move, the mouse looks, the left "
       "button fires, SPACE jumps, 1 to 8 or the wheel pick a weapon, TAB shows the scores, "
       "Escape lets the mouse go. On a phone or a tablet the left thumb walks, the right one "
       "looks, and the round buttons at the right fire, jump and change weapon.</p>";
  h += "</section><aside>" + side_panel(side_empty(), look, skin) +
       "<h3>Other maps</h3><ul class=\"also\">";
  for (const MapGroup& g : played ? map_groups(maps, played->popular_maps, played->built_in_maps)
                                  : map_groups(maps, spec.popular_maps, spec.built_in_maps))
    for (const std::string& m : g.maps)
      if (m != map)
        h += "<li><a href=\"" + at + html_escape(m) + "\">" + html_escape(m) + "</a></li>";
  h += "</ul></aside></main>" + follow_script() + foot();
  return worn(skin, look, html(200, std::move(h), 3600));
}

// `/join/{host:port}`: the game server played in the page, through a forwarder that takes pages
// (its WebTransport endpoint, the certificate trusted by the hash its record names), with the
// pack of the map the server is on.
Answer join_page(const Poller& p, const HubSpec& spec, std::string_view rest, int64_t now_us,
                 const Site& site) {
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
        "cannot be played here. Join it in the game instead.";
  } else {
    // WebTransport first; the WebSocket for a browser without it (the page tries them in turn).
    const std::string to = "/play?to=" + gn::to_string(server);
    const std::string wt = status_key(fwd->status, ge::forward::kWebTransportKey);
    const std::string cert = ge::forward::status_cert(fwd->status);
    const std::string ws = status_key(fwd->status, ge::forward::kWebSocketKey);
    if (!wt.empty() && !cert.empty())
      args = {"--join=https://" + host_of(fwd->address) + ":" + wt + to, "--cert=" + cert};
    if (!ws.empty()) args.push_back("--join=" + live_path(fwd->address, server));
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
  if (fwd == nullptr && built(site, player_name(spec))) {
    gate = {};
    gate.refresh_s = kNoWayInS;
    if (poller_looking(p, now_us)) {
      gate.state = MapWant::fetching;
      gate.html = kLooking;
      gate.refresh_s = kLookAgainS;
    }
  }
  const std::string content = packed ? content_path(pack.sha) : "";
  const std::string look = skin_game(spec, site.stills, s);
  const GameSkin* skin = site.stills ? site.stills->skin(look) : nullptr;
  const std::string top = head(spec, said_name(skin, s.name), false);
  std::string h = top + nav(spec, "") + watch_main();
  h += "<div class=\"head\"><h2>" + letters_html(skin, s.name) + "</h2>";
  h += "<p class=\"meta\"><b>" + html_escape(s.mode.empty() ? "-" : s.mode) + "</b> · " +
       html_escape(s.map) + "</p></div><section class=\"stage\">";
  const LoadingLook scene{s.map, look, site.stills, &s,
                          picture_tools(spec, "", true, play_buttons(spec, false), look, s.map)};
  if (gate.state == MapWant::fetching) {
    h += loading_wait(spec, scene, {gate.html, gate.bytes, gate.total});
  } else {
    if (gate.state != MapWant::ready) h += gate.html;
    h += viewer_slot(site, spec, args, scene, no_viewer, content, true);
  }
  h += "<p class=\"act\"><a class=\"btn\" href=\"" + scheme_of(spec) + "://join/" +
       html_escape(gn::to_string(server)) + link_query(spec, s) + "\">Join in the game</a></p>";
  h += "<p class=\"small\">Click the picture to play: W A S D move, the mouse looks, the left "
       "button fires, SPACE jumps, 1 to 8 or the wheel pick a weapon, TAB shows the scores, "
       "Escape lets the mouse go. On a phone or a tablet the left thumb walks, the right one "
       "looks, and the round buttons at the right fire, jump and change weapon.</p>";
  h += "</section><aside>" + side_panel(side_scores(spec, s, look, skin), look, skin) +
       "</aside></main>" + follow_script() + foot(true);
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

std::string preview_viewer(const Site& site, const HubSpec& spec, std::vector<std::string> args,
                           const std::string& game, const std::string& map,
                           const std::string& content) {
  add_game_arg(site, game, args);
  return viewer_slot(site, spec, args, {map, game, site.stills, nullptr}, "", content);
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
  if (side_answer(spec, site.stills, target, out)) return true;
  if (finer_answer(path, site, out) || content_pak_answer(target, site, out) ||
      content_answer(path, site, out, &spec))
    return true;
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
                      : join_page(p, spec, rest, now_us, site);
    return true;
  }
  return false;
}

}  // namespace ge::hub
