// The hub's Your files page, defined (files_page.hpp).
//
// ge:summary The Your files page's rows and its script: a folder picked, its packs copied, removed
// ge:keywords hub files-page your-files opfs webkitdirectory createwritable progress
// ge:skill net
// ge:test tests/hub_files_page_test.cpp
#include "hub/files_page.hpp"

#include <vector>

#include "hub/games.hpp"
#include "hub/page_parts.hpp"

namespace ge::hub {
namespace {

// One game's row: the packs of the picked folder found, copied one after the other (each is whole
// or not there: a browser puts a written file in place as it is closed), then listed.
constexpr std::string_view kFilesScript = R"js(<script>(function(){
var busy=false;
function mb(n){return n<1048576?"under 1 MB":Math.round(n/1048576)+" MB";}
function store(make){return navigator.storage.getDirectory().then(function(r){
return r.getDirectoryHandle("own",{create:make});});}
function base(p){return p.slice(p.lastIndexOf("/")+1);}
function packs(files,folders){var out=[];[].forEach.call(files,function(f){
var path=(f.webkitRelativePath||f.name).toLowerCase(),at=path.split("/"),name=at.pop();
if(!/\.(pak|pk3)$/.test(name))return;
var i=folders.length?folders.indexOf(at.length?at[at.length-1]:""):(at.length<2?0:-1);
if(folders.length&&!at.length)i=0;
if(i>=0)out.push({file:f,name:i+"-"+name.replace(/[^a-z0-9._-]/g,"_")});});return out;}
[].forEach.call(document.querySelectorAll("[data-game]"),function(row){
var id=row.dataset.game,folders=row.dataset.folders?row.dataset.folders.split(" "):[],
said=row.querySelector(".said"),bar=row.querySelector("progress"),pick=row.querySelector("input"),
add=row.querySelector(".add"),gone=row.querySelector(".gone");
function say(t){said.textContent=t;}
async function show(){var n=0,size=0;try{var d=await(await store(false)).getDirectoryHandle(id);
for await(var h of d.values()){n++;size+=(await h.getFile()).size;}}catch(e){}
gone.hidden=!n;add.textContent=n?"Choose another folder":"Choose folder";
say(n?n+(n==1?" pack, ":" packs, ")+mb(size)+", used on this hub's pages.":"None chosen.");}
async function clear(){try{await(await store(false)).removeEntry(id,{recursive:true});}catch(e){}}
async function take(files){var list=packs(files,folders),total=0,done=0;
if(!list.length){say("There are no packs of the game in that folder. Choose the folder "+(folders.length?
"the game is installed in, the one with "+folders[0]+" in it.":"its packs are in."));return;}
list.forEach(function(p){total+=p.file.size;});
busy=true;add.disabled=gone.disabled=true;bar.hidden=false;bar.max=total||1;bar.value=0;
try{await clear();if(navigator.storage.persist)navigator.storage.persist();
var d=await(await store(true)).getDirectoryHandle(id,{create:true});
for(var p of list){say("Copying "+base(p.file.webkitRelativePath||p.file.name)+"...");
var h=await d.getFileHandle(p.name,{create:true}),w=await h.createWritable();
try{var rd=p.file.stream().getReader();
for(;;){var c=await rd.read();if(c.done)break;await w.write(c.value);done+=c.value.length;bar.value=done;}
await w.close();}catch(e){try{await w.abort();}catch(x){}throw e;}}
await show();}
catch(e){await clear();await show();say(e&&e.name=="QuotaExceededError"?
"This browser has no room for "+mb(total)+". Free some space on the disk and choose the folder again.":
"The files could not be copied: "+(e&&e.message||e)+". Choose the folder again.");}
busy=false;add.disabled=gone.disabled=false;bar.hidden=true;}
if(!window.isSecureContext||!navigator.storage||!navigator.storage.getDirectory||
!window.FileSystemFileHandle||!FileSystemFileHandle.prototype.createWritable){add.disabled=true;
say(window.isSecureContext?"This browser cannot keep files for a page. Open the hub in a newer one.":
"A browser keeps files only for a secure page. Open the hub at https://, or at http://localhost on its own machine.");return;}
if(!("webkitdirectory" in pick))pick.removeAttribute("webkitdirectory");
add.onclick=function(){pick.click();};
pick.onchange=function(){var f=[].slice.call(this.files);this.value="";if(f.length)take(f);};
gone.onclick=async function(){await clear();await show();};show();});
addEventListener("beforeunload",function(e){if(busy)e.preventDefault();});})();</script>)js";

std::string row_html(const std::string& id, const std::string& name,
                     const std::vector<std::string>& folders) {
  std::string list;
  for (const std::string& f : folders) list += (list.empty() ? "" : " ") + f;
  return "<section data-game=\"" + html_escape(id) + "\" data-folders=\"" + html_escape(list) +
         "\"><h3>" + html_escape(name) +
         "</h3><p class=\"said\" role=\"status\"></p><progress hidden></progress>"
         "<p class=\"act\"><button class=\"btn add\" type=\"button\">Choose folder</button>"
         "<button class=\"btn gone\" type=\"button\" hidden>Remove</button>"
         "<input type=\"file\" webkitdirectory multiple hidden aria-label=\"The folder of " +
         html_escape(name) + "\"></p></section>";
}

}  // namespace

bool draws_files(const HubSpec& spec) { return bool(spec.demo_files) || plays_maps(spec); }

bool files_answer(const HubSpec& spec, const Site& site, std::string_view target, Answer& out) {
  std::string_view path = target.substr(0, target.find('?'));
  while (path.size() > 1 && path.back() == '/') path.remove_suffix(1);
  if (path != "/files" || !draws_files(spec)) return false;
  std::string h = head(spec, "Your files", false, 0) + nav(spec, "Your files") +
                  "<main class=\"acct prefs\"><h2>Your files</h2><p>";
  h += site.free() ? "This hub does not send all of a game's files. For the rest, choose the "
                     "folder of your own "
                     "copy of the game, and the pages here draw from it."
                   : "Have the game yourself? Choose its folder, and the pages here use your files "
                     "and download less.";
  h += "</p><p>Your files are copied into this browser and never sent to the hub, even if the "
       "browser calls it an upload when it asks you.</p>";
  if (site.games != nullptr && !site.games->list().empty()) {
    for (const HubGame& g : site.games->list()) h += row_html(g.id, g.name, g.own_folders);
  } else {
    h += row_html(spec.id, spec.game, spec.own_folders);
  }
  h += "<noscript><p class=\"none\">This page needs script.</p></noscript>";
  h += kFilesScript;
  h += "</main>" + foot();
  out = html(200, std::move(h), 3600);
  return true;
}

std::string free_note(const Site& site) {
  if (!site.free()) return "";
  return "<p class=\"small\">This hub does not send all of the game's files. The rest comes from "
         "your own "
         "copy of the game, chosen under <a href=\"/files\">Your files</a>.</p>";
}

}  // namespace ge::hub
