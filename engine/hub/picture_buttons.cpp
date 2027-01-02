// The controls over the picture, defined (picture_buttons.hpp).
//
// ge:summary The controls over the hub's picture defined: sound, theatre, fullscreen; the finer row
// ge:keywords hub picture-buttons theatre fullscreen finer sound-button
// ge:keywords volume picture_tools playbar
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#include "hub/picture_buttons.hpp"

#include <string_view>

#include "hub/follow.hpp"
#include "hub/pages.hpp"

namespace ge::hub {

// The page's <main>, wide from the first paint for a visitor who chose the theatre before.
std::string watch_main() {
  return "<main class=\"watch\"><script>try{if(localStorage.getItem(\"theatre\")==\"1\")"
         "document.currentScript.parentNode.classList.add(\"theatre\");}catch(e){}</script>";
}

namespace {

// The speaker and its slider, shown once the viewer has sound (web/page_audio.hpp says so with
// `gamesound`): the loudness is the browser's (`localStorage`, `volume`, 0..100; `muted`) and set
// on the game's gain at once. A browser plays nothing before the visitor's first press or key on
// the page: until then the speaker waits (`wait`), and that press is kept, as a context made at
// once, when it comes before the game is ready.
std::string sound_script() {
  constexpr int kRate = 48000;  // the synth's (audio/voice.hpp)
  return "<script>(function(){var box=document.getElementById(\"sound\");"
         // A page with no viewer on it (it says why, or waits) has nothing to be heard.
         "if(!box||!window.Module)return;"
         "var b=document.getElementById(\"speaker\"),r=document.getElementById(\"volume\"),"
         "path=b.querySelector(\"path\"),v=80,off=false,woke=false;"
         "try{var k=localStorage.getItem(\"volume\");if(k!==null&&k>=0&&k<=100)v=+k;"
         "off=localStorage.getItem(\"muted\")==\"1\";}catch(e){}"
         "function set(){var a=Module.geAudio,x=off?0:v/100;Module.geVolume=x*x;"
         "if(a)a.gain.gain.value=x*x;var wait=a&&a.ctx.state!=\"running\";"
         "b.classList.toggle(\"wait\",!!wait);b.setAttribute(\"aria-pressed\",!wait&&x>0);"
         "path.setAttribute(\"d\",\"M3 9h4l5-4v14l-5-4H3z\"+(x>0?\"M16 9a4 4 0 0 1 0 6M18.5 "
         "6.5a8 8 0 0 1 0 11\":\"M16 9l5 6M21 9l-5 6\"));"
         "b.title=wait?\"Press for sound\":x>0?\"Sound: on\":\"Sound: off\";"
         "b.setAttribute(\"aria-label\",b.title);r.value=off?0:v;}"
         "function keep(){try{localStorage.setItem(\"volume\",v);"
         "localStorage.setItem(\"muted\",off?\"1\":\"0\");}catch(e){}set();}"
         "function wake(){if(Module.geAudio)return;if(woke){Module.geContext.resume();return;}"
         "var C=window.AudioContext||window.webkitAudioContext;"
         "try{Module.geContext=new C({sampleRate:" +
         std::to_string(kRate) +
         "});woke=true;Module.geContext.resume();}catch(e){}}"
         "[\"pointerdown\",\"pointerup\",\"touchend\",\"click\",\"keydown\"].forEach("
         "function(p){addEventListener(p,wake,true);});"
         // The press that starts a waiting speaker turns nothing off. It has begun to run by the
         // click when it was the first, so what counts is how it stood when pressed.
         "var waited=false;b.onpointerdown=b.onkeydown=function(){"
         "waited=b.classList.contains(\"wait\");};"
         "b.onclick=function(){if(waited)off=false;else off=!off;waited=false;if(!off&&!v)v=80;"
         "keep();document.getElementById(\"view\").focus();};"
         "r.oninput=function(){v=+r.value;off=!v;keep();};"
         "r.onchange=function(){document.getElementById(\"view\").focus();};"
         "addEventListener(\"gamesound\",function(){box.hidden=false;set();});set();})();</script>";
}

}  // namespace

// The controls that lie over the picture, and their script. It sizes the picture too: the canvas's
// `data-w` and `data-h` name the size it should be drawn at, 1280 x 720 on the ordinary page, else
// the pixels it covers, at least as many as those and at most kMostPixels. The viewer takes it when
// it can (web/browser.hpp's `canvas_resized`); until then the browser scales what it has. A press
// hands the keys back to the canvas, so Space does not press the button again.
//
// WHEN THEY SHOW, once the picture is drawn: with the game's playback bar, in its row (the viewer
// says where it is and when: the `playbar` event, web/browser.cpp); where a game draws none, for
// kAwakeMs after the pointer moved; and in a game played here, as long as the mouse is not its.
std::string picture_tools(const HubSpec& spec, const std::string& links, bool play,
                          const std::string& play_html, std::string_view game,
                          std::string_view map) {
  constexpr int kLeastPixels = 1280 * 720, kMostPixels = 2560 * 1440;
  constexpr int kAwakeMs = 3000;
  constexpr int kLowPicture = 380;  // px: a lower one has no room for them in the bar's row
  const auto button = [](const char* id, const char* title, const char* path) {
    return std::string("<button class=\"btn glyph\" type=\"button\" id=\"") + id + "\" title=\"" +
           title + "\" aria-label=\"" + title +
           "\" aria-pressed=\"false\"><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"" +
           path + "\"/></svg></button>";
  };
  std::string of;  // the picture's own game and map, which the Settings page previews
  if (!game.empty()) of = "?game=" + std::string(game);
  if (!map.empty()) of += (of.empty() ? "?map=" : "&map=") + std::string(map);
  const std::string settings =
      has_settings(spec)
          ? "<a class=\"btn glyph\" href=\"/settings" + html_escape(of) +
                "\" target=\"_blank\" title=\"Settings\" "
                "aria-label=\"Settings\"><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path "
                "d=\"M12 8.5a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7zM10.3 3h3.4l.5 2.6 1.7 1 2.5-.9 "
                "1.7 "
                "3-2 1.7v2l2 1.7-1.7 3-2.5-.9-1.7 1-.5 2.6h-3.4l-.5-2.6-1.7-1-2.5.9-1.7-3 "
                "2-1.7v-2l-2-1.7 1.7-3 2.5.9 1.7-1z\"/></svg></a>"
          : std::string();
  return std::string("<div class=\"tools") + (play ? " top" : "") + "\" id=\"tools\">" + links +
         play_html +
         "<span class=\"sizes\" id=\"sizes\" hidden><span class=\"sound\" id=\"sound\" hidden>" +
         button("speaker", "Sound", "M3 9h4l5-4v14l-5-4H3z") +
         "<input type=\"range\" id=\"volume\" min=\"0\" max=\"100\" title=\"Volume\" "
         "aria-label=\"Volume\"></span>" +
         track_button() + settings + button("theatre", "Theatre", "M2 6h20v12H2z") +
         button("fullscreen", "Fullscreen", "M3 9V4h5M16 4h5v5M21 15v5h-5M8 20H3v-5") +
         "</span></div><script>(function(){var c=document.getElementById(\"view\");if(!c)return;"
         "var v=document.getElementById(\"viewer\"),m=v.closest(\"main\"),later=0,"
         "t=document.getElementById(\"theatre\"),f=document.getElementById(\"fullscreen\"),"
         "k=document.getElementById(\"tools\"),top=k.classList.contains(\"top\"),idle=0;"
         "function full(){return document.fullscreenElement==v;}"
         "function fit(){var r=v.getBoundingClientRect(),d=window.devicePixelRatio||1,"
         "w=r.width*d,h=r.height*d,n=w*h;if(!n)return;"
         // A phone held sideways (style.cpp) shows it in the window's own shape, and its GPU is
         // asked for no more pixels than the ordinary page's.
         "var plain=!full()&&!m.classList.contains(\"theatre\");"
         "if(plain&&Math.abs(w/h-16/9)<.05){w=1280;h=720;}else{"
         "var k=Math.sqrt(Math.min(Math.max(n," +
         std::to_string(kLeastPixels) + "),plain?" + std::to_string(kLeastPixels) + ":" +
         std::to_string(kMostPixels) +
         ")/n);w*=k;h*=k;}"
         "c.dataset.w=Math.round(w/2)*2;c.dataset.h=Math.round(h/2)*2;}"
         "function show(){var on=m.classList.contains(\"theatre\");"
         "t.setAttribute(\"aria-pressed\",on);t.title=on?\"Leave the theatre\":\"Theatre\";"
         "t.setAttribute(\"aria-label\",t.title);f.setAttribute(\"aria-pressed\",full());"
         "f.title=full()?\"Leave fullscreen\":\"Fullscreen\";"
         "f.setAttribute(\"aria-label\",f.title);fit();}"
         "t.onclick=function(){var on=m.classList.toggle(\"theatre\");"
         "try{localStorage.setItem(\"theatre\",on?\"1\":\"0\");}catch(e){}show();c.focus();};"
         "f.onclick=function(){if(full())document.exitFullscreen();"
         "else v.requestFullscreen().catch(function(){});c.focus();};"
         "document.addEventListener(\"fullscreenchange\",show);"
         // A window being dragged asks for one new size, once it stands still.
         "new "
         "ResizeObserver(function(){clearTimeout(later);later=setTimeout(fit,200);}).observe(v);"
         // The panel beside the picture is as high as the picture.
         "new ResizeObserver(function(){if(!full())m.style.setProperty(\"--pic\","
         "v.clientHeight+\"px\");}).observe(v);"
         // The share of the bar's row they take, which the game keeps free of its own words.
         "function room(){var low=v.clientHeight<" +
         std::to_string(kLowPicture) +
         ";v.classList.toggle(\"low\",low);"
         "if(window.Module)Module.geRoom=low||top?0:.02+(k.offsetWidth+12)/"
         "Math.max(1,v.clientWidth);}"
         "var see=new ResizeObserver(room);see.observe(v);see.observe(k);"
         "function wake(e){if(document.pointerLockElement==c)return;"
         // A thumb that plays is no hand that looks for a button, but at the picture's top.
         "var touch=e&&e.pointerType==\"touch\",r=v.getBoundingClientRect();"
         "if(top&&touch&&e.clientY-r.top>r.height/4)return;v.classList.add(\"awake\");"
         "clearTimeout(idle);if(!top||!e||touch)idle=setTimeout(function(){"
         "v.classList.remove(\"awake\");}," +
         std::to_string(kAwakeMs) +
         ");}"
         "v.addEventListener(\"pointermove\",wake);v.addEventListener(\"pointerdown\",wake);"
         "document.addEventListener(\"pointerlockchange\",function(){"
         "if(document.pointerLockElement==c)v.classList.remove(\"awake\");"
         "else if(top)v.classList.add(\"awake\");});wake();"
         // Over a button the pointer has left the canvas: the game hears of its moves all the same,
         // so the bar stays with them.
         "k.addEventListener(\"pointermove\",function(e){c.dispatchEvent(new "
         "PointerEvent(\"pointermove\",{clientX:e.clientX,clientY:e.clientY}));});"
         "addEventListener(\"playbar\",function(e){var b=e.detail;v.classList.add(\"barred\");"
         "v.classList.toggle(\"bar\",b.shown);if(!b.shown)return;"
         "k.style.setProperty(\"--row\",b.row+\"%\");k.style.setProperty(\"--over\",b.over+\"%\");"
         "});"
         "f.hidden=!document.fullscreenEnabled;document.getElementById(\"sizes\").hidden=false;"
         "show();room();})();</script>" +
         sound_script();
}

bool has_settings(const HubSpec& spec) {
  return !spec.page_settings.empty() || spec.finer_files != nullptr;
}

// What a visitor who never chose gets: the finer files, but not on a connection the browser is to
// save.
constexpr std::string_view kFinerChoice =
    "var on=null;try{on=localStorage.getItem(\"finer\");}catch(e){}"
    "var n=navigator.connection;if(on===null)on=n&&n.saveData?\"0\":\"1\";";

std::string finer_script(const HubSpec& spec) {
  if (!spec.finer_files) return "";
  return "<script>(function(){" + std::string(kFinerChoice) +
         "Module.geFiner=on==\"1\";if(Module.geFiner)Module.arguments.push(\"--finer\");"
         "addEventListener(\"storage\",function(e){if(e.key==\"finer\")"
         "Module.geFiner=e.newValue!=\"0\";});})();</script>";
}

std::string finer_row(const HubSpec& spec) {
  if (!spec.finer_files) return "";
  return "<label><span>Upscaled graphics <small>Sharper walls, players and status bar. Off shows "
         "the game's original files and downloads less.</small></span><input type=\"checkbox\" "
         "id=\"finer\"></label><script>(function(){var b=document.getElementById(\"finer\");" +
         std::string(kFinerChoice) +
         "b.checked=on==\"1\";b.onchange=function(){try{localStorage.setItem(\"finer\","
         "b.checked?\"1\":\"0\");}catch(e){}"
         "if(window.Module)Module.geFiner=b.checked;};})();</script>";
}

}  // namespace ge::hub
