// The hub's Settings page and the play buttons, defined (settings_page.hpp).
//
// ge:summary The Settings page's rows, its config text, upload and download; the play buttons
// ge:keywords hub settings-page config cfg upload download play-buttons add-bot ready break
// ge:skill net
// ge:test tests/hub_settings_page_test.cpp
#include "hub/settings_page.hpp"

#include "core/num_text.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/picture_buttons.hpp"

namespace ge::hub {
namespace {

std::string number(double v) { return core::num::to_string(v); }

std::string option(const std::string& value, const std::string& label) {
  return "<option value=\"" + html_escape(value) + "\">" + html_escape(label) + "</option>";
}

// One row: its name, its control and, for a slider, the number beside it.
std::string row_html(const HubSetting& s) {
  const std::string who = "data-name=\"" + html_escape(s.name) + "\" data-def=\"" +
                          html_escape(s.value) + "\" title=\"" + html_escape(s.name) + "\"";
  std::string h = "<label><span>" + html_escape(s.label);
  if (!s.about.empty()) h += " <small>" + html_escape(s.about) + "</small>";
  h += "</span>";
  switch (s.kind) {
    case HubSetting::Kind::slider:
      h += "<input type=\"range\" " + who + " min=\"" + number(s.min) + "\" max=\"" +
           number(s.max) + "\" step=\"" + number(s.step) + "\"><output></output>";
      break;
    case HubSetting::Kind::toggle:
      h += "<input type=\"checkbox\" " + who + " data-off=\"" + html_escape(s.off) +
           "\" data-on=\"" + html_escape(s.on) + "\">";
      break;
    case HubSetting::Kind::choice:
      h += "<select " + who + ">";
      for (const auto& [value, label] : s.choices) h += option(value, label);
      h += "</select>";
      break;
  }
  return h + "</label>";
}

// The page's hands: the config is the text in the box; a row reads the last line that sets its
// name and writes that line, or one more at the end.
constexpr std::string_view kSettingsScript = R"js(<script>(function(){
var key="ge-config",box=document.getElementById("config"),said=document.getElementById("said"),
rows=[].slice.call(document.querySelectorAll("[data-name]"));
function line(n){return new RegExp('^\\s*(?:seta?\\s+)?"?'+n.replace(/[^\w]/g,"\\$&")+
'"?\\s+(?:"([^"]*)"|([^\\s;"]+))',"i");}
function get(n){var v=null;box.value.split(/\r?\n/).forEach(function(l){var m=line(n).exec(l);
if(m)v=m[1]!==undefined?m[1]:m[2];});return v;}
function put(n,v){var a=box.value.split(/\r?\n/),at=-1,t=n+' "'+v+'"';
a.forEach(function(l,i){if(line(n).test(l))at=i;});
if(at>=0)a[at]=t;else{while(a.length&&!a[a.length-1].trim())a.pop();a.push(t,"");}
box.value=a.join("\n");}
function keep(word){try{localStorage.setItem(key,box.value);said.textContent=word;}
catch(e){said.textContent="This browser keeps nothing for this page, so the settings are lost when you leave it. Download them instead.";}}
function show(){rows.forEach(function(r){var v=get(r.dataset.name);if(v===null)v=r.dataset.def;
if(r.type=="checkbox")r.checked=Number(v)==Number(r.dataset.on)||v==r.dataset.on;else r.value=v;
if(r.type=="range")r.nextElementSibling.textContent=v;});}
rows.forEach(function(r){r.addEventListener("input",function(){
var v=r.type=="checkbox"?(r.checked?r.dataset.on:r.dataset.off):r.value;
if(r.type=="range")r.nextElementSibling.textContent=v;put(r.dataset.name,v);keep("Saved.");});});
box.addEventListener("input",function(){show();keep("Saved.");});
document.getElementById("up").onclick=function(){document.getElementById("file").click();};
document.getElementById("file").onchange=function(){var f=this.files[0],me=this;if(!f)return;
if(f.size>262144){said.textContent="That file is too large to be a config.";me.value="";return;}
f.text().then(function(t){me.value="";if(t.indexOf("\0")>=0){said.textContent="That file is not a config.";return;}
box.value=t;show();keep(f.name+" is now your config.");});};
document.getElementById("down").onclick=function(){var a=document.createElement("a");
a.href=URL.createObjectURL(new Blob([box.value],{type:"text/plain"}));a.download=this.dataset.file;
a.click();setTimeout(function(){URL.revokeObjectURL(a.href);},1000);};
document.getElementById("clear").onclick=function(){if(!box.value.trim())return;
if(this.dataset.sure!="1"){this.dataset.sure="1";this.textContent="Press again to reset";return;}
this.dataset.sure="";this.textContent="Reset";box.value="";show();keep("Back to the game's own settings.");};
try{box.value=localStorage.getItem(key)||"";}catch(e){}show();})();</script>)js";

