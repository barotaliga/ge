// The buttons under the picture, defined (picture_buttons.hpp).
//
// ge:summary The buttons under the hub's picture defined: sound, finer, theatre, fullscreen
// ge:keywords hub picture-buttons theatre fullscreen finer sound-button volume size_buttons
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#include "hub/picture_buttons.hpp"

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
  return "<script>(function(){var box=document.getElementById(\"sound\");if(!box)return;"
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
  return "<span class=\"sizes\" id=\"sizes\" hidden><span class=\"sound\" id=\"sound\" hidden>" +
         button("speaker", "Sound", "M3 9h4l5-4v14l-5-4H3z") +
         "<input type=\"range\" id=\"volume\" min=\"0\" max=\"100\" title=\"Volume\" "
         "aria-label=\"Volume\"></span>" +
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
         // The panel beside the picture is as high as the picture.
         "new ResizeObserver(function(){if(!full())m.style.setProperty(\"--pic\","
         "v.clientHeight+\"px\");}).observe(v);"
         "var g=document.getElementById(\"finer\");if(g){function tell(){"
         "g.setAttribute(\"aria-pressed\",!!Module.geFiner);"
         "g.title=Module.geFiner?\"Finer pictures: on\":\"Finer pictures: off\";"
         "g.setAttribute(\"aria-label\",g.title);}g.onclick=function(){"
         "Module.geFiner=!Module.geFiner;try{localStorage.setItem(\"finer\","
         "Module.geFiner?\"1\":\"0\");}catch(e){}tell();c.focus();};tell();}"
         "f.hidden=!document.fullscreenEnabled;document.getElementById(\"sizes\").hidden=false;"
         "show();})();</script>" +
         sound_script();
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

}  // namespace ge::hub
