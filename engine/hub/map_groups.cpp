// The Play page's groups and search, defined; the rules are in map_groups.hpp.
//
// ge:summary The maps put in their groups, names with numbers compared, the search's script
// ge:keywords hub map_groups map_name_before map_search_field natural-order popular built-in
// ge:skill net
// ge:test tests/hub_map_groups_test.cpp
#include "hub/map_groups.hpp"

#include <algorithm>
#include <set>

namespace ge::hub {
namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

// The run of digits at `at`, without the zeros before it; `at` moves past it.
std::string_view number_at(std::string_view s, size_t& at) {
  while (at < s.size() && s[at] == '0') at++;
  const size_t from = at;
  while (at < s.size() && digit(s[at])) at++;
  return s.substr(from, at - from);
}

}  // namespace

bool map_name_before(std::string_view a, std::string_view b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (digit(a[i]) && digit(b[j])) {
      const std::string_view x = number_at(a, i), y = number_at(b, j);
      if (x.size() != y.size()) return x.size() < y.size();
      if (x != y) return x < y;
      continue;
    }
    if (a[i] != b[j]) return a[i] < b[j];
    i++;
    j++;
  }
  if (i < a.size() || j < b.size()) return j < b.size();
  return a < b;  // "dm01" and "dm1": one order, whichever came first
}

std::vector<MapGroup> map_groups(const std::vector<std::string>& held,
                                 const std::vector<std::string>& popular,
                                 const std::vector<std::string>& built_in) {
  std::set<std::string> left(held.begin(), held.end());
  std::vector<MapGroup> groups;
  const auto take = [&](const char* name, const std::vector<std::string>& wanted) {
    MapGroup g{name, {}};
    for (const std::string& m : wanted)
      if (left.erase(m) > 0) g.maps.push_back(m);
    if (!g.maps.empty()) groups.push_back(std::move(g));
  };
  take("Popular", popular);
  take("Built in", built_in);
  if (!left.empty()) {
    MapGroup rest{groups.empty() ? "" : "More maps", {left.begin(), left.end()}};
    std::sort(rest.maps.begin(), rest.maps.end(), map_name_before);
    groups.push_back(std::move(rest));
  }
  return groups;
}

std::string map_search_field() {
  return "<form class=\"search mapfind\" id=\"mapfind\" role=\"search\" hidden><input "
         "type=\"search\" name=\"find\" placeholder=\"Find a map\" aria-label=\"Find a map\" "
         "maxlength=\"64\" autocomplete=\"off\" autocapitalize=\"off\" autocorrect=\"off\" "
         "spellcheck=\"false\" enterkeyhint=\"search\"></form>";
}

std::string map_list_open(bool waiting) {
  return std::string("<div id=\"maps\"") + (waiting ? " data-waiting" : "") + ">";
}

std::string map_list_shut() {
  return "</div><p class=\"none\" id=\"nomap\" role=\"status\" hidden></p>"
         R"js(<script>(function(){
var form=document.getElementById("mapfind"),list=document.getElementById("maps"),
none=document.getElementById("nomap");if(!form||!list)return;
var field=form.elements.find,tiles=list.querySelectorAll("li[data-map]");
function left(){return list.querySelectorAll("li[data-map]:not([hidden])");}
function show(){var typed=field.value.trim(),words=typed.toLowerCase().split(/\s+/);
tiles.forEach(function(t){t.hidden=!words.every(function(w){return t.dataset.map.indexOf(w)>=0;});});
list.querySelectorAll(".mapgroup,.mapgame").forEach(function(g){
g.hidden=typed!=""&&!g.querySelector("li[data-map]:not([hidden])");});
none.hidden=typed==""||left().length>0;none.textContent=none.hidden?"":"No map here has \""+typed+"\" in its name.";}
function keep(){var u=new URL(location.href),typed=field.value.trim();
if(typed)u.searchParams.set("find",typed);else u.searchParams.delete("find");
if(u.href!=location.href)history.replaceState(history.state,"",u);}
field.value=new URL(location.href).searchParams.get("find")||"";form.hidden=false;show();
var later=0;field.addEventListener("input",function(){show();clearTimeout(later);later=setTimeout(keep,300);});
addEventListener("pagehide",function(){clearTimeout(later);keep();});
form.addEventListener("submit",function(e){e.preventDefault();keep();var l=left();
if(field.value.trim()&&l.length==1)l[0].querySelector("a").click();else field.blur();});
if(!("waiting" in list.dataset))return;
var every=setInterval(function(){if(document.hidden)return;
fetch(location.href,{cache:"no-store"}).then(function(r){if(!r.ok)throw 0;return r.text();}).then(function(t){
var now=new DOMParser().parseFromString(t,"text/html").getElementById("maps");if(!now)return;
var fresh=now.querySelectorAll("li[data-map]");
if(fresh.length!=tiles.length){clearInterval(every);keep();location.reload();return;}
fresh.forEach(function(f,i){var a=tiles[i].querySelector("a"),p=f.querySelector("img");
if(p&&!a.querySelector("img")&&f.querySelector("a").href==a.href)a.prepend(document.importNode(p,true));});
if(!("waiting" in now.dataset))clearInterval(every);}).catch(function(){});},)js" +
         std::to_string(kMapPicturesS * 1000) + ");})();</script>";
}

}  // namespace ge::hub
