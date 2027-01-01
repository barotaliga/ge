// The page's half of following, defined (follow.hpp).
//
// ge:summary The hub's followed player marked, his name a button, the Auto button: the script
// ge:keywords hub follow_script track_button auto-track page-follow-ask tracking-event
// ge:skill net
// ge:test tests/hub_follow_test.cpp
#include "hub/follow.hpp"

namespace ge::hub {

std::string track_button() {
  // A figure in a viewfinder, and the word: the picture alone would say too little.
  return "<button class=\"btn glyph track\" type=\"button\" id=\"track\" aria-pressed=\"false\" "
         "aria-label=\"Auto tracking\" hidden><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\">"
         "<path d=\"M3 8V3h5M16 3h5v5M21 16v5h-5M8 21H3v-5M12 6.5a2.5 2.5 0 1 0 0 5 2.5 2.5 0 0 "
         "0 0-5zM7 18c.4-2.9 2.4-4 5-4s4.6 1.1 5 4\"/></svg><span>Auto</span></button>";
}

std::string follow_script() {
  return R"js(<script>(function(){
var b=document.getElementById("track"),view=document.getElementById("view"),
who=document.documentElement.dataset.following||"",auto="none",names=false,at="";
function all(){return document.querySelectorAll("#live-score [data-p]");}
function face(e){return e.querySelector(".who")||e;}
function mark(){all().forEach(function(e){var on=who!=""&&e.dataset.p==who,f=face(e);
e.classList.toggle("on",on);e.classList.toggle("can",names);
if(!names){f.removeAttribute("role");f.removeAttribute("tabindex");f.removeAttribute("aria-pressed");
f.removeAttribute("aria-label");e.removeAttribute("title");return;}
var l=f.querySelector("[aria-label]"),n=l?l.getAttribute("aria-label"):f.textContent;
f.setAttribute("role","button");f.tabIndex=0;f.setAttribute("aria-pressed",on);
f.setAttribute("aria-label",(on?"Following ":"Follow ")+n.trim());
e.title=on?"Following":"Follow this player";});}
function show(){if(!b)return;var on=auto=="on";b.hidden=auto=="none";b.setAttribute("aria-pressed",on);
b.title=on?"Auto tracking: on. The camera picks whom to follow":
"Auto tracking: off. Press to let the camera pick whom to follow";}
function ask(w){if(window.Module)Module.geFollow=w;}
function back(){if(view)view.focus({preventScroll:true});}
if(b)b.onclick=function(){ask(auto=="on"?"hand":"auto");back();};
function row(e){return names&&e.target.closest?e.target.closest("#live-score [data-p]"):null;}
document.addEventListener("click",function(e){var r=row(e);if(r){ask(r.dataset.p);back();}});
document.addEventListener("keydown",function(e){if(e.key!="Enter"&&e.key!=" ")return;
var r=row(e);if(!r)return;e.preventDefault();if(!e.repeat)ask(r.dataset.p);});
document.addEventListener("focusin",function(e){var r=row(e);at=r?r.dataset.p:"";});
addEventListener("following",function(e){who=e.detail;mark();});
addEventListener("tracking",function(e){auto=e.detail.auto;names=e.detail.names;mark();show();});
addEventListener("scores",function(){mark();if(!at||document.activeElement!=document.body)return;
all().forEach(function(e){if(e.dataset.p==at&&document.activeElement==document.body)
face(e).focus({preventScroll:true});});});
mark();})();</script>)js";
}

}  // namespace ge::hub
