// The pages' controls, defined (controls.hpp).
//
// ge:summary The hub controls' rules and script: the slider's fill, the dropdown's list, windows
// ge:keywords hub controls slider checkbox dropdown listbox dialog window script css typeahead
// ge:skill net
// ge:test tests/hub_controls_test.cpp
#include "hub/controls.hpp"

#include "hub/pages.hpp"

namespace ge::hub {

std::string_view controls_css() {
  return R"css(/* the controls (controls.hpp) */
:root{--rail:color-mix(in srgb,var(--ink) 24%,transparent);--field:color-mix(in srgb,var(--ink) 7%,var(--panel))}
input[type=range]{-webkit-appearance:none;appearance:none;background:none;border:0;padding:0;margin:0;height:24px;
min-width:0;cursor:pointer;--thumb:16px;--fill:calc(var(--thumb)/2 + (100% - var(--thumb))*var(--at,0));
--bar:linear-gradient(90deg,var(--accent) var(--fill),var(--rail) var(--fill))}
input[type=range]::-webkit-slider-runnable-track{height:4px;border-radius:2px;background:var(--bar)}
input[type=range]::-moz-range-track{height:4px;border-radius:2px;background:var(--bar)}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:var(--thumb);height:var(--thumb);margin-top:-6px;
border:0;border-radius:50%;background:var(--accent)}
input[type=range]::-moz-range-thumb{width:var(--thumb);height:var(--thumb);border:0;border-radius:50%;background:var(--accent)}
input[type=range]:focus{outline:0}
input[type=range]:focus-visible::-webkit-slider-thumb{outline:2px solid var(--ink);outline-offset:2px}
input[type=range]:focus-visible::-moz-range-thumb{outline:2px solid var(--ink);outline-offset:2px}
input[type=checkbox]{-webkit-appearance:none;appearance:none;flex:none;width:22px;height:22px;margin:0;padding:0;
display:inline-grid;place-items:center;vertical-align:middle;cursor:pointer;border-radius:6px;
border:1px solid var(--rail);background:var(--field)}
input[type=checkbox]::before{content:"";width:14px;height:14px;background:var(--accent-ink);
clip-path:polygon(12% 48%,0 62%,38% 96%,100% 20%,86% 8%,37% 68%);opacity:0}
input[type=checkbox]:checked{background:var(--accent);border-color:var(--accent)}
input[type=checkbox]:checked::before{opacity:1}
input[type=checkbox]:hover:enabled,.pick:hover:enabled{border-color:var(--accent)}
input[type=checkbox]:focus-visible,.pick:focus-visible,.choice:has(:focus-visible){outline:2px solid var(--accent);outline-offset:2px}
select,.pick{-webkit-appearance:none;appearance:none;font:inherit;color:var(--ink);background:var(--field);
border:1px solid var(--rail);border-radius:10px;padding:8px 32px 8px 12px;text-align:left;cursor:pointer;
position:relative;min-width:0;max-width:100%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.pick::after{content:"";position:absolute;right:14px;top:50%;width:7px;height:7px;margin-top:-6px;
border:solid currentColor;border-width:0 2px 2px 0;transform:rotate(45deg);opacity:.7}
.pick[aria-expanded=true]::after{transform:rotate(225deg);margin-top:-1px}
select.faced{display:none}
.picks{position:fixed;z-index:40;margin:0;padding:5px;list-style:none;overflow:auto;overscroll-behavior:contain;
background:var(--panel);color:var(--ink);border:1px solid var(--rail);border-radius:10px;
box-shadow:0 18px 50px -12px rgba(0,0,0,.7);font-size:15px}
.picks li{padding:8px 30px 8px 10px;border-radius:6px;cursor:pointer;min-height:1.45em;overflow-wrap:anywhere;position:relative}
.picks li.at{background:color-mix(in srgb,var(--accent) 22%,transparent)}
.picks li[aria-selected=true]{font-weight:600}
.picks li[aria-selected=true]::after{content:"";position:absolute;right:12px;top:50%;width:5px;height:10px;margin-top:-8px;
border:solid var(--accent);border-width:0 2px 2px 0;transform:rotate(45deg)}
:is(input,select,.pick):disabled{cursor:not-allowed}
.prefs label:has([data-name]:disabled){color:var(--dim);cursor:not-allowed}
.prefs label:has([data-name]:disabled)>:not(span),:is(input,.pick):disabled:not(.prefs *){opacity:.38;filter:grayscale(1)}
.prefs small.off{display:none}.prefs label:has([data-name]:disabled) small.off{display:block;color:var(--hot)}
progress{-webkit-appearance:none;appearance:none;border:0;height:4px;border-radius:2px;overflow:hidden;background:var(--rail)}
progress::-webkit-progress-bar{background:var(--rail)}progress::-webkit-progress-value{background:var(--accent)}
progress::-moz-progress-bar{background:var(--accent)}
progress:indeterminate{background:var(--rail) linear-gradient(90deg,transparent,var(--accent),transparent) 0 0/40% 100% no-repeat;
animation:slide 1.4s ease-in-out infinite alternate}progress:indeterminate::-webkit-progress-bar{background:none}
progress:indeterminate::-moz-progress-bar{background:none}@keyframes slide{to{background-position:100% 0}}
/* a window over the page */
dialog.window{width:min(980px,calc(100vw - 24px));max-width:none;max-height:calc(100vh - 24px);max-height:calc(100dvh - 24px);
padding:0;margin:auto;overflow:auto;overscroll-behavior:contain;color:var(--ink);background:var(--panel);border:1px solid var(--rail);
border-radius:var(--radius);box-shadow:0 30px 90px rgba(0,0,0,.8)}
dialog.window::backdrop{background:rgba(0,0,0,.72)}html:has(dialog[open]){overflow:hidden}
.window>form{position:sticky;top:0;z-index:2;display:flex;align-items:center;justify-content:space-between;gap:12px;
padding:12px 12px 12px 18px;background:var(--panel);border-bottom:1px solid var(--line)}
.window>form h2{font-size:20px;margin:0}.window>div{padding:16px 18px 20px}
.choices{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,290px),1fr));gap:14px}
.choice{display:block;position:relative;cursor:pointer;border:2px solid var(--line);border-radius:12px;overflow:hidden;
background:var(--panel2)}.choice:hover{border-color:var(--rail)}.choice:has(:checked){border-color:var(--accent)}
.choice input{position:absolute;opacity:0;width:1px;height:1px}
.choice .look{display:block;aspect-ratio:16/9;background:#000}.choice img{display:block;width:100%;height:100%;object-fit:cover}
.choice .look:not(:has(img[src]))::after{content:"";display:block;width:22px;height:22px;position:absolute;left:calc(50% - 11px);
top:calc(50% - 30px);border-radius:50%;border:3px solid #fff3;border-top-color:#fffc;animation:turn 1s linear infinite}
.choice.none .look{display:none}@keyframes turn{to{transform:rotate(1turn)}}
.choice b{display:flex;align-items:center;gap:10px;padding:10px 12px;font-weight:600}
.choice b::before{content:"";flex:none;width:12px;height:12px;border-radius:50%;border:2px solid var(--rail)}
.choice:has(:checked) b::before{background:var(--accent);border-color:var(--accent);box-shadow:inset 0 0 0 2px var(--panel2)}
.skin :is(input[type=checkbox],.pick,.picks,.picks li,.choice),.skin dialog.window{border-radius:0}
.skin input[type=range]{--thumb:12px}.skin input[type=range]::-webkit-slider-thumb{border-radius:0;height:18px;margin-top:-7px}
.skin input[type=range]::-moz-range-thumb{border-radius:0;height:18px}
/* the volume, white on the picture */
.tools .sound input::-webkit-slider-thumb{height:12px;margin-top:-4px;border-radius:50%}
.tools .sound input::-moz-range-thumb{height:12px;border-radius:50%}
@media (prefers-reduced-motion:reduce){.choice .look::after{animation:none!important}}
@media (forced-colors:active){input[type=range],input[type=checkbox]{-webkit-appearance:auto;appearance:auto}
input[type=checkbox]::before{display:none}.picks li.at{outline:2px solid Highlight}.choice:has(:checked){outline:3px solid Highlight}}
)css";
}