std::string glyph(const char* id, const std::string& title, const std::string& command,
                  const char* path, const std::string& back = "") {
  return std::string("<button class=\"btn glyph\" type=\"button\" id=\"") + id + "\" title=\"" +
         title + "\" aria-label=\"" + title + "\" data-send=\"" + html_escape(command) +
         (back.empty() ? "" : "\" data-back=\"" + html_escape(back)) +
         "\"><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"" + path +
         "\"/></svg></button>";
}

}  // namespace

bool settings_answer(const HubSpec& spec, std::string_view target, Answer& out) {
  std::string_view path = target.substr(0, target.find('?'));
  while (path.size() > 1 && path.back() == '/') path.remove_suffix(1);
  if (path != "/settings" || !has_settings(spec)) return false;
  std::string h = head(spec, "Settings", false, 0) + nav(spec, "Settings") +
                  "<main class=\"acct prefs\"><h2>Settings</h2><p>For the games you watch and play "
                  "on these pages. They are kept in this browser.</p><form onsubmit=\"return "
                  "false\">" +
                  finer_row(spec);
  for (const HubSetting& s : spec.page_settings) h += row_html(s);
  h += "</form><h3>Your config</h3><p>Upload the config you play with, or download this one to "
       "use in the game.</p><p class=\"act\"><button class=\"btn\" type=\"button\" "
       "id=\"up\">Upload</button><button class=\"btn\" type=\"button\" id=\"down\" data-file=\"" +
       html_escape(spec.id.empty() ? std::string("game") : spec.id) +
       ".cfg\">Download</button><button class=\"btn\" type=\"button\" id=\"clear\">Reset</button>"
       "<input type=\"file\" id=\"file\" accept=\".cfg,.txt,text/plain\" hidden></p>"
       "<p class=\"small\" id=\"said\" role=\"status\"></p><textarea id=\"config\" rows=\"12\" "
       "spellcheck=\"false\" aria-label=\"Your config\"></textarea>";
  h += kSettingsScript;
  h += "</main>" + foot();
  out = html(200, std::move(h), 3600);
  return true;
}

std::string page_settings_script() {
  return "<script>Module.geCommands=[];try{Module.geConfig=localStorage.getItem(\"ge-config\")||"
         "\"\";}catch(e){}addEventListener(\"storage\",function(e){if(e.key!=\"ge-config\")return;"
         "var was=(e.oldValue||\"\").split(\"\\n\");(e.newValue||\"\").split(\"\\n\").forEach("
         "function(l){if(l.trim()&&was.indexOf(l)<0)Module.geCommands.push(l);});});</script>";
}

std::string play_buttons(const HubSpec& spec, bool own_match) {
  std::string h;
  if (own_match && !spec.page_add_bot.empty())
    h += glyph("add-bot", "Add a bot", spec.page_add_bot,
               "M3 9h12v11H3zM9 9V5M7 13v2M11 13v2M19 2v7M15.5 5.5h7");
  if (!spec.page_ready.empty() && !spec.page_break.empty())
    h += glyph("ready", "Ready", spec.page_ready, "M4 12l5 6L20 6", spec.page_break);
  if (h.empty()) return "";
  // Ready's look follows the game's word (`show_ready` sets `Module.geReady`), so a match that
  // starts or a server that says no never leaves it wrong.
  return "<span class=\"plays\">" + h +
         "</span><script>(function(){var c=document.getElementById(\"view\"),"
         "r=document.getElementById(\"ready\"),b=document.getElementById(\"add-bot\");"
         "function send(l){(Module.geCommands=Module.geCommands||[]).push(l);c.focus();}"
         "if(!c){[r,b].forEach(function(x){if(x)x.hidden=true;});return;}"
         "if(b)b.onclick=function(){send(b.dataset.send);};if(!r)return;"
         "r.onclick=function(){send(Module.geReadyOn?r.dataset.back:r.dataset.send);};Module."
         "geReady=function(on){Module.geReadyOn=on;"
         "r.setAttribute(\"aria-pressed\",on);r.title=on?\"Not ready\":\"Ready\";"
         "r.setAttribute(\"aria-label\",r.title);};})();</script>";
}

}  // namespace ge::hub
