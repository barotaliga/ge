// The panel beside the picture, defined (side_panel.hpp).
//
// ge:summary The panel beside the hub's picture defined: its tabs, the log's script, `/side`
// ge:keywords hub side-panel tabs scores log-tab match-log side_panel side_answer autoscroll
// ge:skill net
// ge:test tests/hub_side_panel_test.cpp
#include "hub/side_panel.hpp"

#include <cstdint>
#include <vector>

#include "hub/api.hpp"
#include "hub/board.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/stills.hpp"
#include "net/status.hpp"

namespace ge::hub {

namespace {

// `line` is letters_html (skin.cpp) in the page: a glyph an element by its byte, `^digit` a colour
// where the sheet is only a shape. Its spaces are the page's own, so a long line breaks at them.
constexpr const char* kScript = R"js(<script>(function(){
var side=document.getElementById("side"),tabs=document.getElementById("side-tabs"),
scores=document.getElementById("live-score"),log=document.getElementById("game-log"),
list=log.querySelector("ol"),none=log.querySelector("p"),newest=log.querySelector("button"),
box=log.querySelector("div"),ts=document.getElementById("tab-scores"),
tl=document.getElementById("tab-log"),view=document.getElementById("view"),end=true;
function down(){end=true;newest.hidden=true;box.scrollTop=box.scrollHeight;}
function pick(l){scores.hidden=l;log.hidden=!l;ts.setAttribute("aria-selected",!l);
tl.setAttribute("aria-selected",l);ts.tabIndex=l?-1:0;tl.tabIndex=l?0:-1;if(l&&end)down();}
function press(l){pick(l);try{localStorage.setItem("side",l?"log":"scores");}catch(e){}
if(view)view.focus({preventScroll:true});}
ts.onclick=function(){press(false);};tl.onclick=function(){press(true);};
tabs.onkeydown=function(e){if(e.key!="ArrowLeft"&&e.key!="ArrowRight")return;
var l=log.hidden;press(l);(l?tl:ts).focus();e.preventDefault();};
box.onscroll=function(){if(log.hidden)return;
end=box.scrollTop+box.clientHeight>=box.scrollHeight-24;if(end)newest.hidden=true;};
newest.onclick=function(){down();if(view)view.focus({preventScroll:true});};
new ResizeObserver(function(){if(end&&!log.hidden)down();}).observe(box);
function bytes(h){var b=new Uint8Array(h.length/2);
for(var i=0;i<b.length;i++)b[i]=parseInt(h.substr(2*i,2),16);return b;}
function line(hex){var kind=side.dataset.letters,b=bytes(hex);
if(!kind)return document.createTextNode(new TextDecoder().decode(b));
var s=document.createElement("span"),w=null,c="",said="";s.className="gl";
for(var i=0;i<b.length;i++){var g=b[i];
if(kind=="tint"&&g==94&&i+1<b.length&&b[i+1]!=94){c=" c"+((b[i+1]-48)&7);i++;continue;}
var t=(g&127)>31?String.fromCharCode(g&127):" ";said+=t;var e=document.createElement("i");
if((g&127)==32){w=null;s.appendChild(document.createTextNode(" "));continue;}
if(!w){w=document.createElement("b");s.appendChild(w);}
e.className="g"+(g<16?"0":"")+g.toString(16)+c;e.textContent=t;w.appendChild(e);}
s.setAttribute("role","img");s.setAttribute("aria-label",said);return s;}
addEventListener("gamelog",function(e){var d=e.detail,l=document.createDocumentFragment();
if(tabs.hidden){tabs.hidden=false;var k="";try{k=localStorage.getItem("side");}catch(x){}
pick(k=="log");}
while(list.children.length>d.keep)list.removeChild(list.lastChild);
d.lines.forEach(function(x){var li=document.createElement("li");
if(x[0]>=0){var t=document.createElement("time"),s=x[0]%60;
t.textContent=Math.floor(x[0]/60)+":"+(s<10?"0":"")+s;li.appendChild(t);}
var p=document.createElement("span");p.appendChild(line(x[1]));li.appendChild(p);l.appendChild(li);});
list.appendChild(l);none.hidden=list.children.length>0;
if(end||!list.children.length){if(!log.hidden)down();}else if(d.lines.length)newest.hidden=false;});
var want="",busy=false;
function ask(){if(busy||!want)return;var r=want;want="";busy=true;
fetch("/side?game="+encodeURIComponent(side.dataset.game)+"&r="+r).then(function(a){
return a.ok?a.text():"";}).then(function(t){
var n=new DOMParser().parseFromString(t,"text/html").getElementById("live-score");
if(n){scores.dataset.own="1";scores.innerHTML=n.innerHTML;dispatchEvent(new Event("scores"));}})
.catch(function(){}).then(function(){setTimeout(function(){busy=false;ask();},1000);});}
addEventListener("gamescores",function(e){want=e.detail;ask();});
})();</script>)js";

}  // namespace

std::string side_empty(const std::string& instead) {
  return "<div id=\"live-score\">" + instead + "</div>";
}

std::string side_panel(const std::string& scores, std::string_view game, const GameSkin* skin) {
  const auto tab = [](const char* id, const char* of, const char* words, bool on) {
    return std::string("<button type=\"button\" role=\"tab\" id=\"") + id + "\" aria-controls=\"" +
           of + "\" aria-selected=\"" + (on ? "true" : "false") + "\">" + words + "</button>";
  };
  return "<div class=\"side\" id=\"side\" data-game=\"" + html_escape(game) + "\" data-letters=\"" +
         (skin == nullptr ? ""
          : skin->tint    ? "tint"
                          : "own") +
         "\"><div class=\"tabs\" id=\"side-tabs\" role=\"tablist\" hidden>" +
         tab("tab-scores", "live-score", "Scores", true) +
         tab("tab-log", "game-log", "Log", false) + "</div>" + scores +
         "<div class=\"log\" id=\"game-log\" role=\"tabpanel\" aria-labelledby=\"tab-log\" hidden>"
         "<div class=\"lines\" tabindex=\"0\"><p class=\"none\">Nothing has happened yet.</p>"
         "<ol></ol></div><button class=\"btn newest\" type=\"button\" "
         "hidden>Newest</button></div>" +
         kScript + "</div>";
}

bool side_answer(const HubSpec& spec, const Stills* stills, std::string_view target, Answer& out) {
  if (target_path(target) != "/side") return false;
  const std::string hex = query_param(target, "r"), game = query_param(target, "game");
  std::vector<uint8_t> bytes;
  const auto digit = [](char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
  };
  bool ok = !hex.empty() && hex.size() % 2 == 0;
  for (size_t i = 0; ok && i < hex.size(); i += 2) {
    const int hi = digit(hex[i]), lo = digit(hex[i + 1]);
    ok = hi >= 0 && lo >= 0;
    bytes.push_back(static_cast<uint8_t>(hi * 16 + lo));
  }
  net::Status s;
  if (!ok || !net::status_read(bytes.data(), bytes.size(), s)) {
    out = html(400, "<p>/side takes r=, a match's status record in hex, and game=</p>", 0);
    return true;
  }
  out = html(200, side_scores(spec, s, game, stills ? stills->skin(game) : nullptr), 0);
  return true;
}

}  // namespace ge::hub