std::string_view controls_script() {
  return R"js((function(){
var list=null,open=null,at=-1,typed="",typedAt=0,ids=0;
function each(q,f){[].forEach.call(document.querySelectorAll(q),f);}
function id(el){return el.id||(el.id="c"+(++ids));}
// Drawn again whenever its value changes: by the visitor, by a script, by the browser going back.
function follow(el,draw){var own=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(el),"value");
Object.defineProperty(el,"value",{configurable:true,get:function(){return own.get.call(el);},
set:function(v){own.set.call(el,v);draw();}});
el.addEventListener("input",draw);el.addEventListener("change",draw);addEventListener("pageshow",draw);
new MutationObserver(draw).observe(el,{attributes:true,attributeFilter:["disabled"]});draw();}
function put(s,v){if(s.value===v)return;s.value=v;
["input","change"].forEach(function(e){s.dispatchEvent(new Event(e,{bubbles:true}));});}

each("input[type=range]",function(r){follow(r,function(){var lo=+r.min||0,hi=r.max===""?100:+r.max;
r.style.setProperty("--at",hi>lo?(r.value-lo)/(hi-lo):0);});});

function shut(){if(!list)return;list.remove();open.setAttribute("aria-expanded","false");
open.removeAttribute("aria-activedescendant");list=open=null;}
function move(i){var l=list.children;if(!l.length)return;i=Math.max(0,Math.min(l.length-1,i));
if(l[at])l[at].className="";at=i;l[i].className="at";open.setAttribute("aria-activedescendant",l[i].id);
if(l[i].offsetTop<list.scrollTop)list.scrollTop=l[i].offsetTop-5;
else if(l[i].offsetTop+l[i].offsetHeight>list.scrollTop+list.clientHeight)
list.scrollTop=l[i].offsetTop+l[i].offsetHeight-list.clientHeight+5;}
function take(s,i){var o=s.options[i];shut();if(o)put(s,o.value);}
function show(s,f){shut();open=f;at=-1;list=document.createElement("ul");list.className="picks";
list.setAttribute("role","listbox");id(list);
[].forEach.call(s.options,function(o,i){var li=document.createElement("li");li.textContent=o.text;
li.setAttribute("role","option");li.setAttribute("aria-selected",i==s.selectedIndex);id(li);
li.onclick=function(){take(s,i);};li.onpointermove=function(){if(at!=i)move(i);};list.appendChild(li);});
list.onmousedown=function(e){e.preventDefault();};
(f.closest("dialog")||document.body).appendChild(list);
var r=f.getBoundingClientRect(),under=innerHeight-r.bottom-12,over=r.top-12,up=under<220&&over>under,
most=Math.min(360,up?over:under);list.style.minWidth=r.width+"px";list.style.maxWidth=innerWidth-16+"px";
list.style.maxHeight=most+"px";
list.style.left=Math.max(8,Math.min(r.left,innerWidth-list.offsetWidth-8))+"px";
list.style.top=(up?r.top-4-list.offsetHeight:r.bottom+4)+"px";
f.setAttribute("aria-controls",list.id);f.setAttribute("aria-expanded","true");f.focus();
move(Math.max(0,s.selectedIndex));}
// Letters typed go to the next choice that starts so.
function find(s,c,from){var now=Date.now();typed=now-typedAt>700?c:typed+c;typedAt=now;
var n=s.options.length,i,k,same=typed.split("").every(function(x){return x==typed[0];}),
w=same?typed[0]:typed;for(i=0;i<n;i++){k=(from+(same?1:0)+i)%n;
if(s.options[k].text.toLowerCase().indexOf(w)===0)return k;}return -1;}
function keys(s,f,e){var k=e.key,c=k.length==1&&k!=" "&&!e.ctrlKey&&!e.metaKey&&!e.altKey,to;
if(c){to=find(s,k.toLowerCase(),list?at:Math.max(0,s.selectedIndex));
if(to>=0){if(list)move(to);else put(s,s.options[to].value);}e.preventDefault();return;}
if(!list){if(k=="ArrowDown"||k=="ArrowUp"||k=="Enter"||k==" "){e.preventDefault();show(s,f);}return;}
if(k=="Tab"){take(s,at);return;}
if(k=="Enter"||k==" ")take(s,at);else if(k=="Escape")shut();else if(k=="ArrowDown")move(at+1);
else if(k=="ArrowUp")move(at-1);else if(k=="Home")move(0);else if(k=="End")move(s.options.length-1);
else if(k=="PageDown")move(at+8);else if(k=="PageUp")move(at-8);else return;
e.preventDefault();e.stopPropagation();}

