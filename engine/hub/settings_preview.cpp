// The Settings page's live preview, defined (settings_preview.hpp).
//
// ge:summary The preview's choice of game and map, its HTML, its script and its place on the page
// ge:keywords hub settings-page preview template viewer sample sticky
// ge:skill net
// ge:test tests/hub_settings_preview_test.cpp
#include "hub/settings_preview.hpp"

#include <vector>

#include "hub/content.hpp"
#include "hub/games.hpp"
#include "hub/pick_window.hpp"
#include "hub/watch.hpp"

namespace ge::hub {

PreviewOf preview_of(const HubSpec& spec, const Site& site, std::string_view target) {
  if (!spec.preview_map) return {};
  const std::string game = query_param(target, "game"), map = query_param(target, "map");
  if (!several_games(site)) {
    return {"", map_name_ok(map) ? map : spec.preview_map(site.content, "")};
  }
  PreviewOf first;
  for (const HubGame& g : hub_plays(spec)) {
    const GameFiles files = site.games->files(g.id);
    if (files.state != FilesState::open) continue;
    std::string shown = spec.preview_map(site.content, g.id);
    if (shown.empty()) continue;  // the game's viewer draws no preview
    if (g.id == game) return {g.id, map_name_ok(map) ? map : shown};
    if (first.map.empty()) first = {g.id, std::move(shown)};
  }
  return first;
}

std::string preview_html(const HubSpec& spec, const Site& site, const PreviewOf& of) {
  if (of.map.empty()) return "";
  // The row whose picture stands in: the first that has one of this game.
  std::string row, whose;
  for (const HubSetting& s : spec.page_settings)
    if (row.empty() && s.pictures) {
      whose = pick_game(spec, s, of.game, site.picks);
      if (!whose.empty() && (of.game.empty() || whose == of.game)) row = s.name;
    }
  std::string h =
      "<div class=\"preview\" id=\"preview\" role=\"img\" aria-label=\"The game with "
      "these settings\"";
  if (!row.empty())
    h += " data-row=\"" + html_escape(row) + "\" data-at=\"/pick/" + html_escape(whose) + "/" +
         html_escape(row) + "/\"";
  h += ">";
  ContentPack pack;
  std::string why, map = of.map;
  bool packed = false;
  if (viewer_built(site, spec)) {
    packed = map_content(site, spec, map, pack, why, of.game, PackUse::preview);
    // A map the visitor came from that this hub has not got (a match elsewhere): the game's own.
    const std::string own = packed ? map : spec.preview_map(site.content, of.game);
    if (own != map)
      packed = map_content(site, spec, map = own, pack, why, of.game, PackUse::preview);
  }
  if (!packed && row.empty()) return "";
  h += "<img class=\"sample\" alt=\"\" hidden>";
  if (packed) {
    std::vector<std::string> args = {"--preview", "--map=" + map};
    h += "<template>" +
         preview_viewer(site, spec, std::move(args), of.game, map, content_path(pack.sha)) +
         "</template>";
  }
  return h + "</div>";
}

std::string_view preview_script() {
  return R"js(<script>var gePreview=(function(){var box=document.getElementById("preview"),told=null,
rows=[].slice.call(document.querySelectorAll("[data-name]")),still=box&&box.querySelector(".sample"),
place=box&&box.querySelector("template"),seen="",asked="";
function values(t){var v={};rows.forEach(function(r){v[r.dataset.name]=gePrefs.get(t,r.dataset.name);});return v;}
// The picture that stands in while the game does not draw: asked for again while it is being made.
function sample(t){var u=box.dataset.at;if(!u||box.querySelector(".drawn"))return;
u+=encodeURIComponent(gePrefs.get(t,box.dataset.row))+".png";if(u==asked)return;asked=u;
(function ask(){fetch(u).then(function(r){if(u!=asked)return;if(r.status==200){still.src=u;still.hidden=false;}
else if(r.status==202)setTimeout(ask,1500);else still.hidden=true;}).catch(function(){});})();}
// `t`: a whole config. Every row that stands otherwise than the game was last told goes to it.
function show(t){if(!box)return;sample(t);if(!told)return;var now=values(t);
for(var n in now)if(!gePrefs.same(now[n],told[n])&&now[n]!=="")Module.geCommands.push(n+' "'+now[n]+'"');
told=now;}
function start(t){var c=navigator.connection;if(!place||told||document.hidden||!window.isSecureContext||
!navigator.gpu||(c&&c.saveData))return;box.appendChild(document.importNode(place.content,true));
Module.geConfig=t;told=values(t);}
if(box){var kept=function(){return document.getElementById("config").value;};
document.addEventListener("visibilitychange",function(){start(kept());});
addEventListener("load",function(){start(kept());});
var high=function(){var h=document.querySelector("header");
document.documentElement.style.setProperty("--head",(h?h.offsetHeight:0)+"px");};
high();addEventListener("resize",high);
// A choice under the pointer is tried on; a window that closes or is left puts the kept one back.
[].forEach.call(document.querySelectorAll("dialog.window"),function(w){
var s=document.querySelector('select[data-window="'+w.id+'"]');if(!s)return;
function back(){if(seen!==""){seen="";show(kept());}}
w.addEventListener("pointerover",function(e){if(e.pointerType=="touch")return;
var c=e.target.closest(".choice"),v=c?c.querySelector("input").value:"";if(!c){back();return;}
if(v===seen)return;seen=v;show(gePrefs.put(kept(),s.dataset.name,v));});
w.addEventListener("pointerleave",back);w.addEventListener("close",back);
new MutationObserver(function(){if(w.open)box.scrollIntoView({block:"start"});})
.observe(w,{attributes:true,attributeFilter:["open"]});});}
return{show:show};})();</script>)js";
}

