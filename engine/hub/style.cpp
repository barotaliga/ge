// The hub's one stylesheet (`/style.css`): every page's look, light or dark as the reader's system
// asks, in the game's look (`HubSpec::look` on the page's root: the engine's own by default,
// `arena` or `alpine`). A look is only colour tokens; the shapes are the same for every game, so a
// new look is one more block of tokens here. The looks need no script: a phone, a browser
// without script and a search engine read the same page.
//
// ge:summary The hub's stylesheet: tokens per look and theme, header, cards, map banners, tables
// ge:keywords hub stylesheet css look theme dark light arena alpine map-banner live-badge teambar
// ge:keywords phone-width tokens
// ge:skill net
// ge:test tests/hub_pages_test.cpp
#include <cstdio>
#include <string>

#include "hub/controls.hpp"
#include "hub/pages.hpp"
#include "hub/settings_preview.hpp"

namespace ge::hub {

const std::string& hub_stylesheet() {
  // Tokens: the engine's look (slate and teal), then each game look; light first, dark when the
  // reader's system asks. A look's own block comes after the engine's, so it wins in both themes.
  static const std::string css =
      R"css(:root{--bg:#f2f4f4;--panel:#fcfdfd;--panel2:#e9eded;--ink:#141a1b;--dim:#5e6b6d;
--line:#d6dddd;--accent:#0e8a74;--accent-ink:#fff;--hot:#a85c0c;--live:#d92f2a;--banner-l:36%;
--glow:color-mix(in srgb,var(--accent) 11%,transparent);
--display:"Bahnschrift","DIN Alternate","DIN Condensed","Barlow Condensed","Roboto Condensed",
"Arial Narrow",system-ui,sans-serif;--text:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
--mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace;--radius:14px;
--shadow:0 1px 0 rgba(0,0,0,.04),0 8px 24px -12px rgba(0,0,0,.18);color-scheme:light}
@media (prefers-color-scheme:dark){:root{--bg:#0f1314;--panel:#161c1d;--panel2:#1f2728;--ink:#e6eeee;
--dim:#93a3a5;--line:#283234;--accent:#3fd0b1;--accent-ink:#04201a;--hot:#ffb45c;--live:#ff4d47;
--banner-l:27%;--shadow:0 1px 0 rgba(255,255,255,.03),0 10px 30px -14px rgba(0,0,0,.7);
color-scheme:dark}}
:root[data-look=arena]{--bg:#f3f1ee;--panel:#fffdfa;--panel2:#f0ece6;--ink:#1d1a17;--dim:#6f665d;
--line:#ddd6cc;--accent:#d9561c;--accent-ink:#fff;--hot:#b4480f}
@media (prefers-color-scheme:dark){:root[data-look=arena]{--bg:#121110;--panel:#1c1a18;
--panel2:#262320;--ink:#f1ece6;--dim:#a1968a;--line:#2f2b27;--accent:#ff7a2e;--accent-ink:#1a0d05;
--hot:#ffb067}}
:root[data-look=alpine]{--bg:#eef3f7;--panel:#fbfdff;--panel2:#e6eef5;--ink:#0f1d2a;--dim:#5a6f82;
--line:#d3dee8;--accent:#0b7fc7;--accent-ink:#fff;--hot:#a3520b}
@media (prefers-color-scheme:dark){:root[data-look=alpine]{--bg:#0a121b;--panel:#111d29;
--panel2:#182839;--ink:#e9f3fb;--dim:#8ea4b8;--line:#1f3245;--accent:#5cc8ff;--accent-ink:#04121d;
--hot:#ffc06b}}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;background:var(--bg);color:var(--ink);font:15px/1.45 var(--text);
-webkit-font-smoothing:antialiased;
background-image:radial-gradient(1200px 420px at 8% -12%,var(--glow),transparent 70%)}
a{color:var(--accent);text-decoration:none}a:hover{text-decoration:underline}
h1,h2,h3{font-family:var(--display);letter-spacing:.01em;text-wrap:balance}
main h2{font-size:22px;margin:4px 0 12px}main h3{font-size:15px;text-transform:uppercase;
letter-spacing:.1em;color:var(--dim);margin:26px 0 10px}
small{color:var(--dim)}small.bot,td.bot{color:var(--hot)}.none{color:var(--dim)}.warn{color:var(--hot)}
/* the bar */
header{position:sticky;top:0;z-index:5;display:flex;gap:10px 22px;align-items:center;flex-wrap:wrap;
padding:12px max(16px,calc(50vw - var(--wide,1280px)/2 + 16px));border-bottom:1px solid var(--line);
background:color-mix(in srgb,var(--bg) 84%,transparent);-webkit-backdrop-filter:blur(10px);
backdrop-filter:blur(10px)}
.brand{display:flex;align-items:center;gap:10px;font:700 21px/1 var(--display);letter-spacing:.02em;
color:var(--ink);text-transform:uppercase;white-space:nowrap}.brand:hover{text-decoration:none}
/* the hub's mark, the look's own shape: beside its name, and on each button that opens the installed
   game (game_button, pages.cpp) in the colour of its word */
.opens::before{content:"";display:inline-block;width:1.15em;height:1.15em;border-radius:50%;
background:currentColor;vertical-align:-.2em}.btn.opens::before{margin-right:.55em}
.brand::before{content:"";width:26px;height:26px;flex:none;border-radius:50%;
background:linear-gradient(135deg,var(--accent),color-mix(in srgb,var(--accent) 45%,#000))}
:root[data-look=arena] :is(.brand,.opens)::before{border-radius:0;
clip-path:polygon(0 100%,38% 0,62% 0,100% 100%,72% 100%,50% 45%,28% 100%)}
:root[data-look=alpine] :is(.brand,.opens)::before{border-radius:0;
clip-path:polygon(0 100%,34% 22%,48% 46%,64% 8%,100% 100%)}
nav{display:flex;gap:4px;flex-wrap:wrap}
nav a{color:var(--dim);padding:6px 11px;border-radius:999px;font-weight:600}
nav a:hover{color:var(--ink);background:var(--panel2);text-decoration:none}
nav a.on{color:var(--ink);background:var(--panel2)}
main{max-width:var(--wide,1280px);margin:0 auto;padding:22px 16px}
.busy{max-width:560px;margin:28px auto -20px;padding:0 16px;display:grid;grid-template-columns:minmax(0,auto) minmax(80px,1fr) 3em;
gap:8px 12px;align-items:center;font-size:13px;color:var(--dim)}.busy[hidden]{display:none}.busy-row{display:contents}
.busy-row b{font-weight:400;text-align:right}.busy progress{width:100%}
footer{color:var(--dim);font-size:13px;padding:36px 16px;text-align:center}
/* the games of a hub that shows several (games.cpp), a row under the bar */
nav.games{gap:0 2px;padding:0 max(10px,calc(50vw - 630px));border-bottom:1px solid var(--line);
background:var(--panel)}
nav.games a{padding:11px 14px 9px;border-radius:0;border-bottom:3px solid transparent;
font:600 14px/1.2 var(--display);letter-spacing:.04em}
nav.games a:hover{background:none;border-color:var(--line)}
nav.games a.on{background:none;border-color:var(--accent)}
/* the filters and the sums */
.filters{display:flex;gap:6px;flex-wrap:wrap;margin-bottom:16px}
.filters a{padding:6px 14px;border-radius:999px;background:var(--panel);border:1px solid var(--line);
color:var(--dim);font:600 13px/1.2 var(--display);text-transform:uppercase;letter-spacing:.08em}
.filters a:hover{color:var(--ink);text-decoration:none}
.filters a.on{background:var(--accent);border-color:var(--accent);color:var(--accent-ink)}
.sum{color:var(--dim);margin:0 0 18px;font-variant-numeric:tabular-nums;display:flex;flex-wrap:wrap;
gap:4px 18px;align-items:baseline}
.sum b{color:var(--ink);font:700 28px/1 var(--display);margin-right:5px}
.sum .live{display:inline-flex;align-items:baseline;gap:6px}
.sum .live::before,.phase.live::before{content:"";width:8px;height:8px;border-radius:50%;flex:none;
background:var(--live);align-self:center;animation:pulse 1.8s infinite}
@keyframes pulse{0%{box-shadow:0 0 0 0 color-mix(in srgb,var(--live) 60%,transparent)}
70%{box-shadow:0 0 0 8px transparent}100%{box-shadow:0 0 0 0 transparent}}
@media (prefers-reduced-motion:reduce){.sum .live::before,.phase.live::before{animation:none}
.card{transition:none}}
/* the servers' cards */
.cards{display:grid;gap:18px;grid-template-columns:repeat(auto-fill,minmax(290px,1fr));align-items:start}
/* cards that are pictures: wide enough that the board reads, two across a desktop */
.cards.shots{grid-template-columns:repeat(auto-fill,minmax(min(100%,520px),1fr))}
.card{background:var(--panel);border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;
box-shadow:var(--shadow);transition:transform .15s ease,border-color .15s ease;position:relative}
/* the whole card opens the match: its name's link reaches over the card, the buttons lie above it */
.card a.open{color:inherit;text-decoration:none}.card a.open::after{content:"";position:absolute;inset:0;z-index:1}
.card .btn,.card a.small{position:relative;z-index:2}
.card:has(a.open):hover{transform:translateY(-3px);border-color:var(--accent)}
.card:has(a.open):hover img.shot,.card:has(a.open):hover .map{filter:brightness(1.15)}
.card a.open:focus-visible{outline:0}.card a.open:focus-visible::after{outline:3px solid var(--accent);outline-offset:-3px}
.map{--h:160;position:relative;display:flex;justify-content:space-between;align-items:flex-end;gap:8px;
min-height:96px;padding:14px;color:#fff;background:
radial-gradient(120% 140% at 85% 0%,hsl(calc(var(--h) + 40) 70% 55% / .5),transparent 60%),
linear-gradient(160deg,hsl(var(--h) 42% var(--banner-l)),hsl(calc(var(--h) + 50) 46% calc(var(--banner-l) - 12%)))}
:root[data-look=arena] .map{background:
repeating-linear-gradient(115deg,rgba(255,255,255,.06) 0 2px,transparent 2px 14px),
radial-gradient(120% 140% at 85% 0%,hsl(calc(var(--h) + 40) 70% 55% / .55),transparent 60%),
linear-gradient(160deg,hsl(var(--h) 45% var(--banner-l)),hsl(calc(var(--h) + 60) 50% calc(var(--banner-l) - 12%)))}
:root[data-look=alpine] .map{background:
repeating-radial-gradient(ellipse at 30% 130%,rgba(255,255,255,.11) 0 1px,transparent 1px 12px),
linear-gradient(160deg,hsl(var(--h) 55% var(--banner-l)),hsl(calc(var(--h) + 25) 45% calc(var(--banner-l) - 14%)))}
img.shot{display:block;width:100%;height:auto;aspect-ratio:16/9;background:#111}
.phase-scores .map,.phase-waiting .map{filter:saturate(.55)}
.mapname{font:700 24px/1 var(--display);text-transform:uppercase;letter-spacing:.04em;
text-shadow:0 2px 12px rgba(0,0,0,.35);overflow-wrap:anywhere}
.phase{display:inline-flex;align-items:center;gap:7px;padding:4px 10px;border-radius:999px;
background:rgba(0,0,0,.4);font:600 12px/1 var(--display);text-transform:uppercase;letter-spacing:.08em;
white-space:nowrap;font-variant-numeric:tabular-nums}
.card h2{margin:14px 16px 0;font-size:20px;line-height:1.15;overflow-wrap:anywhere}.card h2 small{color:var(--hot);font-size:12px}
.meta{margin:4px 16px 0;color:var(--dim);font-size:14px}
.meta b{color:var(--ink);text-transform:uppercase;font:700 13px var(--display);letter-spacing:.06em}
.teambar{display:flex;height:6px;margin:12px 16px 0;border-radius:3px;overflow:hidden;gap:2px}
.teambar i{display:block;min-width:4px}
table.score{width:calc(100% - 32px);margin:10px 16px 4px;border-collapse:collapse;font-size:14px;
font-variant-numeric:tabular-nums}
table.score td,table.score th{padding:4px;text-align:left}
table.score td+td,table.score th+th{text-align:right;white-space:nowrap}
table.score th,table.num th,table.players th,table.demos th{color:var(--dim);font:600 11px var(--display);
text-transform:uppercase;letter-spacing:.1em;border-bottom:1px solid var(--line);padding-bottom:6px}
table.score tr:nth-child(even):not(.team) td{background:color-mix(in srgb,var(--panel2) 60%,transparent)}
table.score td:first-child{border-radius:6px 0 0 6px}table.score td:last-child{border-radius:0 6px 6px 0}
table.score td.own{box-shadow:inset -3px 0 var(--t)}
table.score tr.on:not(.team) td{background:color-mix(in srgb,var(--ink) 20%,transparent)}
/* a name to press (follow.cpp): the whole of its row, lit under the pointer */
#live-score .can{cursor:pointer}table.score tr.can:not(.on):hover td{
background:color-mix(in srgb,var(--ink) 10%,transparent)}
.who:focus-visible{outline:2px solid var(--accent);outline-offset:2px;border-radius:3px}
tr.team td{font:700 17px var(--display);padding:5px 4px}
.dot{display:inline-block;width:10px;height:10px;border-radius:3px;margin-right:8px;vertical-align:-1px}
.watchers{margin:6px 16px;color:var(--dim);font-size:13px}
.act{display:flex;gap:8px;align-items:center;margin:12px 16px;flex-wrap:wrap}
.btn,form.search button:where(:not(.pick)),.acct button:where(:not(.pick)){display:inline-block;padding:8px 14px;border-radius:10px;
background:var(--panel2);color:var(--ink);border:1px solid var(--line);font:600 13px/1 var(--display);
text-transform:uppercase;letter-spacing:.08em;cursor:pointer;white-space:nowrap}
.btn:hover{text-decoration:none;border-color:var(--accent);color:var(--accent)}
.btn.watch,.btn.play,form.search button:where(:not(.pick)),.acct button:where(:not(.pick)){background:var(--accent);color:var(--accent-ink);
border-color:var(--accent);box-shadow:0 6px 18px -8px var(--accent)}
.btn.watch:hover,.btn.play:hover,form.search button:where(:not(.pick)):hover,.acct button:where(:not(.pick)):hover{filter:brightness(1.08);
color:var(--accent-ink)}
.act .small{margin-left:auto;font-size:13px}
.plays,.sizes{display:flex;gap:inherit}
.sizes[hidden],.btn[hidden]{display:none}.btn.glyph,.skin .btn.glyph{padding:5px 9px}
.glyph svg{display:block;width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:2}
.glyph[aria-pressed=true]{color:var(--accent);border-color:var(--accent)}
/* the match waits for him: ready stands out until it is pressed */
#ready[aria-pressed=false]{background:var(--accent);border-color:var(--accent);color:var(--accent-ink)}
.addr{margin:0 16px 14px;color:var(--dim);font:12px var(--mono);overflow-wrap:anywhere}
ul.empty code{font:12px var(--mono);opacity:.8}
ul.empty{padding:0;list-style:none;display:grid;gap:8px;
grid-template-columns:repeat(auto-fill,minmax(260px,1fr))}
ul.empty li{background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:10px 14px;
color:var(--dim);overflow-wrap:anywhere}ul.empty .act{margin:10px 0 2px}
/* what to do when a link into the game opens nothing */
.linkhelp{max-width:var(--wide,1280px);margin:26px auto 0;padding:0 16px;box-sizing:border-box;font-size:13px;color:var(--dim)}
.linkhelp b{color:var(--ink)}
.overlay{max-width:420px;background:var(--panel);border:1px solid var(--line);border-radius:var(--radius);
margin:16px;overflow:hidden;box-shadow:var(--shadow)}.overlay table.score{margin-bottom:12px}
/* the movies (movies.cpp) */
.film .still{position:relative}.film .still .phase{position:absolute;right:10px;bottom:10px;color:#fff;background:rgba(0,0,0,.7)}
.film .shot,.filmpage>.shot{display:block;width:100%;aspect-ratio:16/9;object-fit:cover;background:#111;pointer-events:none}
.film .plate,.filmpage>.plate{display:grid;place-items:center;padding:24px;box-sizing:border-box;color:#fff;font-weight:700;font-size:22px;text-align:center}.film h2{margin-top:12px}.film .meta{margin-bottom:14px}
.filmpage>video{display:block;width:100%;max-height:78vh;background:#000;border-radius:var(--radius);margin:0 auto 18px}
.filmpage>.stage{margin:0 0 18px}.filmpage>.shot{max-height:78vh;object-fit:contain;border-radius:var(--radius)}.filmpage>h2{font-size:26px;margin:0}.filmpage>.meta{margin:4px 0 14px}.filmpage .about{max-width:70ch;white-space:pre-line}.filmpage>.act{margin:14px 0 26px}
/* the lists: players, demos, numbers */
table.players,table.demos{width:100%;border-collapse:separate;border-spacing:0;background:var(--panel);
border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;box-shadow:var(--shadow)}
table.players td,table.players th,table.demos td,table.demos th{padding:9px 12px;text-align:left;
border-bottom:1px solid var(--line)}table.players th,table.demos th{padding-top:12px}
table.players tr:last-child td,table.demos tr:last-child td{border-bottom:0}
table.players td,table.demos td{font-variant-numeric:tabular-nums}
table.players tr:hover td,table.demos tr:hover td{background:color-mix(in srgb,var(--panel2) 55%,transparent)}
td.playing{color:var(--accent);font-weight:600}td.spectating,td.watching{color:var(--dim)}
table.demos td{vertical-align:top}table.demos .act{margin:0;flex-wrap:nowrap}
details{color:var(--dim);font-size:13px}summary{cursor:pointer}
.tag{font:600 11px/1.6 var(--display);text-transform:uppercase;letter-spacing:.08em;padding:1px 8px;
border-radius:999px;background:color-mix(in srgb,var(--hot) 14%,transparent);color:var(--hot)}
.pager{display:flex;gap:16px;margin:14px 0}
form.search{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:14px}
form.search input,.acct input:not([type=range],[type=checkbox]){font:inherit;padding:8px 12px;border-radius:10px;
border:1px solid var(--rail);background:var(--field);color:var(--ink);min-width:0}
form.search input:focus,.acct input:not([type=range],[type=checkbox]):focus{outline:2px solid
color-mix(in srgb,var(--accent) 55%,transparent);outline-offset:1px;border-color:var(--accent)}
label.without{color:var(--dim);font-size:14px;align-self:center}
main.stats h2,main.watch h2,main.radar h2{font-size:32px;line-height:1.05;margin:6px 0 6px}
main h2,.meta,ul.also li,table.score td:first-child{overflow-wrap:anywhere}
main.stats h3{margin:26px 0 10px}main.stats form.search{margin-top:12px}main.acct h2{font-size:30px}main.watch .meta{margin:0 0 12px}.tiles{display:flex;flex-wrap:wrap;gap:10px;margin:12px 0}
.tile{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:12px 16px;
min-width:108px;display:grid;gap:2px;box-shadow:var(--shadow)}
.tile b{font:700 28px/1 var(--display);font-variant-numeric:tabular-nums}
.tile small{text-transform:uppercase;letter-spacing:.08em;font-size:11px}
.wide{overflow-x:auto;max-width:100%}
table.num{border-collapse:separate;border-spacing:0;display:block;width:max-content;max-width:100%;
overflow-x:auto;font-variant-numeric:tabular-nums;background:var(--panel);border:1px solid var(--line);
border-radius:12px;box-shadow:var(--shadow)}.wide table.num{max-width:none}
table.num tr:last-child td{border-bottom:0}table.num th{padding-top:10px}
table.num td,table.num th{padding:6px 12px;text-align:right;border-bottom:1px solid var(--line);white-space:nowrap}
table.num td:first-child,table.num th:first-child{text-align:left}
table.num tr:nth-child(even) td{background:color-mix(in srgb,var(--panel2) 55%,transparent)}
table.rank td:nth-child(2),table.rank th:nth-child(2){text-align:left}
table.rank tr:nth-child(2) td:first-child,table.rank tr:nth-child(3) td:first-child,
table.rank tr:nth-child(4) td:first-child{color:var(--accent);font:700 16px var(--display)}
article.result{padding-bottom:12px}main.stats .result h2{font-size:20px;margin:14px 16px 0}
.result .meta{margin:4px 16px 0}
tr.unranked td{color:var(--dim)}table.champions td{text-align:left}
/* watching and playing */
main.watch{display:grid;grid-template-columns:minmax(0,3fr) minmax(220px,1fr);gap:0 22px}
main.watch:has(aside .board){grid-template-columns:minmax(0,1fr) clamp(340px,34vw,540px)}
:root:has(main.watch>aside .board){--wide:1680px}
main.watch>.head{grid-column:1/-1}.theatre>.head{order:1}
main.watch h3{margin:8px 0}main.watch>.pictures{grid-column:1/-1;order:3}
.shots{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,300px),1fr));gap:12px;margin:12px 0}
.shots figure{margin:0}.shots img{display:block;width:100%;height:auto;max-width:480px;border-radius:var(--radius)}
.shots figcaption{color:var(--dim);font-size:13px;padding:6px 0}
.viewer{background:#000;aspect-ratio:16/9;max-width:100%;border-radius:var(--radius);display:flex;
align-items:center;justify-content:center;overflow:hidden;position:relative;
box-shadow:0 18px 50px -20px rgba(0,0,0,.6),0 0 0 1px var(--line)}
.viewer canvas{width:100%;height:100%;display:block}
/* the controls over the picture (picture_buttons.cpp): white on it, in the playback bar's row (--row
   its middle, --over the bar's top) or, for a game played here, at the top */
.tools{position:absolute;z-index:2;right:2%;bottom:calc(var(--row,4.3%) - 18px);height:36px;display:flex;gap:2px;
align-items:center;transition:opacity .2s,visibility .2s}
.tools.top{bottom:auto;top:10px}.low .tools:not(.top){bottom:var(--over,11%)}
.viewer:not(.drawn) .tools{top:auto;bottom:6px}
.drawn:not(.awake,.barred) .tools,.drawn.barred:not(.bar) .tools{opacity:0;visibility:hidden}
.drawn .tools:has(:focus-visible){opacity:1;visibility:visible}
.tools .btn,.skin .tools .btn{background:none;border-color:transparent;border-radius:6px;color:#fff;box-shadow:none;
padding:7px 8px;filter:drop-shadow(0 1px 2px #000)}
.tools .btn:hover,.skin .tools .btn:hover{background:rgba(255,255,255,.18);color:#fff}
.tools .btn.open,.skin .tools .btn.open{background:rgba(0,0,0,.5);border-color:rgba(255,255,255,.35);padding:5px 11px;
margin-right:6px;filter:none}.tools .btn.open:hover{border-color:#fff}
.tools .btn svg{display:block}.tools .glyph[aria-pressed=true]{color:#fff}
.tools #ready[aria-pressed=false]{background:var(--accent);color:var(--accent-ink);filter:none}
.tools .track{display:flex;align-items:center;gap:6px;opacity:.75}.tools .track[hidden]{display:none}
.tools .track[aria-pressed=true]{opacity:1;background:rgba(255,255,255,.22)}.low .tools .track span{display:none}
.tools .sound{gap:0}.tools .sound input{--accent:#fff;--rail:rgba(255,255,255,.35);--thumb:12px;width:0;opacity:0;margin:0;transition:width .15s,opacity .15s}
.tools .sound:hover input,.tools .sound:focus-within input{width:76px;opacity:1;margin:0 8px 0 2px}
/* the theatre: the picture as large as the window takes under the bar with its buttons, the panel in
   all that is left beside it and as high, the title below */
main.watch.theatre{grid-template-columns:minmax(0,calc((100vh - 130px)*16/9)) minmax(clamp(300px,24vw,460px),1fr);
max-width:none;padding:0 0 22px;gap:0}
html:has(main.theatre) .banner{display:none!important}
.theatre>.stage{display:flex;flex-direction:column}
.theatre .viewer{order:-2;width:100%;border-radius:0}
.theatre>.stage>.act{order:-1}
main.watch.theatre>.head,main.watch.theatre>.stage>:not(.viewer),main.watch.theatre>.pictures{width:calc(100% - 32px);max-width:1248px;
margin-left:auto;margin-right:auto}
.viewer:fullscreen{width:100%;height:100%;max-width:none;aspect-ratio:auto;border-radius:0;box-shadow:none}
.viewer .none{color:#c8c8c8;padding:16px;text-align:center;max-width:36em}
/* the loading screen (waiting.cpp): the map's picture with its scores, and what goes on along its
   foot on a shade, so nothing behind it is read with it: a line, and a bar that fills or, with no
   share known, runs */
.viewer .scene,.skin .viewer .scene{position:absolute;inset:0;min-height:0;aspect-ratio:auto;padding:4% 5% 84px;
flex-wrap:wrap;align-content:flex-start;align-items:flex-start;gap:10px 16px;overflow:hidden}
.viewer .scene.shot,.skin .viewer .scene.shot{aspect-ratio:auto;background:linear-gradient(rgba(0,0,0,.4),rgba(0,0,0,.15) 30%,rgba(0,0,0,.2) 60%,
rgba(0,0,0,.85)),var(--shot) center/cover}
.scene .mapname{font-size:clamp(24px,5vw,44px);margin-right:auto}
.skin main.watch .scene .mapname .gl{--gl:clamp(24px,4vw,40px)}
.scene .board{flex:0 0 100%;box-sizing:border-box;padding:0 max(0px,calc(50% - 320px))}
main.watch>.stage>.act{margin:14px 0}
ul.who{flex:1 0 100%;display:flex;flex-wrap:wrap;gap:6px 18px;list-style:none;margin:0;padding:0;font-size:15px}
.load{position:absolute;left:0;right:0;bottom:0;max-height:100%;overflow-y:auto;padding:14px 5% 50px;color:#f2f2f2;
background:rgba(8,8,8,.84)}
.load p{margin:0 0 10px;font-size:15px;line-height:1.35}
.load .none{color:inherit;padding:0;text-align:left;max-width:none}.load.halt p:last-child{margin:0}
#viewer-bar,.load .run{display:block;width:100%;height:8px;appearance:none;border:0;border-radius:4px;
background:rgba(255,255,255,.18);overflow:hidden}
#viewer-bar::-webkit-progress-bar{background:transparent}
#viewer-bar::-webkit-progress-value{background:var(--accent);border-radius:4px;transition:width .2s linear}
#viewer-bar::-moz-progress-bar{background:var(--accent);border-radius:4px}
.load .run::before{content:"";display:block;width:30%;height:100%;border-radius:4px;background:var(--accent);
animation:run 1.6s ease-in-out infinite alternate}@keyframes run{to{transform:translateX(233%)}}
#viewer-bar[hidden]{display:none}#viewer-bar:not([hidden])+.run{display:none}
.stopped~.run,.none~.run{display:none}
.skin #viewer-bar,.skin .load .run,.skin .load .run::before{border-radius:0}
/* once the game draws: its picture alone, and what it says after in a strip along the foot */
.viewer.drawn .scene,.viewer.drawn #viewer-bar,.viewer.drawn .run{display:none}
.viewer.drawn .load{padding:0;background:none;pointer-events:none}
.viewer.drawn .load p{margin:0;padding:7px 12px;font-size:13px;background:rgba(8,8,8,.72)}
.viewer.drawn .load p:empty{display:none}
@media (prefers-reduced-motion:reduce){.load .run::before{animation-duration:6s}}
main.watch aside{background:var(--panel);border:1px solid var(--line);border-radius:var(--radius);
padding:14px 16px;align-self:start;box-shadow:var(--shadow)}
main.watch aside:has(.board){padding:10px 0}main.watch aside:has(.board)>:not(.side,#live-score){margin-left:16px;margin-right:16px}
main.watch aside table.score{width:100%;margin:6px 0}
/* the panel beside the picture (side_panel.cpp): the scores or the log, each as high as the
   picture; in the theatre it stands to the window's edge */
.tabs{display:flex;border-bottom:1px solid var(--line);margin:0 0 8px}.tabs[hidden]{display:none}
.tabs button{flex:1;appearance:none;border:0;border-bottom:3px solid transparent;background:none;color:var(--dim);
font:600 15px var(--display);padding:9px 8px;cursor:pointer}.tabs button:hover{color:var(--ink)}
.tabs button[aria-selected=true]{color:var(--ink);border-color:var(--accent)}
.tabs:not([hidden])~#live-score:empty::before{content:"No scores yet.";color:var(--dim);padding:8px 16px;display:block}
.side:has(.tabs:not([hidden])){margin-top:-10px}
.log{position:relative}.log .lines{height:calc(var(--pic,420px) - 64px);min-height:220px;overflow-y:auto;
overscroll-behavior:contain;scrollbar-width:thin;padding:0 14px}
.log ol{list-style:none;margin:0;padding:0}.log p{color:var(--dim);margin:8px 0}
.log li{display:flex;gap:10px;padding:3px 0;font-size:14px;line-height:1.35;overflow-wrap:anywhere;
content-visibility:auto;contain-intrinsic-size:auto 22px}
.log time{flex:0 0 40px;text-align:right;color:var(--dim);font-size:12px;line-height:19px;font-variant-numeric:tabular-nums}
.skin main.watch .log .gl{--gl:14px;word-spacing:.3em}
.log .newest{position:absolute;right:18px;bottom:8px}.log .newest[hidden]{display:none}
.theatre>aside{height:var(--pic,calc(100vh - 130px));overflow-y:auto;box-sizing:border-box;border-width:0 0 0 1px;
border-radius:0;box-shadow:none}
.sound{display:inline-flex;align-items:center;gap:6px}.sound[hidden]{display:none}
.sound input{width:84px}.sound .wait{opacity:.55}
ul.also{list-style:none;padding:0;margin:0;display:grid;gap:2px}
ul.also li{padding:6px 8px;border-radius:8px}ul.also li:hover{background:var(--panel2)}
ul.maps{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,260px),1fr));gap:12px;
list-style:none;padding:0}ul.maps li{background:none}
ul.maps a{display:flex;align-items:flex-end;aspect-ratio:16/9;padding:12px;border-radius:var(--radius);
position:relative;overflow:hidden;color:#fff;border:1px solid var(--line);
background:linear-gradient(160deg,hsl(var(--h) 30% 26%),hsl(var(--h) 30% 12%))}
ul.maps img{position:absolute;inset:0;width:100%;height:100%;object-fit:cover}
ul.maps a::after{content:"";position:absolute;inset:55% 0 0;background:linear-gradient(transparent,rgba(0,0,0,.75))}
ul.maps .mapname{position:relative;z-index:1;--gl:24px}
ul.maps a:hover{text-decoration:none;border-color:var(--accent);filter:brightness(1.2)}
#maps h4{margin:18px 0 8px;font:700 14px/1.2 var(--display);color:var(--dim)}#maps ul.maps{margin:0}#maps [hidden],.mapfind[hidden]{display:none}
.mapgame+.mapgame{margin-top:28px}.mapfind input{flex:1 1 220px;max-width:420px;font-size:16px!important}
/* the radar */
.radar figure{margin:12px 0}svg.radar{width:100%;max-width:760px;height:auto;display:block;
border-radius:var(--radius);background:var(--panel);border:1px solid var(--line)}
svg.radar .ground{fill:var(--panel)}svg.radar .outline{stroke:var(--dim)}
svg.radar .who{font:600 22px var(--text);fill:var(--ink);paint-order:stroke;stroke:var(--bg);stroke-width:4px}
ul.legend{display:flex;flex-wrap:wrap;gap:6px 16px;list-style:none;padding:0}
.swatch{display:inline-block;width:12px;height:12px;border-radius:50%;margin-right:6px}
/* the account */
main.acct{max-width:640px}.acct form{display:grid;gap:12px;max-width:420px;margin:10px 0 22px;
background:var(--panel);border:1px solid var(--line);border-radius:var(--radius);padding:18px;
box-shadow:var(--shadow)}.acct label{display:grid;gap:5px;color:var(--dim);font-size:14px}
.acct button:where(:not(.pick)){justify-self:start}.acct :disabled{opacity:.5;cursor:not-allowed}
.acct .code{font:700 34px var(--mono);letter-spacing:.14em;background:var(--panel);display:inline-block;
padding:10px 18px;border-radius:12px;border:1px dashed var(--accent);color:var(--accent)}
/* the visitor's settings */
.prefs form{max-width:none}.prefs label{grid-template-columns:minmax(0,1fr) minmax(0,220px) 48px;align-items:center;
gap:14px;color:var(--ink);font-size:15px}.prefs label small{display:block}.prefs input[type=checkbox]{justify-self:start}
.prefs input[type=range],.prefs .pick,.prefs select{width:100%}
.prefs output{font-variant-numeric:tabular-nums;text-align:right}.prefs .act{margin:12px 0}
.prefs textarea{width:100%;font:13px/1.5 var(--mono);padding:12px;border-radius:12px;border:1px solid var(--rail);
background:var(--field);color:var(--ink);resize:vertical}
/* a server's card opened over the page */
.over{position:fixed;inset:0;z-index:20;display:grid;place-items:center;padding:16px;overflow:auto;
background:rgba(0,0,0,.72)}.over .shut{position:absolute;inset:0;cursor:zoom-out}
.over .card{width:min(100%,760px);z-index:1;box-shadow:0 20px 80px #000}html.skin .over .card{background:var(--panel)}
table.players a.open{color:inherit;text-decoration:none}table.players tr:has(a.open){position:relative}
table.players a.open::after{content:"";position:absolute;inset:0}
/* the save glyph */
.btn.save,.skin .btn.save{padding:6px 9px;line-height:0}
.save svg{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:2}
/* a phone */
@media (max-width:900px){main.watch:has(aside .board),main.watch.theatre{grid-template-columns:1fr}
.log .lines{height:340px}.theatre>aside{height:auto}}
@media (max-width:700px){main.watch{grid-template-columns:1fr}#theatre{display:none}}
@media (max-width:480px){.prefs label{grid-template-columns:1fr 48px}.prefs label>span,.prefs .pick{grid-column:1/-1}
.prefs label:has(>[type=checkbox])>span{grid-column:1}.prefs label>[type=checkbox]{justify-self:end}
main{padding:16px}header{gap:8px 14px}.brand{font-size:18px}
nav{flex-wrap:nowrap;overflow-x:auto;max-width:100%;scrollbar-width:none}nav a{padding:5px 9px;white-space:nowrap}
.cards{grid-template-columns:1fr}.sum b{font-size:24px}.mapfind input{max-width:none}
ul.maps{grid-template-columns:1fr 1fr;gap:8px}ul.maps a{padding:8px}ul.maps .mapname{--gl:14px;font-size:15px;min-width:0;overflow-wrap:anywhere}
table.demos:not(.relayed) :is(th,td):is(:nth-child(3),:nth-child(5)){display:none}
table.demos:not(.relayed) .act{flex-direction:column;align-items:flex-start}
/* a phone's row is narrow: there the mark alone says "in the game" */
table.demos .opens span{display:none}
table.players td,table.players th,table.demos td,table.demos th{padding:8px}}
/* the relays' recordings: a row is a block of three lines, and all of it is its Watch link */
@media (max-width:700px){table.relayed,table.relayed tbody{display:block}table.relayed tr:first-child{display:none}
table.relayed tr{position:relative;display:grid;grid-template-columns:auto 1fr auto;gap:2px 10px;
align-items:center;padding:11px 12px;border-bottom:1px solid var(--line)}
table.relayed tr:last-child{border-bottom:0}table.relayed td{padding:0;border:0;min-width:0}
table.relayed td:nth-child(4){grid-area:1/1/2/3;font-weight:600;overflow-wrap:anywhere}
table.relayed td:nth-child(2){grid-area:2/1}table.relayed td:nth-child(3){grid-area:2/2}
table.relayed td:nth-child(1){grid-area:3/1/4/3;color:var(--dim);font-size:13px}table.relayed td br{display:none}
table.relayed td:nth-child(5){grid-area:1/3/4/4}table.relayed .watch::after{content:"";position:absolute;inset:0}
table.relayed .watch:hover{filter:none}table.relayed .save{position:relative;z-index:1}}
/* a game's own look (skin.cpp): its letters, and the shapes its pages take */
.banner{display:none;height:150px;border-bottom:3px solid var(--line)}
.gl{line-height:1.25}.gl b{display:inline-flex;flex-wrap:wrap;max-width:100%;vertical-align:middle}
table.score td+td .gl b{flex-wrap:nowrap;max-width:none}
.gl i{display:inline-block;width:1em;height:1em;overflow:hidden;color:transparent;font:inherit;line-height:1;
font-size:max(var(--gl,16px),8px);--gs:calc(16em*var(--gp,1));--gr:calc((var(--gp,1) - 1)/2);
--at:calc((var(--gx)*var(--gp,1) - var(--gr))*1em) calc((var(--gy)*var(--gp,1) - var(--gr))*1em);
background-size:var(--gs) var(--gs);-webkit-mask-size:var(--gs) var(--gs);mask-size:var(--gs) var(--gs);
background-position:var(--at);-webkit-mask-position:var(--at);mask-position:var(--at)}
.gl i.sp{background:none!important;-webkit-mask:none!important;mask:none!important;width:.7em}
.gl .c0{--c:#666}.gl .c1{--c:#ff3b3b}.gl .c2{--c:#3bff3b}.gl .c3{--c:#ffff3b}.gl .c4{--c:#4a6cff}
.gl .c5{--c:#3bffff}.gl .c6{--c:#ff3bff}.gl .c7{--c:#fff}
html.skin{--radius:0;--shadow:none}
.skin.card,.skin .card{border-width:2px;border-radius:0;color:var(--ink);background:var(--panel)}
html.skin .card{background:color-mix(in srgb,var(--panel) 86%,transparent)}
.skin p a,.skin .addr a,.skin .small a{color:var(--dim)}
.skin .btn{border-radius:0;border-width:2px;background:rgba(0,0,0,.45);padding:8px 10px;box-shadow:none}
.skin .btn.opens:not(.watch)::before{background:var(--ink)}
.skin .btn.watch,.skin .btn.play{background:var(--accent);border-color:var(--accent);box-shadow:none}
:root .skin .map,:root.skin .map{background:linear-gradient(160deg,hsl(var(--h) 30% 16%),hsl(var(--h) 30% 8%));min-height:120px}
.map.shot,.skin .map.shot{background:linear-gradient(transparent 40%,rgba(0,0,0,.65)),var(--shot) center/cover;aspect-ratio:2/1}
.skin .mapname{--gl:32px;text-shadow:none}.skin .phase{border-radius:0}.skin main.watch h2,.skin main.watch .gl{--gl:16px}
html.skin main.watch h2{--gl:24px}.skin main.watch .sheet .gl{--gl:calc(var(--u)*var(--h))}
.skin tr.team td{background:var(--t)}.skin table.score tr td.own{background:var(--t);box-shadow:none}
.skin tr.team .dot{display:none}.skin .viewer,.skin main.watch aside{border-radius:0}
tr.skin td{background:var(--panel);color:var(--ink)}tr.skin a,tr.skin td.playing{color:var(--dim)}
.overlay.skin{border-width:2px;border-radius:0;color:var(--ink)}.skin h2 .gl{--gl:18px}
.filters.games{margin-bottom:10px}.skin .filters a{border-radius:0}
.skin table.score td{border-radius:0!important}
.card h2{overflow:hidden;white-space:nowrap;text-overflow:ellipsis}.card h2 .gl b{flex-wrap:nowrap}
.skin input:not([type=range]),.skin select,.skin button,.skin ul.empty li,.skin .none,.skin .tag{border-radius:0}
.skin table.demos .gl b,.skin table.players td:first-child .gl b{flex-wrap:nowrap}
/* a page with a picture on a phone: the picture first and from edge to edge, its name in one small
   line under it, then the scores. Held sideways the picture is the whole window, the rest below */
@media (max-width:700px),(max-height:500px) and (orientation:landscape) and (pointer:coarse){
html:has(main.watch) :is(.banner,nav.games,.linkhelp){display:none!important}
html:has(main.watch) header{position:static;flex-wrap:nowrap;gap:4px;padding:6px 12px}
html:has(main.watch) .brand{font-size:0;gap:0}html:has(main.watch) .brand::before{width:22px;height:22px}
html:has(main.watch) header nav{flex-wrap:nowrap;overflow-x:auto;scrollbar-width:none}
main.watch,main.watch:has(aside .board),main.watch.theatre{align-items:stretch;display:flex;flex-direction:column;padding:0 0 16px}
main.watch>.stage{display:contents}main.watch .viewer{width:100%;border:0;border-radius:0}
main.watch>.head{order:1;width:auto;margin:0;padding:10px 14px 8px}main.watch>aside{order:2;align-self:stretch;height:auto;border-width:1px 0;box-shadow:none}#theatre{display:none}
main.watch>.stage>:not(.viewer){order:3;width:auto;margin:12px 14px 0}main.watch>.pictures{order:4;width:auto;margin:12px 14px 0}
main.watch>.head h2,html.skin main.watch>.head h2{--gl:14px;font-size:18px;line-height:1.2;margin:0 0 4px}
html.skin main.watch>.head h2 .gl{--gl:14px}
main.watch>.head .meta{display:inline;margin:0;font-size:13px}.head .meta+.meta::before{content:" · "}
.viewer .scene :is(.phase,.board,.who){display:none}
.viewer:not(.drawn) .tools{top:6px;bottom:auto}.load{max-height:calc(100% - 44px);padding:10px 14px 12px}
.load p{font-size:14px;margin-bottom:8px}}
@media (max-height:500px) and (orientation:landscape) and (pointer:coarse){
html:has(main.watch) body{display:flex;flex-direction:column}html:has(main.watch) main{order:-1;width:100%;max-width:none}
main.watch .viewer{aspect-ratio:auto;height:100vh;height:100dvh}}
@media (max-width:480px){.skin table.players .gl,.skin table.demos .gl{--gl:11px}}
/* the scores over the map's picture (board.cpp): the sheet's unit is --u, whole half pixels when crisp */
.map.scored,.skin .map.scored{flex-wrap:wrap;align-content:flex-start;align-items:center}
.map.shot.scored,.skin .map.shot.scored{aspect-ratio:auto;
background:linear-gradient(rgba(0,0,0,.45),rgba(0,0,0,.4)),var(--shot) center/cover}
.board{flex:1 0 100%;container-type:inline-size;min-width:0}
.sheet{--u:calc(100cqw / var(--bw));position:relative;margin:0 auto;overflow:hidden;
width:calc(var(--u)*var(--bw));height:calc(var(--u)*var(--bh));
/* never lower than a board for --least players, given as height over width */
min-height:calc(100cqw*var(--least,0))}
@supports (width:round(down,1px,.5px)){.sheet.crisp{--u:round(down,calc(100cqw / var(--bw)),.5px)}}
.sheet>*{position:absolute;left:calc(var(--u)*var(--x));top:calc(var(--u)*var(--y))}
.sheet .f,.sheet img{width:calc(var(--u)*var(--w));height:calc(var(--u)*var(--h))}
.sheet img{image-rendering:var(--px)}
.sheet .t{white-space:nowrap;line-height:0;--gl:calc(var(--u)*var(--h));transform-origin:0 0;
transform:scaleX(calc(var(--w)/var(--h)))}
/* the player the picture beside the scores follows (follow.cpp): the whole of his row,
--rx and --rw in the sheet's units, with the letters' own stretch taken out again */
.sheet .t.on::before{content:"";position:absolute;z-index:-1;
left:calc(var(--u)*(var(--rx) - var(--x))*var(--h)/var(--w));width:calc(var(--u)*var(--rw)*var(--h)/var(--w));
box-sizing:border-box;top:-12%;bottom:-12%;
background:rgba(255,255,255,.2);box-shadow:inset 0 0 0 1px rgba(255,255,255,.35)}
.sheet .t.can::after{content:"";position:absolute;
left:calc(var(--u)*(var(--rx) - var(--x))*var(--h)/var(--w));width:calc(var(--u)*var(--rw)*var(--h)/var(--w));
box-sizing:border-box;top:-12%;bottom:-12%}
.sheet .t.can:hover::after{background:rgba(255,255,255,.12)}
.sheet .t:focus-visible{outline:none}.sheet .t:focus-visible::after{box-shadow:inset 0 0 0 2px var(--accent)}
.sheet .sh{filter:drop-shadow(calc(var(--gl)/8) calc(var(--gl)/8) 0 #000)}
.sheet .gl,.sheet .gl b{display:inline-flex;flex-wrap:nowrap;max-width:none;line-height:1}
.sheet .t .gl i{flex:none;margin-right:0;font-size:var(--gl)}.sheet .t .gl i.sp{width:1em}
)css";
  // Each byte's cell in a 16 x 16 sheet: column c % 16, row c / 16.
  static const std::string all = [] {
    std::string cells = css;
    cells += controls_css();
    cells += preview_css();
    for (int c = 0; c < 256; c++) {
      char rule[48];
      std::snprintf(rule, sizeof rule, ".g%02x{--gx:%d;--gy:%d}", c, -(c % 16), -(c / 16));
      cells += rule;
    }
    return cells + "\n";
  }();
  return all;
}

}  // namespace ge::hub