each("select",function(s){var f=document.createElement("button"),l=s.closest("label"),
w=s.dataset.window&&document.getElementById(s.dataset.window),name=l&&l.querySelector("span");
f.type="button";f.className="pick";id(f);if(s.title)f.title=s.title;
if(name)f.setAttribute("aria-labelledby",id(name)+(w?" "+f.id:""));
else if(!w)f.setAttribute("aria-label",s.getAttribute("aria-label")||s.name);
f.setAttribute("aria-haspopup",w?"dialog":"listbox");
if(!w){f.setAttribute("role","combobox");f.setAttribute("aria-expanded","false");
f.style.minWidth=Math.ceil(s.getBoundingClientRect().width)+"px";
f.onclick=function(){if(open==f)shut();else show(s,f);};
f.onkeydown=function(e){keys(s,f,e);};f.onblur=function(){if(open==f)shut();};}
else{f.onclick=function(){w.showModal();var on=w.querySelector("input:checked")||w.querySelector("input");
if(on)on.focus();};w.addEventListener("change",function(e){if(e.target.type=="radio")put(s,e.target.value);});}
s.parentNode.insertBefore(f,s);s.classList.add("faced");
follow(s,function(){var o=s.options[s.selectedIndex];f.textContent=o?o.text:s.dataset.own||"Your own";
f.disabled=s.disabled;if(s.disabled&&open==f)shut();
if(w)[].forEach.call(w.querySelectorAll("input[type=radio]"),function(r){r.checked=r.value==s.value;});});});

each("button[data-window]",function(b){b.addEventListener("click",function(){
document.getElementById(b.dataset.window).showModal();});});
each("dialog.window",function(d){var down=false;d.addEventListener("pointerdown",function(e){down=e.target==d;});
d.addEventListener("click",function(e){if(down&&e.target==d)d.close();});});
addEventListener("scroll",function(e){if(list&&e.target!=list)shut();},true);addEventListener("resize",shut);
})();
)js";
}

std::string_view controls_tag() { return "<script src=\"/controls.js\" defer></script>"; }

bool has_controls(std::string_view page) {
  return page.find("<select") != page.npos || page.find("type=\"range\"") != page.npos ||
         page.find("data-window=") != page.npos;
}

std::string window_html(const std::string& id, const std::string& title, const std::string& body) {
  const std::string key = html_escape(id);
  return "<dialog class=\"window\" id=\"" + key + "\" aria-labelledby=\"" + key +
         "-title\"><form method=\"dialog\"><h2 id=\"" + key + "-title\">" + html_escape(title) +
         "</h2><button class=\"btn\">Done</button></form><div>" + body + "</div></dialog>";
}

}  // namespace ge::hub