std::string_view preview_css() {
  return R"css(/* the settings' preview (settings_preview.cpp): beside the rows, in view as they scroll; on a
   phone over them */
main.prefs:has(>.preview){max-width:var(--wide,1280px);display:grid;grid-template-columns:minmax(0,1.35fr) minmax(0,1fr);
gap:0 28px;align-items:start}
main.prefs:has(>.preview)>:is(h2,h2+p){grid-column:1/-1}
.preview{position:sticky;top:calc(var(--head,64px) + 12px);scroll-margin-top:calc(var(--head,64px) + 12px);z-index:3;
aspect-ratio:16/9;background:#000;border-radius:var(--radius);overflow:hidden;box-shadow:0 0 0 1px var(--line)}
.preview .viewer{border-radius:0;box-shadow:none}.preview>:not(.viewer,.sample){display:none}
.preview .sample{position:absolute;inset:0;z-index:1;width:100%;height:100%;object-fit:cover}
.preview .sample[hidden],.preview:has(.drawn) .sample{display:none}.preview .load{z-index:2}
.preview .load:has(.stopped){background:rgba(0,0,0,.6);padding:10px}
.prefs>.rows{min-width:0}.prefs>.rows>form{margin-top:0}
.skin .preview{border-radius:0}
/* a pick window leaves the picture in sight */
@media (min-width:901px){body:has(.preview) dialog.window{width:min(42vw,640px);margin:auto 12px auto auto}
body:has(.preview) dialog.window::backdrop{background:none}
body:has(.preview) .choices{grid-template-columns:repeat(auto-fill,minmax(min(100%,200px),1fr))}}
@media (max-width:900px){main.prefs:has(>.preview){grid-template-columns:minmax(0,1fr);gap:16px}
.preview{top:var(--head,64px);scroll-margin-top:var(--head,64px);margin:0 -16px;border-radius:0}
body:has(.preview) dialog.window{width:100%;max-width:100%;margin:auto 0 0;border-radius:var(--radius) var(--radius) 0 0;
max-height:calc(100vh - 56.25vw - var(--head,64px) - 8px);max-height:calc(100dvh - 56.25vw - var(--head,64px) - 8px)}
body:has(.preview) dialog.window::backdrop{background:none}
body:has(.preview) .choices{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}}
@media (max-width:900px) and (orientation:landscape){.preview{position:relative;top:0}
body:has(.preview) dialog.window{max-height:calc(100dvh - 24px)}}
)css";
}

}  // namespace ge::hub
