// The page script over a visitor's config, defined (page_config.hpp).
//
// ge:summary The config script: lines read and written, rows that move others, lines sent
// ge:keywords hub config ge-config localstorage visitor-config setting line along
// ge:skill net
// ge:test tests/hub_settings_page_test.cpp
#include "hub/page_config.hpp"

#include <vector>

#include "core/json_write.hpp"

namespace ge::hub {
namespace {

// What the script knows of each row: its name, default, whether it is text, its lines along.
std::string rows_json(const HubSpec& spec) {
  using namespace core;
  std::vector<std::string> rows;
  rows.reserve(spec.page_settings.size());
  for (const HubSetting& s : spec.page_settings) {
    std::vector<std::string> along;
    along.reserve(s.along.size());
    for (const HubAlong& a : s.along)
      along.push_back(json_obj({{"when", json_str(a.when)},
                                {"other", json_bool(a.other)},
                                {"name", json_str(a.name)},
                                {"value", json_str(a.value)},
                                {"was", json_str(a.was)}}));
    rows.push_back(json_obj({{"name", json_str(s.name)},
                             {"def", json_str(s.value)},
                             {"text", json_bool(s.kind == HubSetting::Kind::text)},
                             {"along", json_arr(along)}}));
  }
  std::string out;
  for (const char c : json_arr(rows)) {  // no word of a game's closes the script
    if (c == '<')
      out += "\\u003c";
    else
      out += c;
  }
  return out;
}

constexpr std::string_view kScript = R"js(,key="ge-config",kept="";
try{kept=localStorage.getItem(key)||"";}catch(e){}
addEventListener("storage",function(e){if(e.key==key)kept=e.newValue||"";});
function row(n){return rows.filter(function(r){return r.name==n;})[0];}
function line(n){return new RegExp('^\\s*(?:seta?\\s+)?"?'+n.replace(/[^\w]/g,"\\$&")+
'"?\\s+(?:"([^"]*)"|([^\\s;"]+))',"i");}
function last(a,n){var at=-1;a.forEach(function(l,i){if(line(n).test(l))at=i;});return at;}
function same(a,b){return a===b||(a!==""&&b!==""&&Number(a)==Number(b));}
function get(t,n){var a=t.split(/\r?\n/),at=last(a,n),r=row(n),m;
if(at<0)return r?r.def:"";m=line(n).exec(a[at]);return m[1]!==undefined?m[1]:m[2];}
function write(t,n,v){var a=t.split(/\r?\n/),r=row(n),text=!!r&&r.text,at=last(a,n),l=n+' "'+v+'"';
if(text)a=a.filter(function(x){return !line(n).test(x);});
else if(at>=0){if(!rows.some(function(x){return x.text&&last(a,x.name)>at;})){a[at]=l;return a.join("\n");}
a.splice(at,1);}
while(a.length&&!a[a.length-1].trim())a.pop();if(!text||v!=="")a.push(l);a.push("");return a.join("\n");}
return{rows:rows,same:same,get:get,read:function(){return kept;},
keep:function(t){kept=t;try{localStorage.setItem(key,t);return true;}catch(e){return false;}},
put:function(t,n,v){v=String(v).replace(/["\r\n]/g,"").trim();t=write(t,n,v);var r=row(n);
(r?r.along:[]).forEach(function(x){if(same(v,x.when)==x.other)return;var now=get(t,x.name);
if((x.was===""||same(now,x.was))&&!same(now,x.value))t=write(t,x.name,x.value);});return t;},
send:function(was,now){was=was.split("\n");now.split("\n").forEach(function(l){
if(l.trim()&&was.indexOf(l)<0)(Module.geCommands=Module.geCommands||[]).push(l);});}};})();</script>)js";

}  // namespace

std::string config_script(const HubSpec& spec) {
  return "<script>var gePrefs=(function(){var rows=" + rows_json(spec) + std::string(kScript);
}

}  // namespace ge::hub
