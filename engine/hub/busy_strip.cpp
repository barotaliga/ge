// The strip of background jobs on the hub's pages, defined (busy_strip.hpp).
//
// ge:summary The strip of the hub's background jobs defined: its rows, its script, /busy
// ge:keywords hub busy strip busy_rows_html show_busy busy_answer
// ge:skill net
// ge:test tests/hub_finer_test.cpp
#include "hub/busy_strip.hpp"

#include <algorithm>
#include <cmath>

#include "hub/pages.hpp"

namespace ge::hub {

std::string busy_rows_html(const std::vector<core::BusyRow>& rows) {
  std::string h;
  for (const core::BusyRow& r : rows) {
    const bool known = r.share >= 0;
    const std::string percent =
        std::to_string(static_cast<int>(std::floor(std::clamp(r.share, 0.0, 1.0) * 100)));
    h += "<div class=\"busy-row\"><span>" + html_escape(r.words) + "</span>";
    if (known)
      h.append("<progress max=\"100\" value=\"")
          .append(percent)
          .append("\"></progress><b>")
          .append(percent)
          .append("%</b>");
    else
      h += "<progress></progress><b></b>";
    h += "</div>";
  }
  return h;
}

void show_busy(Answer& page, const std::vector<core::BusyRow>& rows) {
  if (page.type.rfind("text/html", 0) != 0) return;
  const size_t at = page.body.rfind("<footer>");
  const bool game = page.body.find("Module.geFiner=") != std::string::npos;
  if (at == std::string::npos || (rows.empty() && !game)) return;
  page.body.insert(
      at, "<div class=\"busy\" id=\"busy\" role=\"status\"" +
              std::string(rows.empty() ? " hidden" : "") + ">" + busy_rows_html(rows) +
              "</div><script>(function(){var b=document.getElementById(\"busy\"),keep=" +
              (game ? "true" : "false") +
              ";function ask(){if(document.hidden)return;fetch(\"/busy\",{cache:\"no-store\"})"
              ".then(function(r){return r.ok?r.text():\"\";}).then(function(t){b.innerHTML=t;"
              "b.hidden=!t;if(!t&&!keep){clearInterval(every);b.remove();}})"
              ".catch(function(){});}var every=setInterval(ask,3000);})();</script>");
}

bool busy_answer(std::string_view path, const std::vector<core::BusyRow>& rows, Answer& out) {
  if (path != "/busy") return false;
  out = {};
  out.type = "text/html; charset=utf-8";
  out.body = busy_rows_html(rows);
  return true;
}

std::vector<core::BusyRow> shown_jobs() { return core::busy_rows(1); }

}  // namespace ge::hub
