// The hub's loading screen defined: the scene as HTML and the few lines that follow a wait.
//
// ge:summary The hub's loading screen defined: scene, waiting line and bar, the page followed
// ge:keywords hub loading-screen waiting progress loading_scene loading_wait loading_stop
// ge:skill net
// ge:test tests/hub_waiting_test.cpp
#include "hub/waiting.hpp"

#include <algorithm>

#include "hub/board.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"

namespace ge::hub {

namespace {

constexpr size_t kNamesShown = 8;

// Who plays, by score, in the page's own letters: for a game that has no look of its own.
std::string names_html(const HubSpec& spec, const net::Status& s) {
  std::vector<const net::StatusPlayer*> v;
  for (const net::StatusPlayer& p : s.players)
    if ((p.flags & (net::kPlayerSpectator | net::kPlayerViewer)) == 0) v.push_back(&p);
  std::stable_sort(v.begin(), v.end(), [&](const auto* a, const auto* b) {
    return spec.score_low_first ? a->score < b->score : a->score > b->score;
  });
  if (v.empty()) return "";
  std::string h = "<ul class=\"who\">";
  for (size_t i = 0; i < v.size() && i < kNamesShown; i++)
    h += "<li>" + html_escape(v[i]->name) + " <b>" + std::to_string(v[i]->score) + "</b></li>";
  if (v.size() > kNamesShown)
    h += "<li>and " + std::to_string(v.size() - kNamesShown) + " more</li>";
  return h + "</ul>";
}

// A copy that waits still gives its line (and its bar, unless both run: a running bar replaced
// would start over); any other answer is the page to open, or names it, and so is every answer to a
// page that had stopped waiting. The address is kept but for a retry's `?again`, which asks once.
std::string follow_script(int every_s) {
  return "<script>(function(){function ask(){fetch(location.pathname,{cache:\"no-store\"})"
         ".then(function(r){return r.text();}).then(function(t){"
         "var d=new DOMParser().parseFromString(t,\"text/html\"),a=document.getElementById("
         "\"loading\"),b=d.getElementById(\"loading\"),go=d.querySelector(\"a[data-go]\");"
         "if(!a||!b){location.replace(go?go.getAttribute(\"href\"):location.pathname);return;}"
         "if(a.querySelector(\".run\")&&b.querySelector(\".run\"))"
         "a.firstElementChild.innerHTML=b.firstElementChild.innerHTML;"
         "else a.innerHTML=b.innerHTML;setTimeout(ask," +
         std::to_string(every_s * 1000) + ");}).catch(function(){setTimeout(ask," +
         std::to_string(every_s * 3000) + ");});}setTimeout(ask," + std::to_string(every_s * 1000) +
         ");})();</script>";
}

}  // namespace

std::string loading_scene(const HubSpec& spec, const LoadingLook& look) {
  const GameSkin* skin = look.stills ? look.stills->skin(look.game) : nullptr;
  const bool still = look.stills && look.stills->ask(look.game, look.map) == StillState::ready;
  std::string h = "<div class=\"scene map" + std::string(still ? " shot" : "") +
                  "\" style=\"--h:" + std::to_string(map_hue(look.map));
  if (still) h += ";--shot:url(/still/" + look.game + "/" + look.map + ".jpg)";
  h += "\"><span class=\"mapname\">" + letters_html(skin, look.map, true) + "</span>";
  if (look.status) {
    if (!look.status->mode.empty())
      h += "<span class=\"phase\">" + letters_html(skin, look.status->mode) + "</span>";
    h += skin ? board_html(spec, *look.status, look.game, *skin) : names_html(spec, *look.status);
  }
  return h + "</div>";
}

std::string loading_wait(const HubSpec& spec, const LoadingLook& look, const LoadingWait& wait) {
  std::string h = "<div class=\"viewer\">" + loading_scene(spec, look) +
                  "<div class=\"load\" id=\"loading\"><p id=\"viewer-status\">" + wait.line +
                  "</p>";
  if (wait.all > 0) {
    h += "<progress id=\"viewer-bar\" max=\"" + std::to_string(wait.all) + "\" value=\"" +
         std::to_string(std::clamp<int64_t>(wait.done, 0, wait.all)) + "\"></progress>";
  } else {
    h += "<i class=\"run\"></i>";
  }
  return h + "</div>" + look.tools + "</div>";
}

std::string loading_stop(const HubSpec& spec, const LoadingLook& look, const std::string& why,
                         const std::string& act) {
  return "<div class=\"viewer\">" + loading_scene(spec, look) +
         "<div class=\"load halt\"><p class=\"none\">" + why + "</p>" +
         (act.empty() ? std::string() : "<p class=\"act\">" + act + "</p>") + "</div>" +
         look.tools + "</div>";
}

Answer loading_page(const HubSpec& spec, const std::string& title, const std::string& top,
                    std::string h, int every_s) {
  std::string first = head(spec, title, false, every_s);
  const size_t meta = first.find("<meta http-equiv");
  const size_t end = first.find('>', meta) + 1;
  first.insert(end, "</noscript>");
  first.insert(meta, "<noscript>");
  h.replace(0, top.size(), first);
  h.insert(h.rfind("</main>") + 7, follow_script(every_s));
  return html(200, std::move(h), 0);
}

}  // namespace ge::hub
